#pragma once

#include "gpu/gpu_pipeline.hpp"
#include "gpu/gpu_renderable.hpp"
#include "gpu/render_bucket.hpp"
#include "gpu/gpu_asset_cache.hpp"
#include "gpu/device.hpp"
#include "gpu/render_sequence.hpp"
#include "config.hpp"
#include "param_block/transform_block.hpp"
#include "transform_node/transform_node.hpp"
#include "gpu/rt_pool/rt_entry.hpp"


bool gpuInit();
void gpuCleanup();

gpuDevice* gpuGetDevice();

build_config::gpuPipelineCommon* gpuGetPipeline();

//gpuRenderTarget* gpuGetDefaultRenderTarget();

void gpuAddTransformSync(gpuTransformBlock* block, HTransform node);
void gpuRemoveTransformSync(gpuTransformBlock* block);
void gpuUpdateTransformSync();

class gpuMaterial;
void gpuScheduleMaterialTick(gpuMaterial*);
void gpuTickMaterials(float dt);

void gpuDraw(
    gpuRenderBucket* bucket, gpuRenderTarget* target,
    const DRAW_PARAMS& params
);
void gpuDrawLightmapSample(
    gpuMeshShaderBinding** bindings, int count, const DRAW_PARAMS& params
);
void gpuDrawUVWires(
    gpuMeshShaderBinding** bindings, int count, const DRAW_PARAMS& params
);
void gpuDrawFullscreenTriangle();
void gpuDrawCubeMapCube();
void gpuDrawTextureToDefaultFrameBuffer(
    gpuTexture2d* texture,
    gpuTexture2d* depth = 0,
    RT_OUTPUT output_mode = RT_OUTPUT_AUTO,
    const gfxm::rect& rc_ratio = gfxm::rect(0,0,1,1)
);
void gpuDrawToDefaultFrameBuffer(gpuRenderTarget* target, const gfxm::rect& rc_ratio);
void gpuDrawToDefaultFrameBuffer(gpuRT_Handle h, const gfxm::rect& rc_ratio, RT_OUTPUT mode = RT_OUTPUT_RGB);
void gpuDrawTextureToFramebuffer(gpuTexture2d* texture, GLuint framebuffer, int* vp);

gpuAssetCache* gpuGetAssetCache();
