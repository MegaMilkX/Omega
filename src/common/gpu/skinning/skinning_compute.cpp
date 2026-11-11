#include "skinning_compute.hpp"

#include <vector>
#include "log/log.hpp"


static int s_init_count = 0;
static GLuint s_prog_skinning = 0;
static std::vector<gpuSkinTask*> skin_tasks;
static int scheduled_task_count = 0;
static int skin_task_run_count = 0;
static int loc_vertex_count = 0;

void gpuInitSkinning() {
    ++s_init_count;
    if (s_init_count > 1) {
        return;
    }

    
    GLuint cs = glCreateShader(GL_COMPUTE_SHADER);
    const char* cs_source = R"(
        #version 450
        layout(local_size_x = 128, local_size_y = 1, local_size_z = 1) in;

        struct VEC3 {
            float x, y, z;
        };

        struct GeomVertex {
            VEC3 pos;
            VEC3 normal;
            VEC3 tangent;
            VEC3 bitangent;
        };

        layout(std430, binding = 0) readonly  buffer GeomIn      { GeomVertex v_in[];  };
        layout(std430, binding = 1) readonly  buffer BoneIndex4Buf  { ivec4 BoneIndex4[]; };
        layout(std430, binding = 2) readonly  buffer BoneWeight4Buf { vec4  BoneWeight4[]; };
        layout(std430, binding = 3) readonly  buffer Pose        { mat4 Poses[]; };
        layout(std430, binding = 4) writeonly buffer GeomOut     { GeomVertex v_out[]; };

        uniform uint vertex_count;

        vec3 load(VEC3 v)  { return vec3(v.x, v.y, v.z); }
        VEC3 store(vec3 v) { return VEC3(v.x, v.y, v.z); }

        void main() {
            uint gid = gl_GlobalInvocationID.x;
            if (gid >= vertex_count) {
                return;
            }

            ivec4 bi = BoneIndex4[gid];
            vec4  w  = BoneWeight4[gid];

            // Blend the matrices once, then transform each vector once
            mat4 M = Poses[bi.x] * w.x + Poses[bi.y] * w.y + Poses[bi.z] * w.z + Poses[bi.w] * w.w;

            GeomVertex v = v_in[gid];

            GeomVertex o;
            o.pos       = store((M * vec4(load(v.pos),       1.0)).xyz);
            o.normal    = store((M * vec4(load(v.normal),    0.0)).xyz);
            o.tangent   = store((M * vec4(load(v.tangent),   0.0)).xyz);
            o.bitangent = store((M * vec4(load(v.bitangent), 0.0)).xyz);
            v_out[gid] = o;
        }
    )";

    glShaderSource(cs, 1, &cs_source, 0);
    glCompileShader(cs);
    GLint res = GL_FALSE;
    int infoLogLen;
    glGetShaderiv(cs, GL_COMPILE_STATUS, &res);
    glGetShaderiv(cs, GL_INFO_LOG_LENGTH, &infoLogLen);
    if (infoLogLen > 1) {
        std::vector<char> errMsg(infoLogLen + 1);
        glGetShaderInfoLog(cs, infoLogLen, NULL, &errMsg[0]);
        LOG_ERR("GLSL skin compute compile: " << &errMsg[0]);
    }

    s_prog_skinning = glCreateProgram();
    glAttachShader(s_prog_skinning, cs);
    glLinkProgram(s_prog_skinning);
    glGetProgramiv(s_prog_skinning, GL_LINK_STATUS, &res);
    glGetProgramiv(s_prog_skinning, GL_INFO_LOG_LENGTH, &infoLogLen);
    if (infoLogLen > 1) {
        std::vector<char> errMsg(infoLogLen + 1);
        glGetProgramInfoLog(s_prog_skinning, infoLogLen, NULL, &errMsg[0]);
        LOG_ERR("GLSL skin compute link: " << &errMsg[0]);
    }

    glDeleteShader(cs);

    loc_vertex_count = glGetUniformLocation(s_prog_skinning, "vertex_count");

    scheduled_task_count = 0;
}
void gpuCleanupSkinning() {
    for (int i = 0; i < skin_tasks.size(); ++i) {
        delete skin_tasks[i];
    }
    skin_tasks.clear();

    --s_init_count;
    if (s_init_count > 0) {
        return;
    }

    glDeleteProgram(s_prog_skinning);
}

gpuSkinTask* gpuCreateSkinTask() {
    gpuSkinTask* task = new gpuSkinTask;
    task->index = skin_tasks.size();
    skin_tasks.push_back(task);
    return task;
}
void gpuDestroySkinTask(gpuSkinTask* task) {
    // Move out of the scheduled section first
    if (task->index < scheduled_task_count) {
        int di = task->index;
        std::swap(skin_tasks[di], skin_tasks[scheduled_task_count - 1]);
        skin_tasks[di]->index = di;
        task->index = scheduled_task_count - 1;
        --scheduled_task_count;
    }
    // Move to end and remove
    int idx = task->index;
    if (idx != skin_tasks.size() - 1) {
        std::swap(skin_tasks[idx], skin_tasks.back());
        skin_tasks[idx]->index = idx;
    }
    skin_tasks.pop_back();
    delete task;
}
void gpuScheduleSkinTask(gpuSkinTask* task) {
    if (!task) {
        return;
    }
    if (task->index < scheduled_task_count) {
        // already scheduled
        return;
    }
    if (task->index == scheduled_task_count) {
        ++scheduled_task_count;
        return;
    }

    auto left = skin_tasks[scheduled_task_count];
    auto right = task;
    int old_idx = task->index;
    std::swap(skin_tasks[scheduled_task_count], skin_tasks[old_idx]);
    left->index = old_idx;
    right->index = scheduled_task_count;
    ++scheduled_task_count;
}

static void updateSkinVertexDataComputeSingle(
    const gfxm::mat4* pose_transforms, int pose_count,
    gpuBuffer* bufSrc,
    gpuBuffer* bufBoneIndices, gpuBuffer* bufBoneWeights,
    gpuBuffer* bufDst,
    gpuBuffer* bufPose,
    int vertex_count
) {
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, bufPose->getId());
    glBufferData(GL_SHADER_STORAGE_BUFFER, bufPose->getSize(), nullptr, GL_DYNAMIC_DRAW);  // orphan: don't wait on last frame's reads
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, pose_count * sizeof(pose_transforms[0]), pose_transforms);

    // Bind buffers
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, bufSrc->getId());

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, bufBoneIndices->getId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, bufBoneWeights->getId());

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, bufPose->getId());
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, bufDst->getId());

    glUniform1ui(loc_vertex_count, vertex_count);

    glDispatchCompute((vertex_count + 127) / 128, 1, 1);
}

void gpuRunSkinTasks() {
    skin_task_run_count = scheduled_task_count;
    if(scheduled_task_count > 0) {
        glBindVertexArray(0);
        glUseProgram(s_prog_skinning);

        for (int i = 0; i < scheduled_task_count; ++i) {
            auto t = *skin_tasks[i];
            if (!t.is_valid) {
                continue;
            }
            updateSkinVertexDataComputeSingle(
                t.pose_transforms, t.pose_count,
                t.bufSrc,
                t.bufBoneIndices, t.bufBoneWeights,
                t.bufDst,
                t.bufPose,
                t.vertex_count
            );
        }
        scheduled_task_count = 0;

        glUseProgram(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);

        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
    }
}
int gpuGetSkinTaskExecCount() {
    return skin_task_run_count;
}

void gpuUpdateSkinVertexDataCompute(gpuSkinTask* skin_instances, int count) {
    glBindVertexArray(0);

    glUseProgram(s_prog_skinning);
    for (int i = 0; i < count; ++i) {
        auto& data = skin_instances[i];
        if (!data.is_valid) {
            continue;
        }
        updateSkinVertexDataComputeSingle(
            data.pose_transforms, data.pose_count,
            data.bufSrc,
            data.bufBoneIndices, data.bufBoneWeights,
            data.bufDst,
            data.bufPose,
            data.vertex_count
        );
    }

    // Cleanup
    glUseProgram(0);

    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);
}