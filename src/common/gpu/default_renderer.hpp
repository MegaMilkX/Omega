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


    gpuPassInstance pass_default;
    gpuPassInstance pass_pre_decal_blit;
    gpuPassInstance pass_decals_gbuffer;

    gpuPassInstance pass_ssao;
    gpuPassInstance pass_ssao_blur;
    gpuPassInstance pass_ssao_to_ormm;

    gpuPassInstance pass_sm_clear;
    gpuPassInstance pass_shadowmap;

    gpuPassInstance pass_ibl;
    gpuPassInstance pass_sm_test;
    gpuPassInstance pass_pbr_compose;
    gpuPassInstance pass_decals;
    gpuPassInstance pass_fog;
    gpuPassInstance pass_skybox;
    gpuPassInstance pass_pre_water_blit;
    gpuPassInstance pass_water;
    gpuPassInstance pass_translucent;
    gpuPassInstance pass_error;
    gpuPassInstance pass_wireframe;
    gpuPassInstance pass_vfx;

    gpuPassInstance pass_gamma_tone;


    void makePass(gpuPassInstance& inst, EngineRenderView* rv, const char* pass_name);
public:
    gpuDefaultRenderer();

    void initView(EngineRenderView* rv) override;
    gpuRT_Handle draw(gpuRenderBucket* bucket, EngineRenderView* rv, DRAW_PARAMS& params) override;
};

