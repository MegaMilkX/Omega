#pragma once

#include <string>
#include <stdint.h>
#include "platform/gl/glextutil.h"
#include "gpu/texture/texture.hpp"

#include "rt_handle.hpp"
#include "gpu/fbo_pool/fbo_pool.hpp"



class gpuRT_Pool {
    friend gpuRT_Handle;
public:
    struct Stats {
        size_t live_count = 0;
        size_t live_bytes = 0;
        size_t pooled_count = 0;
        size_t pooled_bytes = 0;
        uint64_t created_total = 0;
        uint64_t reused_total = 0;
    };
private:
    uint64_t frame = 1;
    uint64_t next_uid = 1;

    std::unordered_map<uint64_t, std::unique_ptr<gpuRT_Entry>> storage;
    std::unordered_map<gpuRT_Desc, std::vector<gpuRT_Entry*>, gpuRTDescHash> free_list;

    gpuFBO_Pool fbo_pool;

    Stats stats;

    void release(gpuRT_Entry*);
    void destroy(gpuRT_Entry*);
public:
    gpuRT_Pool() = default;
    gpuRT_Pool(const gpuRT_Pool&) = delete;
    gpuRT_Pool& operator=(const gpuRT_Pool&) = delete;
    ~gpuRT_Pool();

    gpuFBO_Pool& getFboPool() { return fbo_pool; }

    gpuRT_Handle acquire(const char* dbg_name, gpuTextureType type, int w, int h, GLenum fmt, int layers = 1, uint8_t mips = 1, uint8_t samples = 1);
    gpuRT_Handle acquire(const gpuRT_Desc& desc);

    Stats getStats() const { return stats; }
    void logStats() const;

    void beginFrame() {
        ++frame;
        fbo_pool.beginFrame();
    }
    void trim(uint32_t max_idle_frames = 8);
    void releaseAllUnused();
};

