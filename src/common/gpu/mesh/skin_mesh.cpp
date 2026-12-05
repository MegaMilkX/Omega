#include "skin_mesh.hpp"


gpuSkinMesh::~gpuSkinMesh() {
    if (skin_task) {
        gpuDestroySkinTask(skin_task);
    }
}

bool gpuSkinMesh::build(
    const gpuSurfaceMesh* msh, int vertex_first, int vertex_count,
    const gpuSkinSource* src, const SkeletonInstance* skl
) {
    mesh = msh;
    source = src;
    skl_inst = skl;
    
    {
        bone_indices = std::vector<int>(source->bone_list.size(), 0);
        for (int i = 0; i < source->bone_list.size(); ++i) {
            auto& bone_name = source->bone_list[i];
            bone_indices[i] = skl_inst->findBoneIndex(bone_name.c_str());
        }
        pose_transforms.resize(bone_indices.size());
    }

    geomBuffer.reserve(msh->vertexCount() * sizeof(gpuSurfaceMesh::VGeom), GL_DYNAMIC_DRAW);
    poseBuffer.reserve(pose_transforms.size() * sizeof(pose_transforms[0]), GL_DYNAMIC_DRAW);

    // Setup the skinning task
    skin_task = gpuCreateSkinTask();
    gpuSkinTask* st = skin_task;

    st->vertex_count = mesh->vertexCount();
    st->vertex_first = 0;
    st->bone_data_first = 0;

    st->pose_transforms = &pose_transforms[0];
    st->pose_count = pose_transforms.size();

    st->bufSrc = const_cast<gpuBuffer*>(mesh->_getGeomBuf());
    st->bufBoneIndices = const_cast<gpuBuffer*>(&source->buf_boneIndices4);
    st->bufBoneWeights = const_cast<gpuBuffer*>(&source->buf_boneWeights4);

    st->bufPose = &poseBuffer;

    st->bufDst = &geomBuffer;

    st->is_valid = true; // TODO: remove this field, useless

    updateView();
    return true;
}

void gpuSkinMesh::updatePose() {
    auto root = skl_inst->getBoneNode(0); // 0 is always root
    auto inv_root = gfxm::inverse(root->getWorldTransform());
    for (int i = 0; i < pose_transforms.size(); ++i) {
        int bone_idx = bone_indices[i];
        if(bone_idx < 0) continue;
        auto& inverse_bind = source->inv_bind_transforms[i];
        auto& world = skl_inst->getBoneNode(bone_idx)->getWorldTransform();
        pose_transforms[i] = inv_root * world * inverse_bind;
    }
}