#pragma once

#include "mesh_interface.auto.hpp"
#include <string>
#include <unordered_map>
#include "gpu/types.hpp"
#include "gpu/draw_state_types.hpp"
#include "gpu/mesh/mesh_view.hpp"
#include "gpu/gpu_shader_program.hpp"
#include "gpu/common/shader_sampler_set.hpp"


[[cppi_class]];
class gpuMeshInterface {
protected:
    uint32_t vertex_count = 0;
    uint32_t index_count  = 0;
public:
    virtual ~gpuMeshInterface() {}

    virtual const gpuMeshView*  getView() const = 0;
    virtual GPU_MESH_DESC_TYPE  getType() const = 0;
    virtual GPU_Topology        getTopology() const = 0;
    virtual void                collectPermutations(gpuPermutations& p) const {}
    virtual void                applySamplers(gpuShaderProgram* prog, ShaderSamplerSet& out) const {}
    virtual PassResolution      resolvePass() const {
        return { "Default", GPU_BLEND_MODE::OVERWRITE, GPU_DEPTH_WRITE | GPU_DEPTH_TEST | GPU_BACKFACE_CULLING, true };
    }
};

