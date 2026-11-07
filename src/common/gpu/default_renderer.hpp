#pragma once

#include "gpu/renderer.hpp"
#include "gpu/render_sequence.hpp"


struct Effect {
    RHSHARED<gpuShaderProgram> program;
    std::unordered_map<std::string, int> sampler_map;
    std::unordered_map<std::string, int> fragment_outputs;
};

class gpuDefaultRenderer : public gpuRenderer {
    gpuRenderSequence rseq_clear;
    gpuRenderSequence rseq_world;
    gpuRenderSequence rseq_layer;
    gpuRenderSequence rseq_blit_depth;
    gpuRenderSequence rseq_post;

    gpuRenderSequence rseq_shadowmap;

    Effect fx_ssao_blur;
    Effect fx_gamma_tonemap;
    Effect test_effect;

    void makePass(gpuPassInstance& inst, EngineRenderView* rv, const char* pass_name);
public:
    gpuDefaultRenderer();

    void initView(EngineRenderView* rv) override;
    gpuRT_Handle draw(gpuRenderBucket* bucket, EngineRenderView* rv, DRAW_PARAMS& params) override;
};

