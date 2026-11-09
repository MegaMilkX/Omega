#include "gpu_pass.hpp"
#include "gpu/render_bucket.hpp"


int gpuDbgScopedGroup::msg_counter = 0;


void gpuPass::addBaseShaderSet(const ResourceRef<gpuShaderSet>& shaders) {
    base_shader_sets.push_back(shaders);
    // TODO: invalidate?
}
gpuShaderProgram* gpuPass::getProgram() {
    return default_program.get();
}

void gpuPass::drawCommands(gpuRenderTarget* target, gpuRenderBucket* bucket, pipe_pass_id_t pass_id, DRAW_PARAMS params) {
    auto& commands = bucket->getPassCommands(pass_id);
    if (commands.empty()) {
        return;
    }
    
    GLuint last_vao = 0;
    uint32_t last_prog_id = -1;
    uint32_t last_state_id = -1;
    uint32_t last_sampler_set_id = -1;
    for (int i = 0; i < commands.size(); ++i) {
        auto& cmd = commands[i];
        if (params.layer >= 0 && cmd.layer != params.layer) {
            // TODO: Should only iterate the relevant layer
            continue;
        }

        if (last_sampler_set_id != cmd.sampler_set_id) {
            gpuBindSamplers(target, this, &cmd.rdr_pass->sampler_set);
            last_sampler_set_id = cmd.sampler_set_id;
        }
        if (last_prog_id != cmd.program_id) {
            gpuBindDrawBuffers(cmd);
            gpuBindProgram(cmd);
            last_prog_id = cmd.program_id;
        }
        if (last_state_id != cmd.state_id) {
            gpuSetModes(cmd);
            gpuSetBlending(cmd);
            last_state_id = cmd.state_id;
        }

        cmd.renderable->bindSamplerOverrides(cmd.renderable_pass_id);
        cmd.renderable->bindUniformBuffers();
        if (cmd.renderable->getMaterial()) {
            cmd.renderable->getMaterial()->bindUniformBuffers();
        }
        cmd.renderable->uploadUniforms(cmd.renderable_pass_id);

        auto rdr_pass = cmd.rdr_pass;
        auto binding = rdr_pass->binding;

        if(last_vao != rdr_pass->vao) {
            glBindVertexArray(rdr_pass->vao);
            last_vao = rdr_pass->vao;
        }

        const bool instanced = cmd.instance_count > 0;
        if (instanced) {
            auto view = cmd.renderable->getInstancingDesc()->getView();
            gpuBindMeshBuffers(view, rdr_pass->inst_bind_ops);
        }

        auto view = cmd.renderable->getMeshDesc()->getView();
        gpuBindMeshBuffers(view, rdr_pass->bind_ops);
        const bool indexed = view->index_stream.buf != 0;
        if (indexed) {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, view->index_stream.buf);
        }

        GLenum mode = GL_TRIANGLES;
        switch (binding.draw_mode) {
        case MESH_DRAW_POINTS: mode = GL_POINTS; break;
        case MESH_DRAW_LINES: mode = GL_LINES; break;
        case MESH_DRAW_LINE_STRIP: mode = GL_LINE_STRIP; break;
        case MESH_DRAW_LINE_LOOP: mode = GL_LINE_LOOP; break;
        case MESH_DRAW_TRIANGLES: mode = GL_TRIANGLES; break;
        case MESH_DRAW_TRIANGLE_STRIP: mode = GL_TRIANGLE_STRIP; break;
        case MESH_DRAW_TRIANGLE_FAN: mode = GL_TRIANGLE_FAN; break;
        default: assert(false);
        };

        if (instanced) { // TODO: possible instance count mismatch in cmd
            if (indexed) {
                glDrawElementsInstanced(mode, view->count, GL_UNSIGNED_INT, 0, cmd.instance_count);
            } else {
                glDrawArraysInstanced(mode, 0, view->count, cmd.instance_count);
            }
        } else {
            if(indexed) {
                glDrawElements(mode, view->count, GL_UNSIGNED_INT, 0); // TODO: byte offset
            } else {
                glDrawArrays(mode, 0, view->count); // TODO: first
            }
        }
    }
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