#pragma once

#include <stdint.h>
#include <string>
#include "platform/gl/glextutil.h"
#include "gpu/texture/texture.hpp"


inline size_t gpu_rt_hashCombine(size_t seed, size_t v) {
    return seed ^ (v + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2));
}
inline size_t gpu_rt_bytesPerPixel(GLenum f) {
    switch (f) {
    case GL_RED:
    case GL_R8:
    case GL_R8UI:
    case GL_R8I:
        return 1;
    case GL_RG:
    case GL_RG8:
    case GL_R16F:
    case GL_R16UI:
    case GL_R16I:
    case GL_DEPTH_COMPONENT16:
        return 2;
    case GL_RGB:
    case GL_RGB8:
        return 4;
    case GL_RGBA:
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
    case GL_RGB16F:
        return 6;
    case GL_RGBA16F:
    case GL_RG32F:
    case GL_RG32UI:
    case GL_RG32I:
    case GL_DEPTH32F_STENCIL8:
        return 8;
    case GL_RGB32F:
        return 12;
    case GL_RGBA32F:
    case GL_RGBA32UI:
    case GL_RGBA32I:
        return 16;
    default:
        //assert(false);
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
