#include "surface_mesh.hpp"


void gpuSurfaceMesh::setData(const Mesh3d* m) {
    int vcount = m->getVertexCount();
    int icount = m->getIndexCount();

    if(icount) {
        // Assumed 32bits
        assert(icount * sizeof(uint32_t) == m->getIndexArraySize());
        uint32_t* indices = (uint32_t*)m->getIndexArrayData();
        setIndices(indices, icount);
    }

    std::vector<Vertex> vertices;
    vertices.resize(vcount);

    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Position_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].pos = a[i];
        }
    }

    if(uint8_t* a = (uint8_t*)m->getAttribArrayData(VFMT::ColorRGB_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].rgb
                = a[i * 3]
                + (uint32_t(a[i * 3 + 1]) << 8)
                + (uint32_t(a[i * 3 + 2]) << 16);
        }
    }

    if(gfxm::vec2* a = (gfxm::vec2*)m->getAttribArrayData(VFMT::UV_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].uv = a[i];
            vertices[i].uv2 = a[i]; // In case there's no uv2
        }
    }
    if(gfxm::vec2* a = (gfxm::vec2*)m->getAttribArrayData(VFMT::UVLightmap_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].uv2 = a[i];
        }
    }

    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Normal_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].normal = a[i];
        }
    }
    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Tangent_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].tangent = a[i];
        }
    }
    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Bitangent_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            vertices[i].bitangent = a[i];
        }
    }

    setVertices(vertices.data(), vertices.size());
}

