#pragma once

#include "mesh_vtx_desc.hpp"
#include "gpu/types.hpp"


enum class GPU_IndexType {
    u8, u16, u32
};
inline int GPU_IndexTypeSize(GPU_IndexType t) {
    switch (t) {
    case GPU_IndexType::u8: return 1;
    case GPU_IndexType::u16: return 2;
    case GPU_IndexType::u32: return 4;
    }
    return 0;
}
inline GLenum GPU_IndexTypeToGL(GPU_IndexType t) {
    switch (t) {
    case GPU_IndexType::u8: return GL_UNSIGNED_BYTE;
    case GPU_IndexType::u16: return GL_UNSIGNED_SHORT;
    case GPU_IndexType::u32: return GL_UNSIGNED_INT;
    }
    return 0;
}

struct gpuAttribStreamRef {
    GLuint buf = 0;
    uint32_t offset = 0;
};
struct gpuMeshView {
    const gpuMeshVtxDesc* format = nullptr;
    gpuAttribStreamRef streams[GPU_MAX_VERTEX_ATTRIBS];
    gpuAttribStreamRef index_stream;
    GPU_IndexType index_type = GPU_IndexType::u32;
    uint32_t first = 0;
    uint32_t count = 0;
    int32_t base_vertex = 0;
};

