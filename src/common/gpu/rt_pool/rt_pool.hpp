#pragma once

#include <string>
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

struct gpuRT_Desc {
    std::string dbg_name;
    int32_t w = 0;
    int32_t h = 0;
    GLenum  format = 0;
    int32_t layers = 1;
    gpuTextureType type = gpuTextureType::Tex2d;
    GPU_TEXTURE_WRAP wrap_mode;
    gfxm::vec4 border_color;
    uint8_t mip_levels = 1;
    uint8_t samples = 1; // UNUSED, for multisample textures

    bool operator==(const gpuRT_Desc& other) const {
        return w == other.w
            && h == other.h
            && layers == other.layers
            && format == other.format
            && type == other.type
            && wrap_mode == other.wrap_mode
            && border_color.x == border_color.x
            && border_color.y == border_color.y
            && border_color.z == border_color.z
            && border_color.w == border_color.w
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
    size_t operator() (const gpuRT_Desc& d) const {
        return d.hash();
    }
};

struct gpuRT_Entry {
    std::unique_ptr<gpuTexture> tex;
    uint64_t    uid = 0;
    gpuRT_Desc   desc;
    uint64_t    last_used_frame = 0;
    bool        in_use = false;
};

class gpuRT_Handle {
    friend class gpuRT_Pool;
    gpuRT_Pool* m_pool = nullptr;
    gpuRT_Entry* m_tex = nullptr;

    gpuRT_Handle(gpuRT_Pool* pool, gpuRT_Entry* tex) : m_pool(pool), m_tex(tex)
    {}
public:
    gpuRT_Handle() = default;
    gpuRT_Handle(const gpuRT_Handle&) = delete;
    gpuRT_Handle(gpuRT_Handle&& other) noexcept
    : m_pool(other.m_pool), m_tex(other.m_tex) {
        other.m_pool = nullptr;
        other.m_tex = nullptr;
    }
    ~gpuRT_Handle() {
        reset();
    }

    gpuRT_Handle& operator=(const gpuRT_Handle&) = delete;
    gpuRT_Handle& operator=(gpuRT_Handle&& other) noexcept {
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

    gpuRT_Entry* get() const { return m_tex; }
    gpuRT_Entry* operator->() const { return m_tex; }
    uint64_t uid() const { return m_tex ? m_tex->uid : 0; }
    const gpuRT_Desc& desc() const { return m_tex->desc; }

    void reset();
};

class gpuRT_Pool {
    friend gpuRT_Handle;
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

    std::unordered_map<uint64_t, std::unique_ptr<gpuRT_Entry>> storage;
    std::unordered_map<gpuRT_Desc, std::vector<gpuRT_Entry*>, gpuRTDescHash> free_list;

    Stats stats;

    void release(gpuRT_Entry*);
    void destroy(gpuRT_Entry*);
public:
    gpuRT_Pool() = default;
    gpuRT_Pool(const gpuRT_Pool&) = delete;
    gpuRT_Pool& operator=(const gpuRT_Pool&) = delete;
    ~gpuRT_Pool();

    gpuRT_Handle acquire(const char* dbg_name, gpuTextureType type, int w, int h, GLenum fmt, int layers = 1, uint8_t mips = 1, uint8_t samples = 1);
    gpuRT_Handle acquire(const gpuRT_Desc& desc);

    Stats getStats() const { return stats; }
    void logStats() const;

    void beginFrame() { ++frame; }
    void trim(uint32_t max_idle_frames = 8);
    void releaseAllUnused();
};

