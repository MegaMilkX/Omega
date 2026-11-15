#pragma once

#include <string>
#include <unordered_map>
#include "gpu/types.hpp"
#include "gpu/draw_state_types.hpp"
#include "gpu/mesh_view.hpp"
#include "gpu/gpu_shader_program.hpp"
#include "gpu/common/shader_sampler_set.hpp"

struct gpuMeshSlice {
    uint32_t offset = 0;
    uint32_t count = 0;
    uint32_t base_vertex = 0; // only for indexed meshes
};

class gpuMeshInterface {
    std::unordered_map<std::string, gpuMeshSlice> slices;
protected:
    uint32_t vertex_count = 0;
    uint32_t index_count  = 0;
public:
    virtual ~gpuMeshInterface() {}

    virtual const gpuMeshView*  getView() const = 0;
    virtual GPU_MESH_DESC_TYPE  getType() const = 0;
    virtual GPU_Topology        getTopology() const = 0;
    virtual void                applySamplers(gpuShaderProgram* prog, ShaderSamplerSet& out) const {}
    virtual PassResolution      resolvePass() const {
        return { "Default", GPU_BLEND_MODE::OVERWRITE, GPU_DEPTH_WRITE | GPU_DEPTH_TEST | GPU_BACKFACE_CULLING, true };
    }

    void addSlice(const std::string& name, uint32_t offset, uint32_t count, uint32_t base_vertex) {
        slices[name] = gpuMeshSlice{ .offset = offset, .count = count, .base_vertex = base_vertex };
    }
    gpuMeshSlice getSlice(const std::string& name) const {
        auto it = slices.find(name);
        if (it == slices.end()) {
            return gpuMeshSlice{ .offset = 0, .count = uint32_t(-1), .base_vertex = 0 };
        }
        return it->second;
    }
};

