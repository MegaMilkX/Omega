#pragma once

#include "gpu/types.hpp"
#include "gpu/draw_state_types.hpp"
#include "gpu/mesh_view.hpp"


class gpuMeshBase {
public:
    virtual ~gpuMeshBase() {}

    virtual const gpuMeshView*  getView() const = 0;
    virtual GPU_MESH_DESC_TYPE  getType() const = 0;
    virtual GPU_Topology        getTopology() const = 0;
};

