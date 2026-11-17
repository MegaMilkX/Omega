#pragma once

#include "gpu/mesh/mesh_interface.hpp"


class gpuMeshSlice : public gpuMeshInterface {
    mutable gpuMeshView view;
    const gpuMeshInterface* source = nullptr;
    uint32_t offset = 0;
    uint32_t count = 0;
    uint32_t base_vertex = 0;
    
    void updateView() {
        if(!source) return;
        view = *source->getView();
        view.base_vertex = base_vertex;
        view.count = count;
        view.first = offset;
    }
public:

    const gpuMeshView*  getView() const override { return &view; }
    GPU_MESH_DESC_TYPE  getType() const override { return source->getType(); }
    GPU_Topology        getTopology() const override { return source->getTopology(); }

    void init(const gpuMeshInterface* src, uint32_t offset, uint32_t count, uint32_t base_vertex) {
        this->source = src;
        this->offset = offset;
        this->count = count;
        this->base_vertex = base_vertex;
        updateView();
    }
};

