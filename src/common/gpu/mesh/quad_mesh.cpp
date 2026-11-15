#include "quad_mesh.hpp"

#include "gpu/gpu.hpp"


const gpuMeshInterface* QuadMesh::getMesh() const {
    return gpuGetDevice()->getSharedResources()->getQuad();
}
