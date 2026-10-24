#pragma once

#include <stdint.h>
#include "platform/gl/glextutil.h"
#include "gpu/texture/texture.hpp"



inline size_t gpu_rt_hashCombine(size_t seed, size_t v) {
    return seed ^ (v + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2));
}
inline size_t gpu_rt_bytesPerPixel(GLenum f) {
    switch (f) {
    case GL_R8:
    case GL_R8UI:
    case GL_R8I:
        return 1;
    case GL_RG8:
    case GL_R16F:
    case GL_R16UI:
    case GL_R16I:
    case GL_DEPTH_COMPONENT16:
        return 2;
    case GL_RGB8:
        return 4;
    case GL_RGBA8:
    case GL_SRGB8_ALPHA8:
    case GL_R32F:
    case GL_R32UI:
    case GL_R32I:
    case GL_RG16F:
    case GL_R11F_G11F_B10F:
    case GL_RGB10_A2:
    case GL_DEPTH_COMPONENT24:
    case GL_DEPTH_COMPONENT32:
    case GL_DEPTH_COMPONENT32F:
    case GL_DEPTH24_STENCIL8:
        return 4;
    case GL_RGBA16F:
    case GL_RG32F:
    case GL_RG32UI:
    case GL_RG32I:
    case GL_DEPTH32F_STENCIL8:
        return 8;
    case GL_RGBA32F:
    case GL_RGBA32UI:
    case GL_RGBA32I:
        return 16;
    default:
        assert(false);
        return 0;
    }
}

struct gpuRTDesc {
    int32_t w = 0;
    int32_t h = 0;
    GLenum  format = 0;
    int32_t layers = 1;
    gpuTextureType type = gpuTextureType::Tex2d;
    uint8_t mip_levels = 1;
    uint8_t samples = 1; // UNUSED, for multisample textures

    bool operator==(const gpuRTDesc& other) const {
        return w == other.w
            && h == other.h
            && layers == other.layers
            && format == other.format
            && type == other.type
            && samples == other.samples
            && mip_levels == other.mip_levels;
    }

    size_t hash() const {
        size_t out = 0;
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(w));
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(h));
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(layers));
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(format));
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(int32_t(type)));
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(int32_t(mip_levels)));
        out = gpu_rt_hashCombine(out, std::hash<int32_t>()(int32_t(samples)));
        return out;
    }
    size_t estimateByteSize() const {
        size_t faces = 1;
        if (type == gpuTextureType::Array2d) {
            faces = layers;
        } else if (type == gpuTextureType::Cube) {
            faces = 6;
        }
        size_t total = 0;
        size_t mw = (size_t)w, mh = (size_t)h;
        for (int i = 0; i < mip_levels; ++i) {
            total += mw * mh * gpu_rt_bytesPerPixel(format);
            mw = std::max<size_t>(1, mw / 2);
            mh = std::max<size_t>(1, mh / 2);
        }
        return total * faces * std::max<size_t>(1, samples);
    }
};

struct gpuRTDescHash {
    size_t operator() (const gpuRTDesc& d) const {
        return d.hash();
    }
};

struct gpuRenderTexture {
    GLuint      glid = 0;
    uint64_t    uid = 0;
    gpuRTDesc   desc;
    uint64_t    last_used_frame = 0;
    bool        in_use = false;
};

class gpuRTHandle {
    friend class gpuRTPool;
    gpuRTPool* m_pool = nullptr;
    gpuRenderTexture* m_tex = nullptr;

    gpuRTHandle(gpuRTPool* pool, gpuRenderTexture* tex) : m_pool(pool), m_tex(tex)
    {}
public:
    gpuRTHandle() = default;
    gpuRTHandle(const gpuRTHandle&) = delete;
    gpuRTHandle(gpuRTHandle&& other) noexcept
    : m_pool(other.m_pool), m_tex(other.m_tex) {
        other.m_pool = nullptr;
        other.m_tex = nullptr;
    }
    ~gpuRTHandle() {
        reset();
    }

    gpuRTHandle& operator=(const gpuRTHandle&) = delete;
    gpuRTHandle& operator=(gpuRTHandle&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        reset();
        m_pool = other.m_pool;
        m_tex = other.m_tex;
        other.m_pool = nullptr;
        other.m_tex = nullptr;
        return *this;
    }

    explicit operator bool() const { return m_tex != nullptr; }

    gpuRenderTexture* get() const { return m_tex; }
    gpuRenderTexture* operator->() const { return m_tex; }
    GLuint glName() const { return m_tex ? m_tex->glid : 0; }
    uint64_t uid() const { return m_tex ? m_tex->uid : 0; }
    const gpuRTDesc& desc() const { return m_tex->desc; }

    void reset();
};

class gpuRTPool {
    friend gpuRTHandle;
public:
    struct Stats {
        size_t live_count = 0;
        size_t live_bytes = 0;
        size_t pooled_count = 0;
        size_t pooled_bytes = 0;
        uint64_t created_total = 0;
        uint64_t reused_total = 0;
    };
private:
    uint64_t frame = 1;
    uint64_t next_uid = 1;

    std::unordered_map<uint64_t, std::unique_ptr<gpuRenderTexture>> storage;
    std::unordered_map<gpuRTDesc, std::vector<gpuRenderTexture*>, gpuRTDescHash> free_list;

    Stats stats;

    void release(gpuRenderTexture*);
    void destroy(gpuRenderTexture*);
public:
    gpuRTPool() = default;
    gpuRTPool(const gpuRTPool&) = delete;
    gpuRTPool& operator=(const gpuRTPool&) = delete;
    ~gpuRTPool();

    gpuRTHandle acquire(gpuTextureType type, int w, int h, GLenum fmt, int layers = 1, uint8_t mips = 1, uint8_t samples = 1);
    gpuRTHandle acquire(const gpuRTDesc& desc);

    Stats getStats() const { return stats; }
    void logStats() const;

    void beginFrame() { ++frame; }
    void trim(uint32_t max_idle_frames = 8);
    void releaseAllUnused();
};

