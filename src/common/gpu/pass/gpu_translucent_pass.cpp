#include "gpu_translucent_pass.hpp"

#include "gpu/common_resources.hpp"

gpuTranslucentPass::gpuTranslucentPass() {
    setSortMode(GPU_SORT_MODE::BACK_TO_FRONT);
    addTexture("texCubemapIrradiance", ibl_maps.irradiance, SHADER_SAMPLER_CUBE_MAP);
    addTexture("texCubemapSpecular", ibl_maps.specular, SHADER_SAMPLER_CUBE_MAP);
    addTexture("texBrdfLut", tex_brdf_lut, SHADER_SAMPLER_TEXTURE2D);

    addBaseShaderSet(loadResource<gpuShaderSet>("core/shaders/modular/geo.main.vert"));
    addBaseShaderSet(loadResource<gpuShaderSet>("core/shaders/modular/transparent.main.frag"));
}

void gpuTranslucentPass::onDraw(gpuRenderTarget* target, gpuRenderBucket* bucket, gpuFrameBuffer* fb, pipe_pass_id_t pass_id, const DRAW_PARAMS& params) {
    gpuDbgScopedGroup dbg_grp(getFullName());
    glDisable(GL_CULL_FACE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glEnable(GL_SCISSOR_TEST);
    glDisable(GL_LINE_SMOOTH);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);

    bindFramebuffer(target, fb, params); 

    drawCommands(target, bucket, pass_id, params);
}
