#pragma once

#include "cube_mesh.auto.hpp"
#include "mesh_base.hpp"
#include "gpu/mesh/surface_mesh.hpp"
#include "mesh3d/generate_primitive.hpp"


[[cppi_class]];
class CubeMesh : public gpuSurfaceMesh {
public:
    TYPE_ENABLE();

    CubeMesh() {
        Mesh3d mesh3d;
        meshGenerateCube(&mesh3d, 1, 1, 1);
        gpuSurfaceMesh::setData(&mesh3d);
    }
};

