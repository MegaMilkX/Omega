#pragma once

#include "quad_mesh.auto.hpp"
#include "mesh_base.hpp"
#include "gpu/mesh/sprite_mesh.hpp"
#include "mesh3d/generate_primitive.hpp"


[[cppi_class]];
class QuadMesh : public gpuSpriteMesh {
public:
    TYPE_ENABLE();

    QuadMesh() {
        const float w = 1.f;
        const float h = 1.f;
        const float hw = w * .5f;
        const float hh = h * .5f;
        gpuSpriteMesh::Vertex vertices[] = {
            { { -hw, -hh, 0 }, { .0f, .0f } },
            { { hw, -hh, 0 }, { 1.f, .0f } },
            { { -hw, hh, 0 }, { .0f, 1.f } },
            { { hw, hh, 0 }, { 1.f, 1.f } }
        };

        gpuSpriteMesh::setVertices(vertices, sizeof(vertices) / sizeof(vertices[0]));
        gpuSpriteMesh::setTopology(GPU_Topology::TriangleStrip);
    }
};

