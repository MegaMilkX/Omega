#pragma once

#include "mesh_vtx_desc.hpp"
#include "gpu/types.hpp"


struct gpuAttribStreamRef {
    GLuint buf = 0;
    uint32_t offset = 0;
};
struct gpuMeshView {
    const gpuMeshVtxDesc* format = nullptr;
    gpuAttribStreamRef streams[GPU_MAX_VERTEX_ATTRIBS];
    gpuAttribStreamRef index_stream;
    GLenum index_type = GL_UNSIGNED_INT;
    uint32_t first = 0;
    uint32_t count = 0;
    int32_t base_vertex = 0;
};

