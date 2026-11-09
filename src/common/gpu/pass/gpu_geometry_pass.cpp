#include "gpu_geometry_pass.hpp"

gpuGeometryPass::gpuGeometryPass() {

}

void gpuGeometryPass::onDraw(gpuRenderTarget* target, gpuRenderBucket* bucket, gpuFrameBuffer* fb, pipe_pass_id_t pass_id, const DRAW_PARAMS& params) {
    gpuDbgScopedGroup dbg_grp(getFullName());

    glDisable(GL_CULL_FACE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    glDisable(GL_LINE_SMOOTH);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);

    bindFramebuffer(target, fb, params);

    drawCommands(target, bucket, pass_id, params);
}

