#pragma once

#include "gpu/mesh_base.hpp"
#include "gpu/gpu_buffer.hpp"
#include "mesh3d/mesh3d.hpp"


class gpuSurfaceMesh : public gpuMeshBase {
    mutable gpuMeshView view;
    gpuBuffer vertex_buffer;
    gpuBuffer index_buffer;
    unsigned int vertex_count = 0;
    unsigned int index_count = 0;
    GPU_Topology topology = GPU_Topology::Triangles;

    void updateView() {
        static gpuMeshVtxDesc vtx({
            { 0, VFMT::Position_GUID,   sizeof(Vertex), offsetof(Vertex, pos) },
            { 0, VFMT::ColorRGB_GUID,   sizeof(Vertex), offsetof(Vertex, rgb) },
            { 0, VFMT::UV_GUID,         sizeof(Vertex), offsetof(Vertex, uv) },
            { 0, VFMT::UVLightmap_GUID, sizeof(Vertex), offsetof(Vertex, uv2) },
            { 0, VFMT::Normal_GUID,     sizeof(Vertex), offsetof(Vertex, normal) },
            { 0, VFMT::Tangent_GUID,    sizeof(Vertex), offsetof(Vertex, tangent) },
            { 0, VFMT::Bitangent_GUID,  sizeof(Vertex), offsetof(Vertex, bitangent) },
        });
        view = {
            &vtx,
            { { vertex_buffer.getId(), 0 }, 0 },
            { index_count > 0 ? index_buffer.getId() : 0, 0 },
            GL_UNSIGNED_INT, 0,
            index_count > 0 ? index_count : vertex_count,
            0
        };
    }
public:
    struct Vertex {
        gfxm::vec3 pos;
        uint32_t rgb; // ColorRGB, alpha gets ignored
        gfxm::vec2 uv;
        gfxm::vec2 uv2;
        gfxm::vec3 normal;
        gfxm::vec3 tangent;
        gfxm::vec3 bitangent;
    };

    const gpuMeshView*  getView() const override {
        return &view;
    }
    virtual GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::GENERIC; }
    virtual GPU_Topology        getTopology() const override { return topology; }

    void setTopology(GPU_Topology t) { topology = t; }

    void setVertices(Vertex* vertices, int count) {
        vertex_buffer.setArrayData(vertices, count * sizeof(vertices[0]));
        vertex_count = count;
        updateView();
    }
    void setIndices(uint32_t* indices, int count) {
        index_buffer.setArrayData(indices, count * sizeof(indices[0]));
        index_count = count;
        updateView();
    }
    void setData(const Mesh3d* m);
};

