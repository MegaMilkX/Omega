#include "gpu_pass.hpp"

int gpuDbgScopedGroup::msg_counter = 0;


void gpuPass::addBaseShaderSet(const ResourceRef<gpuShaderSet>& shaders) {
    base_shader_sets.push_back(shaders);
    // TODO: invalidate?
}
gpuShaderProgram* gpuPass::getProgram() {
    return default_program.get();
}

void gpuPass::bindFramebuffer(gpuRenderTarget* target, gpuFrameBuffer* fb, const DRAW_PARAMS& params) {
    gpuFrameBufferBind(fb);

    gfxm::ivec2 fbsz = fb->getSize();
    glViewport(0, 0, fbsz.x, fbsz.y);
    glScissor(0, 0, fbsz.x, fbsz.y);
    
    /*
    auto tgt = target;
    gfxm::ivec2 tgtsz(tgt->getWidth(), tgt->getHeight());

    float vpfx = params.viewport_x / float(tgtsz.x);
    float vpfy = params.viewport_y / float(tgtsz.y);
    float vpfw = params.viewport_width / float(tgtsz.x);
    float vpfh = params.viewport_height / float(tgtsz.y);

    glViewport(vpfx * fbsz.x, vpfy * fbsz.y, vpfw * fbsz.x, vpfh * fbsz.y);
    glScissor(vpfx * fbsz.x, vpfy * fbsz.y, vpfw * fbsz.x, vpfh * fbsz.y);*/

    uint8_t color_mask = getColorMask();
    glColorMask(
        (color_mask & 0x1) ? GL_TRUE : GL_FALSE,
        (color_mask & 0x2) ? GL_TRUE : GL_FALSE,
        (color_mask & 0x4) ? GL_TRUE : GL_FALSE,
        (color_mask & 0x8) ? GL_TRUE : GL_FALSE
    );
}

void gpuPass::sortCommands(gpuRenderCmd* commands, size_t count, const DRAW_PARAMS& params) {
    switch (sort_mode) {
    case GPU_SORT_MODE::NONE:
        std::sort(commands, commands + count, [](const gpuRenderCmd& a, const gpuRenderCmd& b)->bool {
            return a.layer < b.layer;
        });
        break;
    case GPU_SORT_MODE::STATE_CHANGE: {
        std::sort(commands, commands + count, [](const gpuRenderCmd& a, const gpuRenderCmd& b)->bool {
            if(a.layer == b.layer) {
                if (a.program_id == b.program_id) {
                    if (a.state_id == b.state_id) {
                        return a.sampler_set_id < b.sampler_set_id;
                    }
                    return a.state_id < b.state_id;
                }
                return a.program_id < b.program_id;
            }
            return a.layer < b.layer;
        });
        break;
    }
    case GPU_SORT_MODE::FRONT_TO_BACK: {
        const gfxm::mat4 cam_transform = gfxm::inverse(params.view);
        const gfxm::vec3 cam_forward = -cam_transform[2];
        const gfxm::vec3 cam_pos = cam_transform[3];
        for (int i = 0; i < count; ++i) {
            auto& cmd = commands[i];
            cmd.depth = gfxm::dot(cam_forward, cmd.renderable->getSortHint() - cam_pos);
        }
        std::sort(commands, commands + count, [](const gpuRenderCmd& a, const gpuRenderCmd& b)->bool {
            if(a.layer == b.layer) {
                if (fabsf(a.depth) - fabsf(b.depth) < 1e-6f) {
                    return a.sort_bias < b.sort_bias;
                }
                return a.depth < b.depth;
            }
            return a.layer < b.layer;
        });
        break;
    }
    case GPU_SORT_MODE::BACK_TO_FRONT: {
        const gfxm::mat4 cam_transform = gfxm::inverse(params.view);
        const gfxm::vec3 cam_forward = -cam_transform[2];
        const gfxm::vec3 cam_pos = cam_transform[3];
        for (int i = 0; i < count; ++i) {
            auto& cmd = commands[i];
            cmd.depth = gfxm::dot(cam_forward, cmd.renderable->getSortHint() - cam_pos);
        }
        std::sort(commands, commands + count, [](const gpuRenderCmd& a, const gpuRenderCmd& b)->bool {
            if(a.layer == b.layer) {
                if (fabsf(a.depth) - fabsf(b.depth) < 1e-6f) {
                    return a.sort_bias < b.sort_bias;
                }
                return a.depth > b.depth;
            }
            return a.layer < b.layer;
        });
        break;
    }
    default:
        assert(false);
    }
}