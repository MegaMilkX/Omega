#include "gpu_util.hpp"

#include "gpu/gpu_render_target.hpp"
#include "gpu/pass/gpu_pass.hpp"
#include "gpu/gpu_material.hpp"

static GLuint fullscreen_triangle_vao = 0;
static GLuint fullscreen_triangle_vbo = 0;
static GLuint cube_map_cube_vao = 0;
static GLuint cube_map_cube_vbo = 0;


bool gpuUtilInit() {{
        float vertices[] = {
            -1.0f, -1.0f, 0.0f,     3.0f, -1.0f, 0.0f,      -1.0f, 3.0f, 0.0f
        };

        glGenVertexArrays(1, &fullscreen_triangle_vao);
        glBindVertexArray(fullscreen_triangle_vao);
        glGenBuffers(1, &fullscreen_triangle_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, fullscreen_triangle_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(
            0,
            3, GL_FLOAT, GL_FALSE,
            0, (void*)0 /* offset */
        );

        glBindVertexArray(0);
    }
    {
        static const GLfloat vertices[] = {
            -1.0f,-1.0f,-1.0f,
            -1.0f, 1.0f, 1.0f,
            -1.0f,-1.0f, 1.0f,
            1.0f, 1.0f,-1.0f,
            -1.0f, 1.0f,-1.0f,
            -1.0f,-1.0f,-1.0f,
            1.0f,-1.0f, 1.0f,
            1.0f,-1.0f,-1.0f,
            -1.0f,-1.0f,-1.0f,
            1.0f, 1.0f,-1.0f,
            -1.0f,-1.0f,-1.0f,
            1.0f,-1.0f,-1.0f,
            -1.0f,-1.0f,-1.0f,
            -1.0f, 1.0f,-1.0f,
            -1.0f, 1.0f, 1.0f,
            1.0f,-1.0f, 1.0f,
            -1.0f,-1.0f,-1.0f,
            -1.0f,-1.0f, 1.0f,
            -1.0f, 1.0f, 1.0f,
            1.0f,-1.0f, 1.0f,
            -1.0f,-1.0f, 1.0f,
            1.0f, 1.0f, 1.0f,
            1.0f, 1.0f,-1.0f,
            1.0f,-1.0f,-1.0f,
            1.0f,-1.0f,-1.0f,
            1.0f,-1.0f, 1.0f,
            1.0f, 1.0f, 1.0f,
            1.0f, 1.0f, 1.0f,
            -1.0f, 1.0f,-1.0f,
            1.0f, 1.0f,-1.0f,
            1.0f, 1.0f, 1.0f,
            -1.0f, 1.0f, 1.0f,
            -1.0f, 1.0f,-1.0f,
            1.0f, 1.0f, 1.0f,
            1.0f,-1.0f, 1.0f,
            -1.0f, 1.0f, 1.0f
        };

        glGenVertexArrays(1, &cube_map_cube_vao);
        glBindVertexArray(cube_map_cube_vao);
        glGenBuffers(1, &cube_map_cube_vbo);
        glBindBuffer(GL_ARRAY_BUFFER, cube_map_cube_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(
            0,
            3, GL_FLOAT, GL_FALSE,
            0, (void*)0 /* offset */
        );

        glBindVertexArray(0);
    }
    return true;
}
void gpuUtilCleanup() {
    glDeleteVertexArrays(1, &fullscreen_triangle_vao);
    glDeleteBuffers(1, &fullscreen_triangle_vbo);

    glDeleteVertexArrays(1, &cube_map_cube_vao);
    glDeleteBuffers(1, &cube_map_cube_vbo);
}

static GLenum samplerTargetFromType(SHADER_SAMPLER_TYPE type) {
    switch (type) {
    case SHADER_SAMPLER_TEXTURE2D:
    case SHADER_SAMPLER_TEXTURE2D_REF:
        return GL_TEXTURE_2D;
    case SHADER_SAMPLER_TEXTURE2DARRAY:
        return GL_TEXTURE_2D_ARRAY;
    case SHADER_SAMPLER_CUBE_MAP:
        return GL_TEXTURE_CUBE_MAP;
    case SHADER_SAMPLER_TEXTURE_BUFFER:
        return GL_TEXTURE_BUFFER;
    default:
        return 0;
    }
}
void gpuBindSamplers(const gpuRenderTarget*, gpuPassInstance* pass_inst, const ShaderSamplerSet* sampler_set) {
    for (int j = 0; j < sampler_set->count(); ++j) {
        const auto& sampler = sampler_set->get(j);
        GLuint texture_id = 0;
        GLenum gl_target = 0;

        if (sampler.source == SHADER_SAMPLER_SOURCE_CHANNEL_IDX) {
            // Pass input: the texture supplied this run decides both id and target.
            // sampler.type is not consulted here.
            //assert(sampler.pass_input_idx >= 0 &&
            //       (size_t)sampler.pass_input_idx < pass_inst->texture_input_scratch.size());
            const auto& item = pass_inst->texture_input_scratch[sampler.pass_input_idx];
            texture_id = item.tex_id;
            gl_target  = item.target;
        } else {
            // Anything else: the declared type decides the target.
            assert(sampler.source == SHADER_SAMPLER_SOURCE_GPU);
            gl_target = samplerTargetFromType(sampler.type);
            if (sampler.type == SHADER_SAMPLER_TEXTURE2D_REF) {
                // Asset-backed texture: readiness can change as it streams in.
                texture_id = sampler.tex_ref.isReady() ? sampler.tex_ref->getId() : 0;
            } else {
                texture_id = sampler.texture_id;
            }
        }

        if (!gl_target) {
            assert(false && "unsupported sampler type, or pass input with no target");
            continue;
        }

        glActiveTexture(GL_TEXTURE0 + sampler.slot);
        GL_CHECK(glBindTexture(gl_target, texture_id));
    }
}

void gpuMakeDrawBuffersArray(gpuPass* pip_pass, GLuint programid, GLenum* draw_buffers, int max_count) {
    const int MAX_COLOR_OUTPUTS = platformGeti(PLATFORM_MAX_COLOR_OUTPUTS);

    // TODO: Use output array already populated in gpuShaderProgram instead of redoing glGetProgramInterfaceiv
    /*{
        std::fill(draw_buffers, draw_buffers + max_count, GL_NONE);

        GLint count = 0;
        int name_len = 0;
        const int NAME_MAX_LEN = 64;
        char name[NAME_MAX_LEN];
        GLenum props[] = { GL_TYPE, GL_LOCATION, GL_LOCATION_INDEX, GL_ARRAY_SIZE };
        GLint values[4];
        GLsizei length;
        glGetProgramInterfaceiv(programid, GL_PROGRAM_OUTPUT, GL_ACTIVE_RESOURCES, &count);
        for (int i = 0; i < count; ++i) {
            glGetProgramResourceName(programid, GL_PROGRAM_OUTPUT, i, NAME_MAX_LEN, &name_len, name);
            glGetProgramResourceiv(programid, GL_PROGRAM_OUTPUT, i, 4, props, 4, &length, values);
            const int loc = values[1];

            std::string output_name(name, name + name_len);

            if (output_name.starts_with("gl_")) {
                continue;
            }

            if (output_name.starts_with("out")) {
                output_name = output_name.substr(3);
            }

            const auto& ch_desc = pip_pass->getChannelDescByShaderTargetName(output_name);
            if (!ch_desc) {
                continue;
            }

            if (!ch_desc->writes) {
                // There is a frag out with that name but pass thinks it doesn't write to it
                // That means automatic output pulling was disabled for this pass
                // OR this is a foreign program with differing outputs
                // OR somebody added a frag output in an extension, which should never be done
                continue;
            }

            draw_buffers[loc] = GL_COLOR_ATTACHMENT0 + ch_desc->fb_attachment_idx;
        }
    }*/

    std::fill(draw_buffers, draw_buffers + max_count, GL_NONE);
    memset(draw_buffers, 0, max_count * sizeof(draw_buffers[0]));
    for (int j = 0; j < pip_pass->channelCount(); ++j) {
        const gpuPass::ChannelDesc* ch_desc = pip_pass->getChannelDesc(j);
        if (!ch_desc->writes) {
            continue;
        }

        const std::string& tgt_name = ch_desc->target_local_name;
        std::string out_name = MKSTR("out" << tgt_name);
        GLint loc = glGetFragDataLocation(programid, out_name.c_str());
        if (loc == -1) {
            continue;
        }
        if (loc >= platformGeti(PLATFORM_MAX_COLOR_OUTPUTS)) {
            LOG_ERR("Renderable: Fragment shader output location exceeds limit");
            assert(false);
            break;
        }

        draw_buffers[loc] = GL_COLOR_ATTACHMENT0 + ch_desc->fb_attachment_idx;
    }
}

void gpuDrawFullscreenTriangle() {
    glBindVertexArray(fullscreen_triangle_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}
void gpuDrawCubeMapCube() {
    glBindVertexArray(cube_map_cube_vao);
    glDrawArrays(GL_TRIANGLES, 0, 12 * 3);
    glBindVertexArray(0);
}