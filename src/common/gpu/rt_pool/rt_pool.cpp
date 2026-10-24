#include "rt_pool.hpp"
#include <assert.h>
#include "gpu/texture/texture2d.hpp"
#include "gpu/texture/array_texture2d.hpp"


std::string glPixelFormatToString(GLenum value) {
    switch (value) {
    // --- Internal Texture Formats ---
    case GL_RGBA8:                  return "GL_RGBA8";
    case GL_RGB8:                   return "GL_RGB8";
    case GL_RGBA16F:                return "GL_RGBA16F";
    case GL_RGB16F:                 return "GL_RGB16F";
    case GL_RGBA32F:                return "GL_RGBA32F";
    case GL_RGB32F:                 return "GL_RGB32F";
    case GL_R8:                     return "GL_R8";
    case GL_RG8:                    return "GL_RG8";
    case GL_R16F:                   return "GL_R16F";
    case GL_R32F:                   return "GL_R32F";
    case GL_DEPTH_COMPONENT:        return "GL_DEPTH_COMPONENT";
    case GL_DEPTH_COMPONENT16:      return "GL_DEPTH_COMPONENT16";
    case GL_DEPTH_COMPONENT24:      return "GL_DEPTH_COMPONENT24";
    case GL_DEPTH_COMPONENT32:     return "GL_DEPTH_COMPONENT32";
    case GL_DEPTH_COMPONENT32F:     return "GL_DEPTH_COMPONENT32F";
    case GL_DEPTH24_STENCIL8:       return "GL_DEPTH24_STENCIL8";
    case GL_DEPTH32F_STENCIL8:      return "GL_DEPTH32F_STENCIL8";
    // --- Pixel Data Formats ---
    case GL_RGBA:                   return "GL_RGBA";
    case GL_RGB:                    return "GL_RGB";
    case GL_RG:                     return "GL_RG";
    case GL_RED:                    return "GL_RED";
    case GL_BGRA:                   return "GL_BGRA";
    case GL_BGR:                    return "GL_BGR";
    case GL_STENCIL_INDEX:          return "GL_STENCIL_INDEX";
    default:
        return "UNKNOWN(" + std::to_string(value) + ")";
    }
}


void gpuRT_Handle::reset() {
    if(!m_tex) return;

    m_pool->release(m_tex);
    m_tex = nullptr;
    m_pool = nullptr;
}


void gpuRT_Pool::release(gpuRT_Entry* tex) {
    assert(tex && tex->in_use);
    tex->in_use = false;
    tex->last_used_frame = frame;

    free_list[tex->desc].push_back(tex);
    stats.live_count--;
    stats.live_bytes -= tex->desc.estimateByteSize();
    stats.pooled_count++;
    stats.pooled_bytes += tex->desc.estimateByteSize();
}
void gpuRT_Pool::destroy(gpuRT_Entry* tex) {
    assert(!tex->in_use);

    const uint64_t uid = tex->uid;
    // TODO:
    /*
    for (auto& l : listeners) {
        l.second(uid);
    }
    */
    storage.erase(uid);
}

gpuRT_Pool::~gpuRT_Pool() {
    assert(stats.live_count == 0 && "Render texture pool destroyed while there are live handles");
    std::vector<gpuRT_Entry*> all;
    all.reserve(storage.size());
    for (auto& kv : storage) {
        all.push_back(kv.second.get());
    }
    for (gpuRT_Entry* tex : all) {
        destroy(tex);
    }
}

static bool isDepthFormat(GLenum f) {
    return f == GL_DEPTH_COMPONENT16
        || f == GL_DEPTH_COMPONENT24
        || f == GL_DEPTH_COMPONENT32
        || f == GL_DEPTH_COMPONENT32F;
}
static bool isDepthStencilFormat(GLenum f) {
    return f == GL_DEPTH24_STENCIL8
        || f == GL_DEPTH32F_STENCIL8;
}
static bool isIntegerFormat(GLenum f) {
    switch (f) {
    case GL_R8UI: case GL_R16UI: case GL_R32UI: case GL_RG32UI: case GL_RGBA32UI:
    case GL_R8I:  case GL_R16I:  case GL_R32I:  case GL_RG32I:  case GL_RGBA32I:
        return true;
    default:
        return false;
    }
}
static int channelCountFromFormat(GLint fmt) {
    switch (fmt) {
    case GL_RED:
    case GL_DEPTH_COMPONENT:
    case GL_DEPTH_COMPONENT16:
    case GL_DEPTH_COMPONENT24:
    case GL_DEPTH_COMPONENT32F:
        return 1;
    case GL_RG:
        return 2;
    case GL_RGB:
    case GL_SRGB:
    case GL_RGB16F:
    case GL_RGB32F:
        return 3;
    case GL_RGBA:
    case GL_RGBA16F:
    case GL_RGBA32F:
        return 4;
    }
    return 0;
}
static GLenum componentTypeFromFormat(GLint fmt) {
    switch (fmt) {
    case GL_RGB16F:
    case GL_RGB32F:
    case GL_RGBA16F:
    case GL_RGBA32F:
        return GL_FLOAT;
    }
    return GL_UNSIGNED_BYTE;
}
/*
static void initTargetTexture2d(
    gpuTexture2d* tex,
    gpuPipeline::RenderChannel& rtdesc,
    int layer_idx, int width, int height
) {
    const int nchannels = channelCountFromFormat(rtdesc.format);
    if (nchannels == 0) {
        LOG_ERR("Render target format not supported!");
        assert(false);
        return;
    }
    const GLenum component_type = componentTypeFromFormat(rtdesc.format);

    tex->changeFormat(rtdesc.format, width, height, nchannels, component_type);

    tex->setWrapMode(rtdesc.wrap_mode);
    tex->setBorderColor(rtdesc.border_color);

    tex->_setDbgName(std::format("{}-{}", rtdesc.name, layer_idx));
    GL_CHECK(;);
}
static void initTargetArrayTexture2d(
    gpuArrayTexture2d* tex,
    gpuPipeline::RenderChannel& rtdesc,
    int layer_idx, int width, int height
) {
    const int nchannels = channelCountFromFormat(rtdesc.format);
    if (nchannels == 0) {
        LOG_ERR("Render target format not supported!");
        assert(false);
        return;
    }

    tex->init(rtdesc.format, width, height, rtdesc.depth, nchannels);

    tex->setWrapMode(rtdesc.wrap_mode);
    tex->setBorderColor(rtdesc.border_color);

    tex->_setDbgName(std::format("{}-{}", rtdesc.name, layer_idx));
    GL_CHECK(;);
}
*/
static gpuRT_Entry* createTexture(const gpuRT_Desc& desc, uint64_t uid) {
    auto* t = new gpuRT_Entry;
    t->uid = uid;
    t->desc = desc;

    switch (desc.type) {
    case gpuTextureType::Tex2d: {
        if (desc.samples > 1) {
            assert(false);
            delete t;
            return nullptr;
            //glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &t->glid);
            //glTextureStorage2DMultisample(t->glid, desc.samples, desc.format, desc.w, desc.h, GL_TRUE);
        } else {
            const int nchannels = channelCountFromFormat(desc.format);
            if (nchannels == 0) {
                LOG_ERR("Render target format not supported!");
                assert(false);
                return nullptr;
            }
            const GLenum component_type = componentTypeFromFormat(desc.format);
            auto& ptex = t->tex;
            ptex.reset(new gpuTexture2d());
            auto tex = static_cast<gpuTexture2d*>(ptex.get());

            tex->changeFormat(desc.format, desc.w, desc.h, nchannels, component_type);

            tex->setWrapMode(desc.wrap_mode);
            tex->setBorderColor(desc.border_color);

            tex->_setDbgName(std::format("{}-{}", desc.dbg_name, uid));
            GL_CHECK(;);
        }
        break;
    }
    case gpuTextureType::Array2d: {
        const int nchannels = channelCountFromFormat(desc.format);
        if (nchannels == 0) {
            LOG_ERR("Render target format not supported!");
            assert(false);
            return nullptr;
        }

        auto& ptex = t->tex;
        ptex.reset(new gpuArrayTexture2d());
        auto tex = static_cast<gpuArrayTexture2d*>(ptex.get());

        tex->init(desc.format, desc.w, desc.h, desc.layers, nchannels);

        tex->setWrapMode(desc.wrap_mode);
        tex->setBorderColor(desc.border_color);

        tex->_setDbgName(std::format("{}-{}", desc.dbg_name, uid));
        GL_CHECK(;);
        break;
    }
    case gpuTextureType::Cube:
        assert(false);
        delete t;
        return nullptr;
        //glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &t->glid);
        //glTextureStorage2D(t->glid, desc.mip_levels, desc.format, desc.w, desc.h);
        break;
    default:
        assert(false);
        delete t;
        return nullptr;
    }

    LOG(std::format(
        "Target texture created: [{}, {}], fmt: {}, layers: {}, type: {}, mips: {}, samples: {}",
        desc.w, desc.h, glPixelFormatToString(desc.format), desc.layers, gpuTextureTypeToString(desc.type), desc.mip_levels, desc.samples
    ));
    /*
    if (desc.samples <= 1) {
        const bool depth_or_int = isDepthFormat(desc.format) || isDepthStencilFormat(desc.format) || isIntegerFormat(desc.format);
        const GLint filter = depth_or_int ? GL_NEAREST : GL_LINEAR;
        glTextureParameteri(t->glid, GL_TEXTURE_MIN_FILTER, desc.mip_levels > 1 && !depth_or_int ? GL_LINEAR_MIPMAP_LINEAR : filter);
        glTextureParameteri(t->glid, GL_TEXTURE_MAG_FILTER, filter);
        glTextureParameteri(t->glid, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(t->glid, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }*/
    return t;
}

gpuRT_Handle gpuRT_Pool::acquire(const char* dbg_name, gpuTextureType type, int w, int h, GLenum fmt, int layers, uint8_t mips, uint8_t samples) {
    return acquire(
        gpuRT_Desc{
            .dbg_name = dbg_name,
            .w = w,
            .h = h,
            .format = fmt,
            .layers = layers,
            .type = type,
            .mip_levels = mips,
            .samples = samples
        }
    );
}
gpuRT_Handle gpuRT_Pool::acquire(const gpuRT_Desc& desc) {
    assert(desc.w > 0 && desc.h > 0 && desc.format != 0);

    gpuRT_Entry* tex = nullptr;

    auto it = free_list.find(desc);
    if (it != free_list.end() && !it->second.empty()) {
        tex = it->second.back();
        it->second.pop_back();
        stats.pooled_count--;
        stats.pooled_bytes -= desc.estimateByteSize();
        stats.reused_total++;
    } else {
        tex = createTexture(desc, next_uid++);
        storage.emplace(tex->uid, std::unique_ptr<gpuRT_Entry>(tex));
        stats.created_total++;
    }

    assert(!tex->in_use);
    tex->in_use = true;
    stats.live_count++;
    stats.live_bytes += desc.estimateByteSize();

    return gpuRT_Handle(this, tex);
}

void gpuRT_Pool::logStats() const {
    LOG_DBG("=== RT Pool Stats ===");
    LOG_DBG(std::format("\tlive_count: {}, live_bytes: {}", stats.live_count, stats.live_bytes));
    LOG_DBG(std::format("\tpooled_count: {}, pooled_bytes: {}", stats.pooled_count, stats.pooled_bytes));
    LOG_DBG(std::format("\tcreated_total: {}, reused_total: {}", stats.created_total, stats.reused_total));
    LOG_DBG("=====================");
}

void gpuRT_Pool::trim(uint32_t max_idle_frames) {
    for (auto it = free_list.begin(); it != free_list.end();) {
        auto& vec = it->second;

        size_t first_keep = 0;
        while (first_keep < vec.size() && frame - vec[first_keep]->last_used_frame > max_idle_frames) {
            ++first_keep;
        }

        for (size_t i = 0; i < first_keep; ++i) {
            gpuRT_Entry* tex = vec[i];
            stats.pooled_count--;
            stats.pooled_bytes -= tex->desc.estimateByteSize();
            destroy(tex);
        }
        vec.erase(vec.begin(), vec.begin() + first_keep);

        if (vec.empty()) {
            it = free_list.erase(it);
        } else {
            ++it;
        }
    }
}

void gpuRT_Pool::releaseAllUnused() {
    for (auto& kv : free_list) {
        for (gpuRT_Entry* tex : kv.second) {
            stats.pooled_count--;
            stats.pooled_bytes -= tex->desc.estimateByteSize();
            destroy(tex);
        }
    }
    free_list.clear();
}

