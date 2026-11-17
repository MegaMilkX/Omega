#pragma once

#include "gpu/mesh/mesh_interface.hpp"
#include "gpu/gpu_buffer.hpp"


class gpuDecalMesh : public gpuMeshInterface {
    mutable gpuMeshView view;
    gpuBuffer vbuffer;
    
    void updateView() {
        static gpuMeshVtxDesc vtx({
            { 0, VFMT::Position_GUID,   sizeof(gfxm::vec3), 0 }
        });
        view = {
            &vtx,
            { { vbuffer.getId(), 0 }, 0 },
            { 0, 0 },
            GPU_IndexType::u32, 0,
            36,
            0
        };
    }
public:
    gpuDecalMesh() {
        vertex_count = 36;
        index_count = 0;

        const gfxm::vec3 boxSize = gfxm::vec3(1.0f, 1.0f, 1.0f);
        const float width = boxSize.x;
        const float height = boxSize.y;
        const float depth = boxSize.z;
        const float w = width * .5f;
        const float h = height * .5f;
        const float d = depth * .5f;
        float vertices[] = {
            -w, -h,  d,     w,  h,  d,      w, -h,  d,
             w,  h,  d,    -w, -h,  d,     -w,  h,  d,

             w, -h,  d,     w,  h, -d,      w, -h, -d,
             w,  h, -d,     w, -h,  d,      w,  h,  d,

             w, -h, -d,    -w,  h, -d,     -w, -h, -d,
            -w,  h, -d,     w, -h, -d,      w,  h, -d,

            -w, -h, -d,    -w,  h,  d,     -w, -h,  d,
            -w,  h,  d,    -w, -h, -d,     -w,  h, -d,

            -w,  h,  d,     w,  h, -d,      w,  h,  d,
             w,  h, -d,    -w,  h,  d,     -w,  h, -d,

            -w, -h, -d,     w, -h,  d,      w, -h, -d,
             w, -h,  d,    -w, -h, -d,     -w, -h,  d
        };
        vbuffer.setArrayData(vertices, sizeof(vertices));
        updateView();
    }

    const gpuMeshView*  getView() const override { return &view; }
    virtual GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::DECAL; }
    virtual GPU_Topology        getTopology() const override { return GPU_Topology::Triangles; }
    PassResolution      resolvePass() const override {
        return { "Decals_GBuffer", GPU_BLEND_MODE::OVERWRITE, GPU_BACKFACE_CULLING, false };
    }
};