#pragma once

#include <span>
#include "gpu/mesh/mesh_interface.hpp"
#include "gpu/gpu_buffer.hpp"
#include "mesh3d/mesh3d.hpp"


struct gpuSkinSource {
    std::vector<std::string> bone_list;
    std::vector<gfxm::mat4> inv_bind_transforms;
    
    gpuBuffer buf_boneIndices4;
    gpuBuffer buf_boneWeights4;

    void setData(
        const std::vector<std::string>& bone_list,
        const std::vector<gfxm::mat4>& inv_bind_transforms,
        const std::span<const gfxm::ivec4>& indices,
        const std::span<const gfxm::vec4>& weights
    );
};