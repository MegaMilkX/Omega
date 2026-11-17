#pragma once

#include "gpu/gpu_types.hpp"
#include "gpu/draw_state_types.hpp"
#include "handle/hshared.hpp"
#include "gpu/gpu_shader_program.hpp"
#include "gpu/common/shader_sampler_set.hpp"
#include "gpu/vao/vao_desc.hpp"
#include "gpu/mesh/mesh_view.hpp"


struct gpuCompiledRenderableDesc {
    struct PassDesc {
        RHSHARED<gpuShaderProgram> prog;
        pipe_pass_id_t pass;
        GLenum gl_draw_buffers[GPU_FRAME_BUFFER_MAX_DRAW_COLOR_BUFFERS];
        ShaderSamplerSet sampler_set;
        draw_flags_t draw_flags = 0;
        GPU_BLEND_MODE blend_mode;

        uint32_t sampler_set_identity;
        uint32_t state_identity;

        GLuint vao = 0;
        GPU_Topology topology;

        gpuMeshBindOps bind_ops;
        gpuMeshBindOps inst_bind_ops;
    };

    std::vector<PassDesc> pass_array;
};

void gpuBindMeshBuffers(const gpuMeshView* view, const gpuMeshBindOps& ops);

class gpuShaderProgram;
bool gpuMakeVaoDesc(
    const gpuShaderProgram* prog, const gpuMeshVtxDesc& mesh_desc,
    gpuVAO_Desc& vao_desc, gpuMeshBindOps& bind_ops
);

class gpuRenderable;
class gpuMaterial;
class gpuMeshInterface;
class gpuInstancingDesc;
bool gpuCompileRenderablePasses(
    gpuCompiledRenderableDesc* binding,
    const gpuRenderable* renderable,
    const gpuMaterial* material,
    const gpuMeshInterface* mesh,
    const gpuInstancingDesc* inst_desc = 0
);

