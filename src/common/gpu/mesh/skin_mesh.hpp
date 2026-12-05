#pragma once

#include "gpu/mesh/mesh_interface.hpp"
#include "gpu/mesh/surface_mesh.hpp"
#include "gpu/mesh/skin_source.hpp"
#include "gpu/skinning/skinning_compute.hpp"
#include "skeleton/skeleton_instance.hpp"


class gpuSkinMesh : public gpuMeshInterface {
    gpuMeshView view;
    const gpuSurfaceMesh* mesh = nullptr;
    const gpuSkinSource* source = nullptr;
    const SkeletonInstance* skl_inst = nullptr;
    gpuSkinTask* skin_task = nullptr;
    gpuBuffer   geomBuffer;
    gpuBuffer   poseBuffer;
    std::vector<int> bone_indices;
    std::vector<gfxm::mat4> pose_transforms;

    void updateView() {
        if (!mesh || !source) {
            return;
        }
        view = *mesh->getView();
        view.streams[gpuSurfaceMesh::STRM_GEOM].buf = geomBuffer.getId();
    }
public:
    ~gpuSkinMesh();

    const gpuMeshView*          getView() const override { return &view; }
    virtual GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::GENERIC; }
    virtual GPU_Topology        getTopology() const override { return mesh->getTopology(); }

    bool build(
        const gpuSurfaceMesh* msh, int vertex_first, int vertex_count,
        const gpuSkinSource* src, const SkeletonInstance* skl_inst
    );
    void updatePose();

    // TODO: should be removed?
    gpuSkinTask* _getSkinTask() { return skin_task; }
};

