#include "skin_source.hpp"



void gpuSkinSource::setData(
    const std::vector<std::string>& bone_list,
    const std::vector<gfxm::mat4>& inv_bind_transforms,
    const std::span<const gfxm::ivec4>& indices,
    const std::span<const gfxm::vec4>& weights
) {
    this->bone_list = bone_list;
    this->inv_bind_transforms = inv_bind_transforms;
    buf_boneIndices4.setArrayData(indices.data(), indices.size() * sizeof(indices[0]));
    buf_boneWeights4.setArrayData(weights.data(), weights.size() * sizeof(weights[0]));
}