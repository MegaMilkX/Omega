#pragma once

#include "gpu/renderer.hpp"
#include "gpu/render_sequence.hpp"


class gpuDefaultRenderer : public gpuRenderer {
    gpuRenderSequence rseq_clear;
    gpuRenderSequence rseq_world;
    gpuRenderSequence rseq_layer;
    gpuRenderSequence rseq_blit_depth;
    gpuRenderSequence rseq_post;

    gpuRenderSequence rseq_shadowmap;

    void makePass(gpuPassInstance& inst, EngineRenderView* rv, const char* pass_name);
public:
    gpuDefaultRenderer();

    void initView(EngineRenderView* rv) override;
    gpuRT_Handle draw(gpuRenderBucket* bucket, EngineRenderView* rv, DRAW_PARAMS& params) override;
};

