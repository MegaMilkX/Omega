#include "quad_mesh.hpp"

#include "gpu/gpu.hpp"


const gpuMeshBase* QuadMesh::getMesh() const {
    return gpuGetDevice()->getSharedResources()->getQuad();
}
