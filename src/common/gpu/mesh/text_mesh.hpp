#pragma once


#include "gpu/mesh/mesh_interface.hpp"
#include "gpu/gpu_buffer.hpp"
#include "text_layout/text_layout.hpp"
#include "typeface/font.hpp"
#include "gpu/texture/texture2d.hpp"
#include "resource_manager/resource_ref.hpp"


class gpuTextMesh : public gpuMeshInterface {
    mutable gpuMeshView view;
    gpuBuffer vbuffer;

    TextLayout text_layout;
    std::shared_ptr<Font> font;
    std::string str;
    gfxm::vec2 bounding_size;
    ResourceRef<gpuTexture2d> tex_font_atlas;
    ResourceRef<gpuTexture2d> tex_font_lookup;

    struct Vertex {
        gfxm::vec3 pos;
        gfxm::vec2 uv;
        float uv_lookup;
        uint32_t rgb;
    };
    
    void updateView() {
        static gpuMeshVtxDesc vtx({
            { 0, VFMT::Position_GUID,       sizeof(Vertex), offsetof(Vertex, pos) },
            { 0, VFMT::UV_GUID,             sizeof(Vertex), offsetof(Vertex, uv) },
            { 0, VFMT::TextUVLookup_GUID,   sizeof(Vertex), offsetof(Vertex, uv_lookup) },
            { 0, VFMT::ColorRGB_GUID,       sizeof(Vertex), offsetof(Vertex, rgb) },
        });
        view = {
            &vtx,
            { { vbuffer.getId(), 0 }, 0},
            { 0, 0 },
            GPU_IndexType::u32, 0,
            vertex_count,
            0
        };
    }
public:
    gpuTextMesh() {
        text_layout.space = TextLayout::SPACE::Y_UP;
    }

    const gpuMeshView*  getView() const override { return &view; }
    GPU_MESH_DESC_TYPE  getType() const override { return GPU_MESH_DESC_TYPE::TEXT; }
    GPU_Topology        getTopology() const override { return GPU_Topology::Triangles; }
    void                applySamplers(gpuShaderProgram* prog, ShaderSamplerSet& out) const override;
    PassResolution      resolvePass() const override {
        return { "VFX", GPU_BLEND_MODE::BLEND, 0, true };
    }

    void setFont(const std::shared_ptr<Font>& fnt) {
        this->font = fnt;
        text_layout.setFont(font.get());
    }
    void setString(const std::string& str) {
        this->str = str;
        text_layout.setString(str.data(), str.size());
    }

    void commit(float max_width = .0f, float scale = .01f);

    const std::string& getString() const { return str; }
};