#include "wireframe_pass.hpp"


gpuWireframePass::gpuWireframePass() {
    setSortMode(GPU_SORT_MODE::NONE);

    addBaseShaderSet(loadResource<gpuShaderSet>("core/shaders/modular/geo.main.vert"));
    addBaseShaderSet(loadResource<gpuShaderSet>("core/shaders/modular/wireframe.main.frag"));
}

void gpuWireframePass::onDraw(gpuRenderTarget* target, gpuRenderBucket* bucket, gpuFrameBuffer* fb, pipe_pass_id_t pass_id, const DRAW_PARAMS& params) {
    gpuDbgScopedGroup dbg_grp(getFullName());
    if (!target->dbg_drawWireframe) {
        return;
    }

    glDisable(GL_CULL_FACE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    glDisable(GL_LINE_SMOOTH);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);

    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

    bindFramebuffer(target, fb, params);

    drawCommands(target, bucket, pass_id, params);

    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

