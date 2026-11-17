#pragma once

#include "mesh_base.auto.hpp"
#include "reflection/reflection.hpp"
#include "resource_manager/resource.hpp"
#include "resource_manager/resource_root.hpp"
#include "resource_manager/loadable.hpp"
#include "gpu/mesh/mesh_interface.hpp"


[[cppi_class]];
class Mesh
: public gpuMeshInterface
, public Resource
, public rtti::MetaObject
, public ILoadable
, public PolymorphicResourceRoot<Mesh> {
public:
    TYPE_ENABLE();

    // TODO: Have to implement these so basic resource backend doesn't complain,
    // have to do something about it
    const gpuMeshView*  getView() const override { return nullptr; }
    GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::GENERIC; }
    GPU_Topology        getTopology() const override { return GPU_Topology::Triangles; };

    bool load(byte_reader&) override {
        return true;
    }
};

