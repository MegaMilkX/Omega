#include "rt_pool.hpp"

#include <assert.h>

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


void gpuRTHandle::reset() {
    if(!m_tex) return;

    m_pool->release(m_tex);
    m_tex = nullptr;
    m_pool = nullptr;
}


void gpuRTPool::release(gpuRenderTexture* tex) {
    assert(tex && tex->in_use);
    tex->in_use = false;
    tex->last_used_frame = frame;

    free_list[tex->desc].push_back(tex);
    stats.live_count--;
    stats.live_bytes -= tex->desc.estimateByteSize();
    stats.pooled_count++;
    stats.pooled_bytes += tex->desc.estimateByteSize();
}
void gpuRTPool::destroy(gpuRenderTexture* tex) {
    assert(!tex->in_use);

    const uint64_t uid = tex->uid;
    // TODO:
    /*
    for (auto& l : listeners) {
        l.second(uid);
    }
    */
    glDeleteTextures(1, &tex->glid);
    storage.erase(uid);
}

gpuRTPool::~gpuRTPool() {
    assert(stats.live_count == 0 && "Render texture pool destroyed while there are live handles");
    std::vector<gpuRenderTexture*> all;
    all.reserve(storage.size());
    for (auto& kv : storage) {
        all.push_back(kv.second.get());
    }
    for (gpuRenderTexture* tex : all) {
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
static gpuRenderTexture* createTexture(const gpuRTDesc& desc, uint64_t uid) {
    auto* t = new gpuRenderTexture;
    t->uid = uid;
    t->desc = desc;

    switch (desc.type) {
    case gpuTextureType::Tex2d:
        if (desc.samples > 1) {
            glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &t->glid);
            glTextureStorage2DMultisample(t->glid, desc.samples, desc.format, desc.w, desc.h, GL_TRUE);
        } else {
            glCreateTextures(GL_TEXTURE_2D, 1, &t->glid);
            glTextureStorage2D(t->glid, desc.mip_levels, desc.format, desc.w, desc.h);
        }
        break;
    case gpuTextureType::Array2d:
        glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &t->glid);
        glTextureStorage3D(t->glid, desc.mip_levels, desc.format, desc.w, desc.h, desc.layers);
        break;
    case gpuTextureType::Cube:
        glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &t->glid);
        glTextureStorage2D(t->glid, desc.mip_levels, desc.format, desc.w, desc.h);
        break;
    default:
        assert(false);
        return nullptr;
    }

    LOG(std::format(
        "Target texture created: [{}, {}], fmt: {}, layers: {}, type: {}, mips: {}, samples: {}",
        desc.w, desc.h, glPixelFormatToString(desc.format), desc.layers, gpuTextureTypeToString(desc.type), desc.mip_levels, desc.samples
    ));

    if (desc.samples <= 1) {
        const bool depth_or_int = isDepthFormat(desc.format) || isDepthStencilFormat(desc.format) || isIntegerFormat(desc.format);
        const GLint filter = depth_or_int ? GL_NEAREST : GL_LINEAR;
        glTextureParameteri(t->glid, GL_TEXTURE_MIN_FILTER, desc.mip_levels > 1 && !depth_or_int ? GL_LINEAR_MIPMAP_LINEAR : filter);
        glTextureParameteri(t->glid, GL_TEXTURE_MAG_FILTER, filter);
        glTextureParameteri(t->glid, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(t->glid, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    return t;
}

gpuRTHandle gpuRTPool::acquire(gpuTextureType type, int w, int h, GLenum fmt, int layers, uint8_t mips, uint8_t samples) {
    return acquire(
        gpuRTDesc{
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
gpuRTHandle gpuRTPool::acquire(const gpuRTDesc& desc) {
    assert(desc.w > 0 && desc.h > 0 && desc.format != 0);

    gpuRenderTexture* tex = nullptr;

    auto it = free_list.find(desc);
    if (it != free_list.end() && !it->second.empty()) {
        tex = it->second.back();
        it->second.pop_back();
        stats.pooled_count--;
        stats.pooled_bytes -= desc.estimateByteSize();
        stats.reused_total++;
    } else {
        tex = createTexture(desc, next_uid++);
        storage.emplace(tex->uid, std::unique_ptr<gpuRenderTexture>(tex));
        stats.created_total++;
    }

    assert(!tex->in_use);
    tex->in_use = true;
    stats.live_count++;
    stats.live_bytes += desc.estimateByteSize();

    return gpuRTHandle(this, tex);
}

void gpuRTPool::logStats() const {
    LOG_DBG("=== RT Pool Stats ===");
    LOG_DBG(std::format("\tlive_count: {}, live_bytes: {}", stats.live_count, stats.live_bytes));
    LOG_DBG(std::format("\tpooled_count: {}, pooled_bytes: {}", stats.pooled_count, stats.pooled_bytes));
    LOG_DBG(std::format("\tcreated_total: {}, reused_total: {}", stats.created_total, stats.reused_total));
    LOG_DBG("=====================");
}

void gpuRTPool::trim(uint32_t max_idle_frames) {
    for (auto it = free_list.begin(); it != free_list.end();) {
        auto& vec = it->second;

        size_t first_keep = 0;
        while (first_keep < vec.size() && frame - vec[first_keep]->last_used_frame > max_idle_frames) {
            ++first_keep;
        }

        for (size_t i = 0; i < first_keep; ++i) {
            gpuRenderTexture* tex = vec[i];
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

void gpuRTPool::releaseAllUnused() {
    for (auto& kv : free_list) {
        for (gpuRenderTexture* tex : kv.second) {
            stats.pooled_count--;
            stats.pooled_bytes -= tex->desc.estimateByteSize();
            destroy(tex);
        }
    }
    free_list.clear();
}

