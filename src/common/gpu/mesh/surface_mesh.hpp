#pragma once

#include "surface_mesh.auto.hpp"
#include "gpu/mesh/mesh_interface.hpp"
#include "gpu/mesh/mesh_base.hpp"
#include "gpu/gpu_buffer.hpp"
#include "mesh3d/mesh3d.hpp"

// Used to initialize gpuSurfaceMesh,
// does not represent it's buffer layout
struct gpuSurfaceVtx {
    gfxm::vec3 pos;
    gfxm::vec3 norm;
    gfxm::vec3 tan;
    gfxm::vec3 bitan;
    uint32_t rgb; // ColorRGB, alpha gets ignored
    gfxm::vec2 uv;
    gfxm::vec2 uv2;
};

struct gpuSurfaceMeshInit {
    const gfxm::vec3*   pos     = nullptr;
    const gfxm::vec3*   norm    = nullptr;
    const gfxm::vec3*   tan     = nullptr;
    const gfxm::vec3*   bitan   = nullptr;
    const uint32_t*     rgb     = nullptr; // ColorRGB, alpha gets ignored
    const gfxm::vec2*   uv      = nullptr;
    const gfxm::vec2*   uv2     = nullptr;

    const uint32_t*     indices = nullptr;

    uint32_t vertex_count = 0;
    uint32_t index_count = 0;
};

[[cppi_class]];
class gpuSurfaceMesh : public Mesh {
    mutable gpuMeshView view;
    GPU_Topology topology = GPU_Topology::Triangles;
    gpuBuffer geom_buffer;
    gpuBuffer surf_buffer;
    gpuBuffer index_buffer;

    void updateView() {
        static gpuMeshVtxDesc vtx({
            { 0, VFMT::Position_GUID,   sizeof(VGeom), offsetof(VGeom, pos) },
            { 0, VFMT::Normal_GUID,     sizeof(VGeom), offsetof(VGeom, norm) },
            { 0, VFMT::Tangent_GUID,    sizeof(VGeom), offsetof(VGeom, tan) },
            { 0, VFMT::Bitangent_GUID,  sizeof(VGeom), offsetof(VGeom, bitan) },
            { 1, VFMT::ColorRGB_GUID,   sizeof(VSurf), offsetof(VSurf, rgb) },
            { 1, VFMT::UV_GUID,         sizeof(VSurf), offsetof(VSurf, uv) },
            { 1, VFMT::UVLightmap_GUID, sizeof(VSurf), offsetof(VSurf, uv2) },
        });
        view = {
            &vtx,
            { 0 },
            { index_count > 0 ? index_buffer.getId() : 0, 0 },
            GPU_IndexType::u32, 0,
            index_count > 0 ? index_count : vertex_count,
            0
        };
        view.streams[STRM_GEOM] = { geom_buffer.getId(), 0 };
        view.streams[STRM_SURF] = { surf_buffer.getId(), 0 };
    }
public:
    TYPE_ENABLE();

    constexpr static int STRM_GEOM = 0;
    constexpr static int STRM_SURF = 1;

    struct VGeom {
        gfxm::vec3 pos;
        gfxm::vec3 norm;
        gfxm::vec3 tan;
        gfxm::vec3 bitan;
    };
    struct VSurf {
        uint32_t rgb; // ColorRGB, alpha gets ignored
        gfxm::vec2 uv;
        gfxm::vec2 uv2;
    };

    const gpuMeshView*  getView() const override {
        return &view;
    }
    virtual GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::GENERIC; }
    virtual GPU_Topology        getTopology() const override { return topology; }

    int vertexCount() const { return vertex_count; }
    int indexCount() const { return index_count; }

    void setTopology(GPU_Topology t) { topology = t; }

    void setVertices(const gpuSurfaceVtx* verts, int count);
    void setVertices(VGeom* geom, VSurf* surf, int count) {
        geom_buffer.setArrayData(geom, count * sizeof(geom[0]));
        surf_buffer.setArrayData(surf, count * sizeof(surf[0]));
        vertex_count = count;
        updateView();
    }
    void setIndices(uint32_t* indices, int count) {
        index_buffer.setArrayData(indices, count * sizeof(indices[0]));
        index_count = count;
        updateView();
    }
    void setData(const gpuSurfaceMeshInit& data);
    void setData(const Mesh3d* m);

    // TODO: remove these
    gpuBuffer* _getGeomBuf() const { return const_cast<gpuBuffer*>(&geom_buffer); }
    gpuBuffer* _getSurfBuf() const { return const_cast<gpuBuffer*>(&surf_buffer); }
    gpuBuffer* _getIndexBuf() const { return const_cast<gpuBuffer*>(&index_buffer); }
};

