#pragma once

#include "platform/gl/glextutil.h"

#include "resource_manager/resource.hpp"
#include "resource_manager/resource_ref.hpp"
#include "resource_manager/resource_root.hpp"
#include "gpu/texture/texture_resource_backend.hpp"


enum GPU_TEXTURE_FILTER {
    GPU_TEXTURE_FILTER_NEAREST,
    GPU_TEXTURE_FILTER_LINEAR,
    GPU_TEXTURE_FILTER_MIPMAP_LINEAR
};
enum GPU_TEXTURE_WRAP {
    GPU_TEXTURE_WRAP_CLAMP,
    GPU_TEXTURE_WRAP_REPEAT,
    GPU_TEXTURE_WRAP_CLAMP_BORDER
};

enum class gpuTextureType {
    Tex1d,
    Tex2d,
    Tex3d,
    Array1d,
    Array2d,
    Cube,
    Buffer
};
inline const char* gpuTextureTypeToString(gpuTextureType t) {
    switch (t) {
    case gpuTextureType::Tex1d: return "Tex1d";
    case gpuTextureType::Tex2d: return "Tex2d";
    case gpuTextureType::Tex3d: return "Tex3d";
    case gpuTextureType::Array1d: return "Array1d";
    case gpuTextureType::Array2d: return "Array2d";
    case gpuTextureType::Cube: return "Cube";
    case gpuTextureType::Buffer: return "Buffer";
    default:
        return "<unknown>";
    }
}

class gpuTexture;
RESOURCE_BACKEND(gpuTexture, Texture2dResourceBackend);


class gpuTexture : public Resource, public PolymorphicResourceRoot<gpuTexture> {
protected:
    GLuint id;
    GLint internalFormat;
    int width = 0;
    int height = 0;
    int depth = 1;
public:
    virtual ~gpuTexture() {}
    GLuint getId() const { return id; }

    virtual gpuTextureType getType() const = 0;

    GLint getInternalFormat() const { return internalFormat; }

    int getWidth() const { return width; }
    int getHeight() const { return height; }
    int getDepth() const { return depth; }
    int layerCount() const { return depth; }

    void _setDbgName(const std::string& name);
};

