#include "compiled_renderable_desc.hpp"

#include "gpu/gpu_util.hpp"
#include "gpu/gpu.hpp"
#include "gpu/gpu_renderable.hpp"
#include "gpu/gpu_material.hpp"
#include "resource_manager/resource_manager.hpp"
#include "gpu/vao/vao_desc.hpp"


void gpuBindMeshBuffers(const gpuMeshView* view, const gpuMeshBindOps& ops) {
    for (int i = 0; i < ops.ops.size(); ++i) {
        const auto& op = ops.ops[i];
        auto& strm = view->streams[op.stream_identifier];
        glBindVertexBuffer(op.binding_index, strm.buf, op.offset_adjust, op.stride);
    }
}

bool gpuMakeVaoDesc(
    const gpuShaderProgram* prog, const gpuMeshVtxDesc& mesh_desc,
    gpuVAO_Desc& vao_desc, gpuMeshBindOps& bind_ops
) {
    const auto& prog_attribs = prog->getAttribTable();

    for (auto& kv : mesh_desc.streams) {
        auto stream_identifier = kv.first;
        const auto& strm = kv.second;
        
        struct Hit {
            uint32_t loc;
            const gpuMeshVtxAttrib* a;
        };
        Hit hits[GPU_MAX_VERTEX_ATTRIBS];
        int nhits = 0;
        uint32_t min_loc = ~0u;
        uint32_t min_offset = ~0u;

        for (const auto& a : strm.attribs) {
            auto it = prog_attribs.find(a.attrib_guid);
            if (it == prog_attribs.end()) continue;

            uint32_t loc = it->second;

            if (loc >= GPU_MAX_VERTEX_ATTRIBS) {
                // TODO: error
                assert(false);
                continue;
            }

            if (vao_desc.attribs[loc].enabled()) {
                // TODO: error, duplicate mesh attribute
                assert(false);
                continue;
            }

            hits[nhits++] = { loc, &a };
            min_loc = std::min(min_loc, loc);
            min_offset = std::min(min_offset, a.rel_offset);
        }
        if (nhits == 0) {
            // Program doesn't read any attribs from this stream
            continue;
        }

        const uint8_t binding_index = uint8_t(min_loc);
        for (int j = 0; j < nhits; ++j) {
            uint32_t loc = hits[j].loc;
            const auto* a = hits[j].a;
            const auto* d = VFMT::getAttribDesc(a->attrib_guid);
            auto& o = vao_desc.attribs[loc];
            o.set_binding_index(binding_index);
            o.set_count(d->count);
            o.set_type(GPU_GLenumToAttribType(d->gl_type));
            o.set_normalized(d->normalized);
            o.relative_offset = int(a->rel_offset - min_offset);
            o.set_divisor(strm.divisor); // duplicated per attribute, but it allows to keep gpuVAO_Desc at 64bytes
        }
        bind_ops.ops.push_back({ stream_identifier, min_offset, strm.stride, binding_index });
    }

    return true;
}

#include "gpu/program_lib.hpp"

static PassResolution error_pass_resolution = {
    "Error", GPU_BLEND_MODE::BLEND, 0, false
};

static GPU_RenderDomain meshDescTypeToRenderDomain(GPU_MESH_DESC_TYPE type) {
    switch (type) {
    case GPU_MESH_DESC_TYPE::GENERIC:
    case GPU_MESH_DESC_TYPE::SPRITE:
    case GPU_MESH_DESC_TYPE::TEXT:
        return GPU_RenderDomain::Surface;
    case GPU_MESH_DESC_TYPE::DECAL:
        return GPU_RenderDomain::Decal;
    case GPU_MESH_DESC_TYPE::LINE:
    case GPU_MESH_DESC_TYPE::GIZMO:
        return GPU_RenderDomain::Overlay;
    }
    return GPU_RenderDomain::Unspecified;
}

static bool getDefaultPassResolution(GPU_RenderDomain domain, PassResolution& out) {
    switch (domain) {
    case GPU_RenderDomain::Surface:
        out = { "Default", GPU_BLEND_MODE::OVERWRITE, GPU_DEPTH_WRITE | GPU_DEPTH_TEST | GPU_BACKFACE_CULLING, true };
        return true;
    case GPU_RenderDomain::Decal:
        out = { "Decals_GBuffer", GPU_BLEND_MODE::OVERWRITE, GPU_BACKFACE_CULLING, false };
        return true;
    case GPU_RenderDomain::Overlay:
        out = { "Overlay", GPU_BLEND_MODE::BLEND, GPU_DEPTH_WRITE | GPU_DEPTH_TEST, false };
        return true;
    }
    out = { "Error", GPU_BLEND_MODE::OVERWRITE, 0, false };
    return false;
}

static void resolveMaterialParams(GPU_INTERMEDIATE_PASS_DESC* pass, const gpuMaterial* mat, GPU_BLEND_MODE in_blending, draw_flags_t in_draw_flags) {
    GPU_BLEND_MODE blending = in_blending;
    draw_flags_t draw_flags = in_draw_flags;

    if(mat) {
        // Blending already covered by Material::resolvePass
        //blending = mat->getBlendingMode();

        draw_flags = mat->getDepthTest() ? (draw_flags | GPU_DEPTH_TEST) : (draw_flags & ~GPU_DEPTH_TEST);
        draw_flags = mat->getDepthWrite() ? (draw_flags | GPU_DEPTH_WRITE) : (draw_flags & ~GPU_DEPTH_WRITE);
        draw_flags = mat->getStencilTest() ? (draw_flags | GPU_STENCIL_TEST) : (draw_flags & ~GPU_STENCIL_TEST);
        draw_flags = mat->getBackfaceCulling() ? (draw_flags | GPU_BACKFACE_CULLING) : (draw_flags & ~GPU_BACKFACE_CULLING);
    }

    pass->blend_mode = blending;
    pass->draw_flags = draw_flags;
}
void resolveRenderable(GPU_INTERMEDIATE_RENDERABLE_CONTEXT& ctx, const gpuMeshBase* mesh, const gpuMaterial* mat) {
    if (!mesh) {
        return;
    }

    GPU_RenderDomain domain = meshDescTypeToRenderDomain(mesh->getType());
    PassResolution reso = {};
    if (!getDefaultPassResolution(domain, reso)) {
        reso = error_pass_resolution;
        mat = nullptr;
    }

    if (mat) {
        if (!mat->resolvePass(domain, reso)) {
            reso = error_pass_resolution;
            mat = nullptr;
        }
    }

    bool cast_shadows = reso.cast_shadows; // TODO: Material should have a say

    // Primary pass
    int pipe_pass_id = gpuGetPipeline()->getPassId(reso.pass_name);
    if(pipe_pass_id >= 0) {
        GPU_INTERMEDIATE_PASS_DESC* pass = ctx.getOrCreatePass(pipe_pass_id);
        if (mat) {
            pass->material_shader_key = mat->getShaderKey();
            if (mat->hasVertexShaders()) {
                pass->material_vertex_shaders = mat->getVertexShaders();
            }
            if (mat->hasFragmentShaders()) {
                pass->material_fragment_shaders = mat->getFragmentShaders();
            }
        }
        resolveMaterialParams(pass, mat, reso.blend_mode, reso.draw_flags);
    }

    // Shadows
    if (cast_shadows) {
        GPU_INTERMEDIATE_PASS_DESC* pass = ctx.getOrCreatePass(gpuGetPipeline()->getPassId("Shadowmap"));
        if(mat) {
            pass->material_shader_key = mat->getShaderKey();
            if (mat->hasVertexShaders()) {
                pass->material_vertex_shaders = mat->getVertexShaders();
            }
            if (mat->hasFragmentShaders()) {
                pass->material_fragment_shaders = mat->getFragmentShaders();
            }
        }
        resolveMaterialParams(pass, mat, GPU_BLEND_MODE::BLEND, GPU_DEPTH_TEST | GPU_DEPTH_WRITE | GPU_BACKFACE_CULLING);
    }

    // Wireframe
    {
        GPU_INTERMEDIATE_PASS_DESC* wire_pass = ctx.getOrCreatePass(gpuGetPipeline()->getPassId("Wireframe"));
        wire_pass->blend_mode = GPU_BLEND_MODE::BLEND;
        wire_pass->draw_flags = GPU_DEPTH_WRITE | GPU_DEPTH_TEST;
        if(mat) {
            wire_pass->material_shader_key = mat->getShaderKey();
            if (mat->hasVertexShaders()) {
                wire_pass->material_vertex_shaders = mat->getVertexShaders();
            }
        }
    }
}

static void applyMeshTypeShaders(GPU_MESH_DESC_TYPE t, GPU_INTERMEDIATE_PASS_DESC& pass) {
    auto res = gpuGetDevice()->getSharedResources();
    pass.attrib_vertex_shaders   = res->getAttribVertexShader(t);
    pass.attrib_geometry_shaders = res->getAttribGeometryShader(t);
    pass.attrib_fragment_shaders = res->getAttribFragmentShader(t);
}

bool gpuCompileRenderablePasses(
    gpuCompiledRenderableDesc* binding,
    const gpuRenderable* renderable,
    const gpuMaterial* material,
    const gpuMeshBase* mesh,
    const gpuInstancingDesc* inst_desc
) {
    assert(mesh);
    binding->pass_array.clear();

    GPU_INTERMEDIATE_RENDERABLE_CONTEXT ctx;

    GPU_Role role = renderable->role;
    if (material && material->getRoleOverride().has_value()) {
        role = material->getRoleOverride().value();
    }
    
    //gpuGetPipeline()->resolveRenderableRole(role, ctx, material);
    resolveRenderable(ctx, mesh, material);

    for (int i = 0; i < GPU_EFFECT_COUNT; ++i) {
        auto e_tpl = static_cast<GPU_Effect>(i);
        if ((renderable->effect_flags & (1 << i)) == 0) {
            continue;
        }
        gpuGetPipeline()->resolveRenderableEffect(e_tpl, ctx, material);
    }

    // Get base shaders from pipeline passes
    for (auto it = ctx.pass_map.begin(); it != ctx.pass_map.end(); ++it) {
        pipe_pass_id_t pip_pass_id = it->first;
        GPU_INTERMEDIATE_PASS_DESC* int_pass = &it->second;

        int_pass->base_shaders.clear(); // Should be empty, but just in case
        auto pipe_pass = gpuGetPipeline()->getPass(pip_pass_id);
        auto base_shaders = pipe_pass->getBaseShaderSets();
        for (auto base_shader_set : base_shaders) {
            int_pass->base_shaders.push_back(base_shader_set.get());
        }

        applyMeshTypeShaders(mesh->getType(), *int_pass);
        if (inst_desc) {
            // TODO: remove gpuInstancingDesc::apply as you did with mesh desc
            inst_desc->apply(*int_pass);
        }
        if (!int_pass->to_world_vertex_shaders) {
            int_pass->to_world_vertex_shaders = gpuGetDevice()->getSharedResources()->getToWorldShader();
        }
    }

    if(material) {
        renderable->material_version = material->getVersion();

        // Per pass overrides
        /*
        for (int i = 0; i < material->passCount(); ++i) {
            auto mat_pass = material->getPass(i);
            pipe_pass_id_t pip_pass_id = mat_pass->getPipelineIdx();
            auto int_pass = ctx.getOrCreatePass(pip_pass_id);
            if (mat_pass->shaderSetCount()) {
                int_pass->base_shaders.clear();
                for (int j = 0; j < mat_pass->shaderSetCount(); ++j) {
                    int_pass->base_shaders.push_back(mat_pass->getShaderSet(j));
                }
            }
            int_pass->blend_mode = mat_pass->blend_mode;
            int_pass->draw_flags = 0;
            int_pass->draw_flags |= mat_pass->depth_write ? GPU_DEPTH_WRITE : 0;
            int_pass->draw_flags |= mat_pass->depth_test ? GPU_DEPTH_TEST : 0;
            int_pass->draw_flags |= mat_pass->cull_faces ? GPU_BACKFACE_CULLING : 0;
            int_pass->draw_flags |= mat_pass->stencil_test ? GPU_STENCIL_TEST : 0;
        }*/
    }

    for (auto it = ctx.pass_map.begin(); it != ctx.pass_map.end(); ++it) {
        pipe_pass_id_t pip_pass_id = it->first;
        GPU_INTERMEDIATE_PASS_DESC* int_pass = &it->second;

        auto& rpd = binding->pass_array.emplace_back();
        rpd.pass = pip_pass_id;
        rpd.blend_mode = int_pass->blend_mode;
        rpd.draw_flags = int_pass->draw_flags;
        rpd.state_identity = uint32_t(rpd.draw_flags) | (uint32_t(rpd.blend_mode) << 16);

        PassShaderKey key;
        key.use_material_vertex = int_pass->material_vertex_shaders != 0;
        key.use_material_fragment = int_pass->material_fragment_shaders != 0;
        key.use_attrib_vertex = int_pass->attrib_vertex_shaders != 0;
        key.use_attrib_geometry = int_pass->attrib_geometry_shaders != 0;
        key.use_attrib_fragment = int_pass->attrib_fragment_shaders != 0;

        for (int i = 0; i < int_pass->base_shaders.size(); ++i) {
            gpuCompilePassShaderSet(*int_pass, int_pass->base_shaders[i], key);
        }

        gpuCompileGenericShaderSet(*int_pass, int_pass->attrib_vertex_shaders, nullptr);
        gpuCompileGenericShaderSet(*int_pass, int_pass->attrib_geometry_shaders, nullptr);
        gpuCompileGenericShaderSet(*int_pass, int_pass->attrib_fragment_shaders, nullptr);

        TransformShaderKey transform_key;
        transform_key.mode = renderable->dbg_billboard ? GPU_TransformMode::Billboard : GPU_TransformMode::World;
        gpuCompileTransformShaderSet(*int_pass, int_pass->to_world_vertex_shaders, transform_key);

        gpuCompileGenericShaderSet(*int_pass, int_pass->material_vertex_shaders, int_pass->material_shader_key);
        gpuCompileGenericShaderSet(*int_pass, int_pass->material_fragment_shaders, int_pass->material_shader_key);

        rpd.prog = gpuGetProgram(int_pass->shaders.data(), int_pass->shaders.size());
        if (!rpd.prog) {
            LOG_ERR("gpuGetProgram failed, shader set list: ");
            if(int_pass->base_shaders.size()) {
                LOG_ERR("Base shaders: ");
                for (int k = 0; k < int_pass->base_shaders.size(); ++k) {
                    LOG_ERR(int_pass->base_shaders[k]->dbgGetName());
                }
            }
            if (int_pass->material_vertex_shaders) {
                LOG_ERR("Material vertex shaders: ");
                LOG_ERR(int_pass->material_vertex_shaders->dbgGetName());
            }
            if (int_pass->material_fragment_shaders) {
                LOG_ERR("Material fragment shaders: ");
                LOG_ERR(int_pass->material_fragment_shaders->dbgGetName());
            }
            if (int_pass->attrib_vertex_shaders) {
                LOG_ERR("Attribute vertex shaders: ");
                LOG_ERR(int_pass->attrib_vertex_shaders->dbgGetName());
            }
            if (int_pass->attrib_fragment_shaders) {
                LOG_ERR("Attribute fragment shaders: ");
                LOG_ERR(int_pass->attrib_fragment_shaders->dbgGetName());
            }
            if (int_pass->to_world_vertex_shaders) {
                LOG_ERR("To World vertex shaders: ");
                LOG_ERR(int_pass->to_world_vertex_shaders->dbgGetName());
            }
            return false;
        }

        if (!gpuGetPipeline()->validateProgram(rpd.prog.get())) {
            return false;
        }

        for (auto kv : int_pass->textures) {
            const auto& sampler_name = kv.first;
            ShaderSamplerSet::Sampler sampler = kv.second;
            sampler.slot = rpd.prog->getDefaultSamplerSlot(sampler_name.c_str());
            if (sampler.slot < 0) {
                continue;
            }
            rpd.sampler_set.add(sampler);
        }
    }

    for (int i = 0; i < binding->pass_array.size(); ++i) {
        auto& compiled_pass_data = binding->pass_array[i];
        auto prog = compiled_pass_data.prog.get();
        gpuVAO_Desc vao_desc = {};
        gpuMakeVaoDesc(prog, *mesh->getView()->format, vao_desc, compiled_pass_data.bind_ops);
        if (inst_desc) {
            gpuMakeVaoDesc(prog, *inst_desc->getView()->format, vao_desc, compiled_pass_data.inst_bind_ops);
        }
        compiled_pass_data.vao = gpuGetDevice()->getVaoPool()->acquire(vao_desc);
        compiled_pass_data.topology = mesh->getTopology();
    }

    return true;
}

