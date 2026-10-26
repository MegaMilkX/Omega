#pragma once

// TODO: move viewport to gpu related stuff
#include "viewport/viewport.hpp"
#include "gpu/render_bucket.hpp"
#include "gpu/rt_pool/rt_entry.hpp"


class gpuRenderer {
public:
    virtual ~gpuRenderer() {}
    virtual void initView(EngineRenderView* rv) = 0;
    virtual gpuRT_Handle draw(gpuRenderBucket* bucket, EngineRenderView* rv, DRAW_PARAMS& params) = 0;
};

