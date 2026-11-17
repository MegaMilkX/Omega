#include "surface_mesh.hpp"


void gpuSurfaceMesh::setVertices(const gpuSurfaceVtx* verts, int count) {
    vertex_count = count;

    std::vector<VGeom> geom;
    std::vector<VSurf> surf;
    geom.resize(count);
    surf.resize(count);

    for (int i = 0; i < count; ++i) {
        auto& v = verts[i];
        geom[i].pos = v.pos;
        geom[i].norm = v.norm;
        geom[i].tan = v.tan;
        geom[i].bitan = v.bitan;
        surf[i].rgb = v.rgb;
        surf[i].uv = v.uv;
        surf[i].uv2 = v.uv2;
    }

    geom_buffer.setArrayData(geom.data(), count * sizeof(geom[0]));
    surf_buffer.setArrayData(surf.data(), count * sizeof(surf[0]));

    updateView();
}
void gpuSurfaceMesh::setData(const gpuSurfaceMeshInit& data) {
    vertex_count = data.vertex_count;
    index_count = data.index_count;

    std::vector<VGeom> geom(vertex_count);
    std::vector<VSurf> surf(vertex_count);
    for (int i = 0; i < vertex_count; ++i) {
        geom[i].pos = data.pos[i];
        geom[i].norm = data.norm[i];
        geom[i].tan = data.tan[i];
        geom[i].bitan = data.bitan[i];
        surf[i].rgb = data.rgb[i];
        surf[i].uv = data.uv[i];
        surf[i].uv2 = data.uv2 ? data.uv2[i] : data.uv[i];
    }

    std::vector<uint32_t> inds(index_count);
    for (int i = 0; i < index_count; ++i) {
        inds[i] = data.indices[i];
    }

    geom_buffer.setArrayData(geom.data(), vertex_count * sizeof(geom[0]));
    surf_buffer.setArrayData(surf.data(), vertex_count * sizeof(surf[0]));

    if (index_count) {
        index_buffer.setArrayData(inds.data(), index_count * sizeof(inds[0]));
    } else {
        index_buffer.setArrayData(nullptr, 0);
    }

    updateView();
}
void gpuSurfaceMesh::setData(const Mesh3d* m) {
    int vcount = m->getVertexCount();
    int icount = m->getIndexCount();

    if(icount) {
        // Assumed 32bits
        assert(icount * sizeof(uint32_t) == m->getIndexArraySize());
        uint32_t* indices = (uint32_t*)m->getIndexArrayData();
        setIndices(indices, icount);
    }

    std::vector<VGeom> geom;
    std::vector<VSurf> surf;
    geom.resize(vcount);
    surf.resize(vcount);

    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Position_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            geom[i].pos = a[i];
        }
    }
    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Normal_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            geom[i].norm = a[i];
        }
    }
    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Tangent_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            geom[i].tan = a[i];
        }
    }
    if(gfxm::vec3* a = (gfxm::vec3*)m->getAttribArrayData(VFMT::Bitangent_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            geom[i].bitan = a[i];
        }
    }

    if(uint8_t* a = (uint8_t*)m->getAttribArrayData(VFMT::ColorRGB_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            surf[i].rgb
                = a[i * 3]
                + (uint32_t(a[i * 3 + 1]) << 8)
                + (uint32_t(a[i * 3 + 2]) << 16);
        }
    }

    if(gfxm::vec2* a = (gfxm::vec2*)m->getAttribArrayData(VFMT::UV_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            surf[i].uv = a[i];
            surf[i].uv2 = a[i]; // In case there's no uv2
        }
    }
    if(gfxm::vec2* a = (gfxm::vec2*)m->getAttribArrayData(VFMT::UVLightmap_GUID)) {
        for (int i = 0; i < vcount; ++i) {
            surf[i].uv2 = a[i];
        }
    }


    setVertices(geom.data(), surf.data(), vcount);
}

