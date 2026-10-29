#include "default_renderer.hpp"
#include "gpu/gpu.hpp"
#include "gpu/skinning/skinning_compute.hpp"

#include "gpu/shader_set.hpp"
#include "gpu/program_lib.hpp"


bool makeFullscreenEffect(Effect& out, const char* path) {
    auto shaders = loadResource<gpuShaderSet>(path);
    if (!shaders) {
        return false;
    }

    PassShaderKey key;

    std::vector<const gpuCompiledShader*> compiled;
    auto set = shaders.get();

    auto compiled_set = gpuCompilePassShaderSet(set, key);
    if (!compiled_set) {
        LOG_ERR("Failed to compile shader set '" << path << "'");
        assert(false);
        return false;
    }
    for (int k = 0; k < compiled_set->shaders.size(); ++k) {
        compiled.push_back(compiled_set->shaders[k].get());
    }

    out.program = gpuGetProgram(compiled.data(), compiled.size());
    for (int i = 0; i < out.program->getSamplerCount(); ++i) {
        auto name = out.program->getSamplerName(i);
        auto slot = out.program->getDefaultSamplerSlot(name.c_str());
        out.sampler_map[name] = slot;
    }

    for (int i = 0; i < out.program->outputCount(); ++i) {
        auto fragout = out.program->getOutput(i);
        out.fragment_outputs[fragout.name] = fragout.location;
    }

    return true;
}

void gpuDefaultRenderer::makePass(gpuPassInstance& inst, EngineRenderView* rv, const char* pass_name) {
    inst = gpuPassInstance(const_cast<gpuPass*>(gpuGetPipeline()->findPass(pass_name)));
    //gpuGetPipeline()->initPassInstance(rv->render_target.get(), &inst);
}

gpuDefaultRenderer::gpuDefaultRenderer() {
    rseq_clear.init("CLEAR", {
        "Clear/Zero",
        "Clear/Normal",
        "Clear/Inf",
        "Clear/DepthOverlay",
    });
    rseq_world.init("WORLD", {
        "Clear/Depth",
        "Default",
        "PreDecalBlit",
        "Decals_GBuffer",
    });
    rseq_layer.init(
        "LAYER",
        {
            "Clear/Depth",
            "Default",
            "PreDecalBlit",
            "Decals_GBuffer",
        },
        { { "Depth", "DepthLayer" } }
    );
    rseq_blit_depth.init("BLIT_DEPTH", {
        "ViewModel/BlitDepth",
    });
    rseq_post.init("POST", {
        "SSAO/AO",
        "SSAO/Blur",
        "SSAO/Blit",
        "EnvironmentIBL",
        "ShadowmapTest",
        "SSGI/GI",
        "SSGI/Denoise",
        "SSGI/Compose",
        "SSGI/PrevBlit",
        "VelocityMapTest",      
        "PBRCompose",
        "Decals",
        "Fog",
        //"Posteffects/MotionBlur"
        "Skybox",
        "HL2/PreWaterBlit",
        "HL2/Water",
        "HL2/Translucent",
        "Posteffects/GammaTonemap",
        "VFX",
        "Error",
        "Wireframe",
        "Outline/Color",
        "Outline/Blur",
        "Outline/Cutout",
        "Outline/Blit",
        "PreOverlayBlit",
        "Overlay",
    });

    // =================
    rseq_shadowmap.init("SHADOWMAP", {
        "Clear/Shadowmap",
        "Shadowmap"
    });
    
    makeFullscreenEffect(
        fx_gamma_tonemap, "core/shaders/post/gamma_tonemap"
    );
    makeFullscreenEffect(
        test_effect, "core/shaders/test/test_posteffect4"
    );
}

struct NamedChannel {
    std::string_view name;
    const gpuRT_Handle& handle;
};
inline GLenum textureTypeToGlTarget(gpuTextureType t) {
    switch (t) {
    case gpuTextureType::Tex2d: return GL_TEXTURE_2D;
    case gpuTextureType::Array2d: return GL_TEXTURE_2D_ARRAY;
    case gpuTextureType::Cube: return GL_TEXTURE_CUBE_MAP;
    default:
        assert(false);
        return GL_TEXTURE_2D;
    }
}
struct TextureView {
    GLuint id = 0;
    GLenum target = GL_TEXTURE_2D;
    uint64_t uid = 0; // Only for pooled textures, 0 means not pooled
    TextureView(const gpuRT_Handle& lease) {
        if(!lease) return;
        id = lease->tex->getId();
        target = textureTypeToGlTarget(lease->tex->getType());
        uid = lease.uid();
    }
    TextureView(const gpuTexture* tex) {
        if(!tex) return;
        id = tex->getId();
        target = textureTypeToGlTarget(tex->getType());
        uid = 0;
    }
};
struct NamedTexture {
    std::string_view name;
    const TextureView& texture;
};

void linkSamplers(
    gpuPass* pass,
    std::initializer_list<NamedTexture> sources,
    std::array<gpuPass::SamplingData, 16>& textures
) {
    auto& scratch = textures;
    std::fill(scratch.begin(), scratch.end(), gpuPass::SamplingData());
    
    for (auto it = sources.begin(); it != sources.end(); ++it) {
        auto& name = it->name;
        auto ch_pass = pass->getChannelDesc(name);
        if (!ch_pass) {
            continue;
        }
        if (!ch_pass->reads) {
            continue;
        }

        auto& item = scratch[ch_pass->input_idx];
        item.tex_id = it->texture.id;
        item.target = it->texture.target;
    }
    pass->texture_input_scratch = textures.data();
}

gpuFrameBuffer* acquireFbo(
    gpuRenderTarget* rt,
    gpuPass* pass,
    int k,
    std::initializer_list<NamedChannel> color_targets,
    const gpuRT_Handle& depth_target = gpuRT_Handle()
) {
    auto pool = rt->getRTPool();
    auto& fbo_pool = pool->getFboPool();

    gpuFBO_Desc fbo_desc{ 0 };
    for (auto& t : color_targets) {
        auto& name = t.name;
        auto& hdl = t.handle;
        auto ch_pass = pass->getChannelDesc(name);
        if (!ch_pass) {
            continue;
        }
        if (!ch_pass->writes) {
            continue;
        }
        if (ch_pass->fb_attachment_idx >= gpuFBO_MAX_COLOR_ATTACHMENTS) {
            LOG_ERR("fb_attachment_idx too large");
            assert(false);
            continue;
        }
        gpuFBO_AttachmentRef& attach = fbo_desc.color[ch_pass->fb_attachment_idx];
        attach.tex_entry = hdl.get();
        attach.level = 0; // Unused for now: mip level
        attach.layer = k;
    }

    if (pass->hasDepthTarget()) {
        gpuFBO_AttachmentRef& attach = fbo_desc.depth;
        attach.tex_entry = depth_target.get();
        attach.level = 0; // Unused for now: mip level
        attach.layer = k;
    }

    return fbo_pool.acquire(fbo_desc);
}

void gpuDefaultRenderer::initView(EngineRenderView* rv) {
    rv->render_target.reset(new gpuRenderTarget(800, 600));
    gpuGetPipeline()->initRenderTarget(rv->render_target.get());
}

static void setAttachment(gpuFBO_AttachmentRef& a, const gpuRT_Handle& h, int layer) {
    assert(h.get() && "empty handle used as an FBO attachment");
    a.tex_entry = h.get();
    a.level = 0;   // mip level, unused for now
    a.layer = layer; // TODO: Would it make sense to set layer to -1 or smth if texture is not layered?
}
static void clearPass(
    gpuRenderTarget* rt,
    std::initializer_list<const gpuRT_Handle*> colors,
    const gpuRT_Handle* depth,
    const gfxm::vec4& color = gfxm::vec4(0, 0, 0, 0),
    float depth_value = 1.f,
    int layer = -1
) {
    gpuDbgScopedGroup dbg_grp("clearPass");

    int n_color_attachments = 0;
    gpuFrameBuffer* fb = nullptr;
    {
        gpuFBO_Desc desc{};
        for (const gpuRT_Handle* h : colors) {
            assert(h && n_color_attachments < gpuFBO_MAX_COLOR_ATTACHMENTS);
            setAttachment(desc.color[n_color_attachments++], *h, layer);
        }
        if (depth) {
            setAttachment(desc.depth, *depth, layer);
        }
        assert((n > 0 || depth) && "clearPass called with no targets");
        auto& pool = rt->getRTPool()->getFboPool();
        fb = pool.acquire(desc);
    }

    if (!fb) {
        assert(false);
        return;
    }

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, fb->getSize().x, fb->getSize().y);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb->getId());

    GLenum draw_buffers[gpuFBO_MAX_COLOR_ATTACHMENTS];
    for (int i = 0; i < n_color_attachments; ++i) {
        draw_buffers[i] = GL_COLOR_ATTACHMENT0 + i;
    }
    if (n_color_attachments > 0) {
        glDrawBuffers(n_color_attachments, draw_buffers);
    } else {
        glDrawBuffer(GL_NONE);
    }

    GLbitfield mask = 0;
    if (n_color_attachments) {
        mask |= GL_COLOR_BUFFER_BIT;
        glClearColor(color.x, color.y, color.z, color.w);
    }
    if (depth) {
        mask |= GL_DEPTH_BUFFER_BIT;
        glClearDepthf(depth_value);
    }

    glClear(mask);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
}

static void blit(
    gpuRenderTarget* rt, const gpuRT_Handle* src, const gpuRT_Handle* dst,
    GLenum filter // GL_LINEAR / GL_NEAREST
) {
    auto& fbo_pool = rt->getRTPool()->getFboPool();

    int src_w = src->desc().w;
    int src_h = src->desc().h;
    int dst_w = dst->desc().w;
    int dst_h = dst->desc().h;

    gpuFBO_Desc src_desc{};
    setAttachment(src_desc.color[0], *src, 0);
    gpuFBO_Desc dst_desc{};
    setAttachment(dst_desc.color[0], *dst, 0);

    auto fbo_src = fbo_pool.acquire(src_desc);
    auto fbo_dst = fbo_pool.acquire(dst_desc);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_src->getId());
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_dst->getId());
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);

    glDisable(GL_SCISSOR_TEST);
    glBlitFramebuffer(0, 0, src_w, src_h, 0, 0, dst_w, dst_h, GL_COLOR_BUFFER_BIT, filter);

    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
}

static gpuRT_Handle runFilterEffect(
    const Effect& effect,
    gpuRenderTarget* rt,
    gpuRT_Handle&& source
) {
    gpuDbgScopedGroup dbg_grp("FilterEffect");

    auto& fbo_pool = rt->getRTPool()->getFboPool();

    auto target = rt->getRTPool()->acquire(source->desc);

    gpuFBO_Desc fbo_desc{};
    GLenum draw_buffers[gpuFBO_MAX_COLOR_ATTACHMENTS];
    std::fill(draw_buffers, draw_buffers + gpuFBO_MAX_COLOR_ATTACHMENTS, GL_NONE);
    {
        const auto& it = effect.fragment_outputs.begin();
        int loc = it->second;
        setAttachment(fbo_desc.color[loc], target, 0);
        draw_buffers[loc] = GL_COLOR_ATTACHMENT0 + loc;
    }

    auto fbo = fbo_pool.acquire(fbo_desc);
    if (!fbo) {
        return nullptr;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo->getId());
    glDrawBuffers(gpuFBO_MAX_COLOR_ATTACHMENTS, draw_buffers);

    auto fbsz = fbo->getSize();
    glViewport(0, 0, fbsz.x, fbsz.y);
    glScissor(0, 0, fbsz.x, fbsz.y);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    {
        const auto& it = effect.sampler_map.begin();
        int loc = it->second;
        glActiveTexture(GL_TEXTURE0 + loc);
        glBindTexture(textureTypeToGlTarget(source->tex->getType()), source->tex->getId());
    }

    glUseProgram(effect.program->getId());
    gpuDrawFullscreenTriangle();
    glUseProgram(0);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return target;
}
static void runFullscreenEffect(
    const Effect& effect,
    gpuRenderTarget* rt,
    std::initializer_list<NamedTexture> color_sources,
    std::initializer_list<NamedChannel> color_targets
) {
    gpuDbgScopedGroup dbg_grp("FullscreenEffect");

    auto& fbo_pool = rt->getRTPool()->getFboPool();

    gpuFBO_Desc fbo_desc{};
    GLenum draw_buffers[gpuFBO_MAX_COLOR_ATTACHMENTS];
    std::fill(draw_buffers, draw_buffers + gpuFBO_MAX_COLOR_ATTACHMENTS, GL_NONE);
    for(const auto& t : color_targets) {
        auto it = effect.fragment_outputs.find(std::string(t.name));
        if (it == effect.fragment_outputs.end()) {
            continue;
        }
        int loc = it->second;
        setAttachment(fbo_desc.color[loc], t.handle, 0);
        draw_buffers[loc] = GL_COLOR_ATTACHMENT0 + loc;
    }

    auto fbo = fbo_pool.acquire(fbo_desc);
    if (!fbo) {
        return;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo->getId());
    glDrawBuffers(gpuFBO_MAX_COLOR_ATTACHMENTS, draw_buffers);

    auto fbsz = fbo->getSize();
    glViewport(0, 0, fbsz.x, fbsz.y);
    glScissor(0, 0, fbsz.x, fbsz.y);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    for (auto s : color_sources) {
        auto it = effect.sampler_map.find(std::string(s.name));
        if (it == effect.sampler_map.end()) {
            continue;
        }
        int loc = it->second;
        glActiveTexture(GL_TEXTURE0 + loc);
        glBindTexture(s.texture.target, s.texture.id);
    }

    glUseProgram(effect.program->getId());
    gpuDrawFullscreenTriangle();
    glUseProgram(0);
    glBindVertexArray(0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void runPass(
    gpuPass* pass,
    gpuRenderBucket* bucket,
    gpuRenderTarget* target,
    const DRAW_PARAMS& params,
    std::initializer_list<NamedTexture> color_sources,
    std::initializer_list<NamedChannel> color_targets,
    const gpuRT_Handle& depth_targets,
    int array_layer = -1
) {
    if (pass->hasAnyFlags(PASS_FLAG_DISABLED | PASS_FLAG_NO_DRAW)) {
        return;
    }

    {
        // NOTE: At the moment commands_per_pass contains an array for each pass of the pipeline,
        // so i is equivalent to pipe_pass_id_t. Careful if changing in the future.
        auto& commands = bucket->commands_per_pass[pass->getId()];
        if (commands.size() > 1) {
            pass->sortCommands(commands.data(), commands.size(), params);
        }
    }

    gpuDbgScopedGroup dbg_grp(pass->getFullName());

    const gfxm::mat4& view = params.view;
    const gfxm::mat4& projection = params.projection;
    const int vp_width = params.viewport_width;
    const int vp_height = params.viewport_height;

    auto pipeline = gpuGetPipeline();
    pipeline->setCamera3d(projection, view);
    pipeline->setCamera3dPrev(projection, params.view_prev);
    pipeline->setViewportSize(vp_width, vp_height);
    pipeline->setViewportRectRatio(gfxm::vec4(params.vp_rect_ratio.min.x, params.vp_rect_ratio.min.y, params.vp_rect_ratio.max.x, params.vp_rect_ratio.max.y));
    pipeline->setTime(params.time);
    gpuGetPipeline()->updateParamBlocks();

    glDisable(GL_CULL_FACE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    glDisable(GL_LINE_SMOOTH);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);

    gpuGetPipeline()->bindUniformBuffers();
    gpuGetPipeline()->bindParamBlocks();
    if (pass->hasAnyFlags(PASS_FLAG_DISABLED | PASS_FLAG_NO_DRAW)) {
        return;
    }

    // TODO: Should guarantee pass' inputs always take first N sampler slots,
    // and bind input textures here.
    // Issue is, renderable variants scramble locations,
    // but forcing them means keying by locations in some way,
    // so pass base sets must become core in some way, so they imply the locations automatically
    std::array<gpuPass::SamplingData, 16> input_textures;
    linkSamplers(pass, color_sources, input_textures);

    gpuFrameBuffer* fbo2 = acquireFbo(target, pass, array_layer, color_targets, depth_targets);
    pass->onDraw(target, bucket, fbo2, pass->getId(), params);
}

static void runPass(
    const char* name,
    gpuRenderBucket* bucket,
    gpuRenderTarget* target,
    const DRAW_PARAMS& params,
    std::initializer_list<NamedTexture> color_sources,
    std::initializer_list<NamedChannel> color_targets,
    const gpuRT_Handle& depth_target,
    int array_layer = -1
) {
    auto pass = gpuGetPipeline()->getPass(name);
    if(!pass) return;
    runPass(pass, bucket, target, params, color_sources, color_targets, depth_target, array_layer);
}

gpuRT_Handle gpuDefaultRenderer::draw(gpuRenderBucket* bucket, EngineRenderView* rv, DRAW_PARAMS& params) {
    gpuRunSkinTasks();
    gpuUpdateTransformSync();

    gpuRenderTarget* tgt = rv->getRenderTarget();
    gpuRT_Pool* rt_pool = tgt->getRTPool();

    const int vp_width = params.viewport_width;
    const int vp_height = params.viewport_height;

    const GLenum FMT_FINAL = GL_RGB16F;
    const GLenum FMT_NORM = GL_RGBA;

    auto tex_albedo     = rt_pool->acquire("Albedo", gpuTextureType::Tex2d, vp_width, vp_height, GL_RGB16F);
    auto tex_pos        = rt_pool->acquire("Position", gpuTextureType::Tex2d, vp_width, vp_height, GL_RGB32F);
    auto tex_normal     = rt_pool->acquire("Normal", gpuTextureType::Tex2d, vp_width, vp_height, FMT_NORM);
    auto tex_ormm       = rt_pool->acquire("ORMM", gpuTextureType::Tex2d, vp_width, vp_height, GL_RGBA);
    auto tex_light      = rt_pool->acquire("Lightness", gpuTextureType::Tex2d, vp_width, vp_height, GL_RGB16F);
    auto tex_velocity   = rt_pool->acquire("VelocityMap", gpuTextureType::Tex2d, vp_width, vp_height, GL_RGB16F);
    auto tex_depth      = rt_pool->acquire("Depth", gpuTextureType::Tex2d, vp_width, vp_height, GL_DEPTH_COMPONENT32F);
    auto tex_final      = rt_pool->acquire("Final", gpuTextureType::Tex2d, vp_width, vp_height, FMT_FINAL);
    
    clearPass(
        tgt,
        { &tex_albedo, &tex_ormm, &tex_light, &tex_velocity, &tex_final },
        &tex_depth,
        gfxm::vec4(0, 0, 0, 0), 1.f
    );
    clearPass(
        tgt, { &tex_pos }, nullptr, gfxm::vec4(FLOAT_INF)
    );

    runPass(
        "Default", bucket, tgt, params,
        {},
        { 
            { "Albedo",         tex_albedo },
            { "Position",       tex_pos },
            { "Normal",         tex_normal },
            { "ORMM",           tex_ormm },
            { "Lightness",      tex_light },
            { "VelocityMap",    tex_velocity }
        }, tex_depth
    );

    {
        auto tex_normal2 = rt_pool->acquire(tex_normal->desc);
        blit(tgt, &tex_normal, &tex_normal2, GL_NEAREST);

        runPass(
            "Decals_GBuffer", bucket, tgt, params,
            {
                { "Normal", tex_normal2 },
                { "Depth", tex_depth }
            },
            {
                { "Albedo",         tex_albedo },
                { "Position",       tex_pos },
                { "Normal",         tex_normal },
                { "ORMM",           tex_ormm },
                { "Lightness",      tex_light },
                { "VelocityMap",    tex_velocity }
            }, nullptr
        );
    }

    {
        auto lssao = rt_pool->acquire("SSAO", gpuTextureType::Tex2d, 1024, 1024, GL_RED);
        runPass("SSAO/AO", bucket, tgt, params,
            {
                { "Normal", tex_normal },
                { "Position", tex_pos }
            },
            {
                { "SSAO", lssao }
            }, nullptr
        );
        auto lssao_blurred = rt_pool->acquire("SSAO_Blurred", gpuTextureType::Tex2d, 1024, 1024, GL_RED);
        runPass("SSAO/Blur", bucket, tgt, params,
            { { "SSAO", lssao } }, { { "SSAO", lssao_blurred } }, nullptr
        );
        runPass("SSAO/Blit", bucket, tgt, params,
            { { "SSAO", lssao_blurred } }, { { "ORMM", tex_ormm } }, nullptr
        );
    }

    runPass(
        "EnvironmentIBL", bucket, tgt, params,
        {
            { "Albedo",     tex_albedo },
            { "Position",   tex_pos },
            { "Normal",     tex_normal },
            { "ORMM",       tex_ormm },
        },
        {
            { "Lightness",  tex_light }
        }, nullptr
    );

    /*
    params.layer = -1;
    rseq_clear.run(bucket, tgt, params);

    auto& layers = bucket->getLayers();
    auto it = layers.begin();
    params.layer = *it;
    rseq_world.run(bucket, tgt, params);
    ++it;
    for (; it != layers.end(); ++it) {
        int layer = *it;
        params.layer = *it;
        rseq_layer.run(bucket, tgt, params);
        params.layer = -1; // Unnecessary, blit depth sequence has no passes that can utilize layers
        // TODO: Actually negative layers are now possible, so need to rethink how to signal "draw all layers immediately"
        // Might keep negative values as "draw all layers", then make cmds with negative layer no-ops
        rseq_blit_depth.run(bucket, tgt, params);
    }
    */

    const float C = params.projection[2][2];
    const float D = params.projection[3][2];
    const float zNear = D / (C - 1.f);
    const float zFar = D / (C + 1.f);

    const float shadowDistance = zFar;
    const float firstCascadeFar = 4.f;
    const float lambda = .8f; // blend between uniform and logarithmic cascade distribution
    const float casterPad = 150.f; // padding towards the sun to capture far casters
    const float shadowRes = float(SHADOW_RESOLUTION); // for shadowmap view snapping, to avoid shimmer

    float splits[N_CASCADES + 1];
    splits[0] = zNear;
    splits[N_CASCADES] = shadowDistance;
    if (N_CASCADES > 1) {
        const float first = gfxm::_min(firstCascadeFar, shadowDistance * .5f); // TODO: not sure about shadowDistance * .5f
        splits[1] = first;
        const int M = N_CASCADES - 1;
        for (int j = 1; j < M; ++j) {
            const float t = float(j) / float(M);
            const float uniform = first + (shadowDistance - first) * t;
            const float logarithmic = first * powf(shadowDistance / first, t);
            splits[j + 1] = gfxm::lerp(uniform, logarithmic, lambda);
        }
    }

    const gfxm::vec3 ldir = gfxm::normalize(gfxm::vec3(-1, -1, 1));
    const gfxm::vec3 up(0, 1, 0);
    const gfxm::mat4 invview = gfxm::inverse(params.view);
    const gfxm::mat4 lrot    = gfxm::lookAt(gfxm::vec3(0, 0, 0), ldir, up); // rotation only
    const gfxm::mat4 invlrot = gfxm::inverse(lrot);

    const float tx = 1.f / params.projection[0][0]; // tan(half fov x)
    const float ty = 1.f / params.projection[1][1]; // tan(half fov y)
    const float k = tx * tx + ty * ty;

    auto h_cascades = rt_pool->acquire("SM_Cascades", gpuTextureType::Array2d, 1024, 1024, GL_DEPTH_COMPONENT32F, N_CASCADES);
    for(int icascade = 0; icascade < N_CASCADES; ++icascade) {
        const float n = splits[icascade];
        const float f = splits[icascade + 1];

        float cz = 0.5f * (n + f) * (1.f + k);
        cz = gfxm::_min(cz, f);
        const gfxm::vec3 center_view(0.f, 0.f, -cz);
        const gfxm::vec3 far_corner(f * tx, f * ty, -f);
        float radius = gfxm::length(far_corner - center_view);
        radius = ceilf(radius * 16.f) / 16.f;

        gfxm::vec3 center = gfxm::vec3(invview * gfxm::vec4(center_view, 1.f));
        
        // Snap the center to whole shadow texels in light space (kills shimmering)
        const float texel = (2.f * radius) / shadowRes;
        gfxm::vec3 cl = gfxm::vec3(lrot * gfxm::vec4(center, 1.f));
        cl.x = floorf(cl.x / texel) * texel;
        cl.y = floorf(cl.y / texel) * texel;
        center = gfxm::vec3(invlrot * gfxm::vec4(cl, 1.f));

        gfxm::mat4 lview = gfxm::lookAt(center, center + ldir, up);

        // View-space z = -distance along ldir. The sun side is +z, so a negative
        // "near" pushes the near plane back toward the sun to catch off-slice casters.
        const float ortho_near = -(radius + casterPad);
        const float ortho_far  = radius;
        gfxm::mat4 lproj = gfxm::ortho(-radius, radius, -radius, radius, ortho_near, ortho_far);
        const float depthRange = ortho_far - ortho_near; // 2*radius + casterPad

        DRAW_PARAMS params2 = params;
        params2.view = lview;
        params2.view_prev = lview;
        params2.projection = lproj;
        //params2.viewport_x = 0;
        //params2.viewport_y = 0;
        //params2.viewport_width = rv->getWidth();
        //params2.viewport_height = rv->getHeight();
        params2.layer = -1;
        
        clearPass(tgt, {}, &h_cascades, gfxm::vec4(0, 0, 0, 0), 1.f, icascade);
        runPass(
            "Shadowmap", bucket, tgt, params2,
            {}, {}, h_cascades, icascade
        );

        gpuGetPipeline()->setCascadeParams(lview, lproj, f, 1.f / (2.f * radius), depthRange, icascade);
    }

    gpuGetPipeline()->setLightDir(-ldir);
    runPass(
        "ShadowmapTest", bucket, tgt, params,
        {
            { "SM_Cascades", h_cascades },
            { "Position", tex_pos },
            { "Normal", tex_normal },
        },
        {
            { "Lightness", tex_light }
        }, nullptr
    );
    
    runPass(
        "PBRCompose", bucket, tgt, params,
        {
            { "Albedo",     tex_albedo },
            { "Lightness",  tex_light },
            { "ORMM",       tex_ormm }
        },
        {
            { "Final",      tex_final }
        }, nullptr
    );

    runPass(
        "Decals", bucket, tgt, params,
        {
            { "Depth", tex_depth },
            { "Normal", tex_normal }
        },
        {
            { "Final", tex_final }
        }, nullptr
    );

    runPass(
        "Fog", bucket, tgt, params,
        {
            { "Depth", tex_depth }
        },
        {
            { "Final", tex_final }
        }, nullptr
    );

    runPass(
        "Skybox", bucket, tgt, params,
        {},
        { 
            { "Final", tex_final }
        }, tex_depth
    );

    {
        auto lfinal_small = rt_pool->acquire("FinalSmall", gpuTextureType::Tex2d, 512, 512, GL_RGB16F);
        blit(tgt, &tex_final, &lfinal_small, GL_LINEAR);

        runPass("HL2/Water", bucket, tgt, params,
            {
                { "Depth", tex_depth },
                { "Normal", tex_normal },
                { "FinalSmall", lfinal_small }
            },
            {
                { "Final", tex_final }
            }, nullptr
        );
    }

    runPass(
        "HL2/Translucent", bucket, tgt, params,
        {}, { { "Final", tex_final } }, tex_depth
    );

    tex_final = runFilterEffect(fx_gamma_tonemap, tgt, std::move(tex_final));

    runPass(
        "Error", bucket, tgt, params,
        {}, { { "Final", tex_final } }, nullptr
    );
    runPass(
        "Wireframe", bucket, tgt, params,
        {}, { { "Final", tex_final } }, tex_depth
    );

    runPass(
        "VFX", bucket, tgt, params,
        { { "Depth", tex_depth } }, { { "Final", tex_final } }, nullptr
    );

    tex_final = runFilterEffect(test_effect, tgt, std::move(tex_final));

    bucket->clear();
    return tex_final;
}

