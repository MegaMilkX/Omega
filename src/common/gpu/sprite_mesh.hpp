#pragma once

#include "gpu/mesh_base.hpp"
#include "gpu/gpu_buffer.hpp"


class gpuSpriteMesh : public gpuMeshBase {
    mutable gpuMeshView view;
    GPU_Topology topology = GPU_Topology::Triangles;
    gpuBuffer vbuffer;
    std::unique_ptr<gpuBuffer> ibuffer;
    unsigned int vertex_count = 0;
    unsigned int index_count = 0;

    void updateView() {
        static gpuMeshVtxDesc vtx({
            { 0, VFMT::Position_GUID,   sizeof(Vertex), offsetof(Vertex, pos) },
            { 0, VFMT::UV_GUID,         sizeof(Vertex), offsetof(Vertex, uv) }
        });
        view = {
            &vtx,
            { { vbuffer.getId(), 0 }, 0 },
            { ibuffer ? ibuffer->getId() : 0, 0},
            GL_UNSIGNED_INT, 0,
            ibuffer ? index_count : vertex_count,
            0
        };
    }
public:
    struct Vertex {
        gfxm::vec3 pos;
        gfxm::vec2 uv;
    };

    virtual const gpuMeshView*  getView() const override { return &view; }
    virtual GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::SPRITE; }
    virtual GPU_Topology        getTopology() const override { return topology; }

    void setTopology(GPU_Topology t) { topology = t; }

    void setVertices(const Vertex* verts, int count) {
        vbuffer.setArrayData(verts, count * sizeof(verts[0]));
        vertex_count = count;
        updateView();
    }
    void setIndices(const uint32_t* inds, int count) {
        if(!ibuffer) {
            ibuffer.reset(new gpuBuffer);
        }
        ibuffer->setArrayData(inds, count * sizeof(inds[0]));
        index_count = count;
        updateView();
    }
};

