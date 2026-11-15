#pragma once

#include "scn_render_object.hpp"

class scnMeshObject : public scnRenderObject {

    void onAdded() override {
        for (int i = 0; i < renderableCount(); ++i) {
            if (renderables[i]->getMaterial() && renderables[i]->getMeshDesc()) {
                renderables[i]->compile();
            }
        }
    }
    void onRemoved() override {

    }
public:
    TYPE_ENABLE();
    scnMeshObject() {
        addRenderable(new gpuRenderable);
        //getRenderable(0)->setRole(GPU_Role_Geometry);
        getRenderable(0)->attachParamBlock(transform_block);
    }
    void setMesh(const gpuMeshInterface* msh, const std::string& slice = "") {
        getRenderable(0)->setMeshDesc(msh);
        getRenderable(0)->setSlice(slice);
    }
    void setMaterial(gpuMaterial* mat) {
        getRenderable(0)->setMaterial(mat);
    }

    static void reflect() {
        rtti::type_register<scnMeshObject>("scnMeshObject")
            .parent<scnRenderObject>();
    }
};