#include "skin_instance.hpp"


gpuSkinInstance::~gpuSkinInstance() {
    if (skin_task) {
        gpuDestroySkinTask(skin_task);
    }
}
bool gpuSkinInstance::build(const gpuSurfaceMesh* mesh, const gpuSkinSource* source, const SkeletonInstance* skl_inst) {
    assert(source);
    if (!source) {
        return false;
    }

    int vertex_count = mesh->vertexCount();

    {
        bone_indices = std::vector<int>(source->bone_list.size(), 0);
        for (int i = 0; i < source->bone_list.size(); ++i) {
            auto& bone_name = source->bone_list[i];
            bone_indices[i] = skl_inst->findBoneIndex(bone_name.c_str());
        }
        pose_transforms.resize(bone_indices.size());
        inv_bind_transforms = source->inv_bind_transforms.data();
    }

    auto geom_buf = mesh->_getGeomBuf();
    auto surf_buf = mesh->_getSurfBuf();
    auto indx_buf = mesh->_getIndexBuf();

    // Setup buffers and final mesh desc
    geomBuffer.reserve(vertex_count * sizeof(gpuSurfaceMesh::VGeom), GL_DYNAMIC_DRAW);
    poseBuffer.reserve(pose_transforms.size() * sizeof(pose_transforms[0]), GL_DYNAMIC_DRAW);

    mesh_desc.clear();
    mesh_desc.setType(GPU_MESH_DESC_TYPE::GENERIC);
    // Generated skinned data
    mesh_desc.setAttribArray(VFMT::Position_GUID, &geomBuffer, sizeof(gpuSurfaceMesh::VGeom), offsetof(gpuSurfaceMesh::VGeom, pos));
    mesh_desc.setAttribArray(VFMT::Normal_GUID, &geomBuffer, sizeof(gpuSurfaceMesh::VGeom), offsetof(gpuSurfaceMesh::VGeom, norm));
    mesh_desc.setAttribArray(VFMT::Tangent_GUID, &geomBuffer, sizeof(gpuSurfaceMesh::VGeom), offsetof(gpuSurfaceMesh::VGeom, tan));
    mesh_desc.setAttribArray(VFMT::Bitangent_GUID, &geomBuffer, sizeof(gpuSurfaceMesh::VGeom), offsetof(gpuSurfaceMesh::VGeom, bitan));
    // Inherited static data
    mesh_desc.setAttribArray(VFMT::ColorRGB_GUID, surf_buf, sizeof(gpuSurfaceMesh::VSurf), offsetof(gpuSurfaceMesh::VSurf, rgb));
    mesh_desc.setAttribArray(VFMT::UV_GUID, surf_buf, sizeof(gpuSurfaceMesh::VSurf), offsetof(gpuSurfaceMesh::VSurf, uv));
    mesh_desc.setAttribArray(VFMT::UVLightmap_GUID, surf_buf, sizeof(gpuSurfaceMesh::VSurf), offsetof(gpuSurfaceMesh::VSurf, uv2));
    mesh_desc.setIndexArray(indx_buf);

    mesh_desc.setVertexCount(vertex_count);
    mesh_desc.setIndexCount(mesh->indexCount());

    // Setup the skinning task
    skin_task = gpuCreateSkinTask();
    gpuSkinTask* st = skin_task;

    st->vertex_count = vertex_count;

    st->pose_transforms = &pose_transforms[0];
    st->pose_count = pose_transforms.size();
    
    st->bufSrc = const_cast<gpuBuffer*>(geom_buf);
    st->bufBoneIndices = const_cast<gpuBuffer*>(&source->buf_boneIndices4);
    st->bufBoneWeights = const_cast<gpuBuffer*>(&source->buf_boneWeights4);

    st->bufPose = &poseBuffer;

    st->bufDst = &geomBuffer;

    st->is_valid = true; // TODO: remove this field, useless
    return true;
}
// Pose matrices are in WORLD space, not MODEL space
// The result of a skinning operation gives a mesh in WORLD space
// Therefore the TransformBlock used while rendering it must be IDENTITY
void gpuSkinInstance::updatePose(SkeletonInstance* skl_inst) {
    for (int i = 0; i < pose_transforms.size(); ++i) {
        int bone_idx = bone_indices[i];
        if(bone_idx < 0) continue;
        auto& inverse_bind = inv_bind_transforms[i];
        auto& world = skl_inst->getBoneNode(bone_idx)->getWorldTransform();
        pose_transforms[i] = world * inverse_bind;
    }
}

