#pragma once

#include "node_text_billboard.auto.hpp"

#include "world/world.hpp"
#include "world/common_systems/scene_system.hpp"

#include "gpu/mesh/text_mesh.hpp"

#include "resource/resource.hpp"


[[cppi_class]];
class TextBillboardNode : public TActorNode<SceneSystem>, public SceneProxy {
    std::unique_ptr<gpuRenderable> renderable;
    gpuTransformBlock* transform_block = nullptr;
    ResourceRef<gpuMaterial> material;
    gpuTextMesh mesh;

    const float scale = .005f;
    std::shared_ptr<Font> font;
public:
    TYPE_ENABLE();
    TextBillboardNode() {
        transform_block = gpuGetDevice()->createParamBlock<gpuTransformBlock>();

        auto font = gpuGetAssetCache()->getDefaultFont();
        mesh.setString("TextBillboard");
        mesh.setFont(font);
        mesh.commit(.0f, scale);

        //material = loadResource<gpuMaterial>("materials/text");

        renderable.reset(new gpuRenderable);
        renderable->setMaterial(material.get());
        renderable->setMeshDesc(&mesh);
        renderable->attachParamBlock(transform_block);
        //renderable->dbg_billboard = true;
        renderable->compile();

        gpuAddTransformSync(transform_block, getTransformHandle());
        setTransformNode(getTransformHandle());
        getTransformHandle()->setInheritFlags(FTransformInherit::Position | FTransformInherit::Scale);
    }

    void setFont(const std::shared_ptr<Font>& fnt) {
        font = fnt;
        mesh.setFont(fnt);
        mesh.commit(.0f, scale);

        renderable->setMeshDesc(&mesh);
        renderable->compile();
    }
    [[cppi_decl, set("text")]]
    void setText(const std::string& text) {
        mesh.setString(text);
        mesh.commit(.0f, scale);
        renderable->setMeshDesc(&mesh);
        renderable->compile();
    }
    [[cppi_decl, get("text")]]
    std::string getText() const {
        return mesh.getString();
    }

    [[cppi_decl, set("material")]]
    void setMaterial(const ResourceRef<gpuMaterial>& mat) {
        material = mat;
        renderable->setMaterial(material.get());
        renderable->compile();
    }
    [[cppi_decl, get("material")]]
    ResourceRef<gpuMaterial> getMaterial() const { return material; }

    void onDefault() override {
        setText("TextNode");
    }
    void onSpawnActorNode(SceneSystem* scn) override {
        scn->addProxy(this);
    }
    void onDespawnActorNode(SceneSystem* scn) override {
        scn->removeProxy(this);
    }

    void updateBounds() override {
        gfxm::vec3 pos = getWorldTranslation();
        setBoundingBox(
            gfxm::aabb(pos + gfxm::vec3(-1, -1, -1), pos + gfxm::vec3(1, 1, 1))
        );
        setBoundingSphere(2.f, pos);
    }
    void submit(gpuRenderBucket* bucket) override {
        bucket->add(renderable.get());
    }
};