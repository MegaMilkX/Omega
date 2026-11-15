#pragma once

#include "quad_mesh.auto.hpp"
#include "mesh_base.hpp"
#include "gpu/sprite_mesh.hpp"
#include "mesh3d/generate_primitive.hpp"


[[cppi_class]];
class QuadMesh : public Mesh {
public:
    TYPE_ENABLE();

    const gpuMeshInterface* getMesh() const override;
};

