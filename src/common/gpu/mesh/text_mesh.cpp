#include "text_mesh.hpp"

#include "gpu/common_resources.hpp"


void gpuTextMesh::applySamplers(gpuShaderProgram* prog, ShaderSamplerSet& out) const {
    out.addTexture2dRef(prog, "texTextUVLookupTable", tex_font_lookup ? tex_font_lookup : getDefaultTexture("WHITE"));
    out.addTexture2dRef(prog, "texFontAtlas", tex_font_atlas ? tex_font_atlas : getDefaultTexture("WHITE"));
}

void gpuTextMesh::commit(float max_width, float scale) {
    text_layout.build();

    std::vector<Vertex> verts;
    verts.reserve(text_layout.glyphs.size() * 6);

    uint32_t color = 0xFFFFFFFF;

    for (int i = 0; i < text_layout.glyphs.size(); ++i) {
        auto g = text_layout.glyphs[i];
        if (!g.renderable) {
            continue;
        }
        auto q = g.makeQuad();
        
        verts.insert(verts.end(), {
            { q.pos[0], q.uv[0], q.lut_values[0], color },
            { q.pos[1], q.uv[1], q.lut_values[1], color },
            { q.pos[2], q.uv[2], q.lut_values[2], color },
            { q.pos[1], q.uv[1], q.lut_values[1], color },
            { q.pos[3], q.uv[3], q.lut_values[3], color },
            { q.pos[2], q.uv[2], q.lut_values[2], color },
        });
    }
    vertex_count = verts.size();

    bounding_size = gfxm::vec2(text_layout.bounding_width, text_layout.bounding_height);

    for (int i = 0; i < verts.size(); ++i) {
        auto& v = verts[i];
        v.pos.x -= (bounding_size.x * .5f);
        v.pos.y += (bounding_size.y);
        v.pos *= scale;
    }

    vbuffer.setArrayData(verts.data(), verts.size() * sizeof(verts[0]));

    ktImage imgFontAtlas;
    ktImage imgFontLookupTexture;
    font->loadRange(0, 256);
    font->buildAtlas(&imgFontAtlas, &imgFontLookupTexture);
    tex_font_atlas = ResourceManager::get()->create<gpuTexture2d>("");
    tex_font_lookup = ResourceManager::get()->create<gpuTexture2d>("");
    tex_font_atlas->setData(&imgFontAtlas);
    tex_font_lookup->setData(&imgFontLookupTexture);
    tex_font_lookup->setFilter(GPU_TEXTURE_FILTER_NEAREST);

    updateView();
}