#pragma once

#include <initializer_list>
#include <unordered_map>
#include <memory>
#include "gpu/rt_pool/rt_handle.hpp"
#include "gpu/gpu_framebuffer.hpp"


constexpr int gpuFBO_MAX_COLOR_ATTACHMENTS = 8;

struct gpuFBO_AttachmentRef {
    gpuRT_Entry* tex_entry = nullptr;
    int16_t level = 0;
    int16_t layer = 0;
};

struct gpuFBO_Desc {
    gpuFBO_AttachmentRef depth;
    gpuFBO_AttachmentRef color[gpuFBO_MAX_COLOR_ATTACHMENTS];
};

struct gpuFBO_AttachmentKey {
    uint64_t tex_uid = 0;
    int16_t  level = 0;
    int16_t  layer = 0;
    //int32_t  pad = 0;
    
    gpuFBO_AttachmentKey() {
        memset(this, 0, sizeof(*this));
    }
    gpuFBO_AttachmentKey(const gpuFBO_AttachmentKey& other) {
        memcpy(this, &other, sizeof(*this));
    }
    gpuFBO_AttachmentKey(gpuFBO_AttachmentKey&& other) noexcept {
        memcpy(this, &other, sizeof(*this));
        memset(&other, 0, sizeof(*this));
    }

    gpuFBO_AttachmentKey& operator=(const gpuFBO_AttachmentKey& other) {
        memcpy(this, &other, sizeof(*this));
        return *this;
    }
    gpuFBO_AttachmentKey& operator=(gpuFBO_AttachmentKey&& other) noexcept {
        memcpy(this, &other, sizeof(*this));
        memset(&other, 0, sizeof(*this));
        return *this;
    }

    bool operator==(const gpuFBO_AttachmentKey& other) const {
        return 0 == memcmp(this, &other, sizeof(*this));
    }
    bool operator!=(const gpuFBO_AttachmentKey& other) const {
        return !this->operator==(other);
    }
};


inline uint64_t gpu_fbo_fnv1a(const void* data, size_t len) {
    const uint8_t* p = (const uint8_t*)data;
    uint64_t h = 0xcbf29ce484222325ull;      // offset basis
    for (size_t i = 0; i < len; ++i) {
        h ^= p[i];                           // mix in the byte
        h *= 0x100000001b3ull;               // multiply by the FNV prime
    }
    return h;
}
struct gpuFBO_Key {
    gpuFBO_AttachmentKey   depth;
    gpuFBO_AttachmentKey   color[gpuFBO_MAX_COLOR_ATTACHMENTS];

    gpuFBO_Key() {
        memset(this, 0, sizeof(*this));
    }
    gpuFBO_Key(const gpuFBO_Key& other) {
        memcpy(this, &other, sizeof(*this));
    }
    gpuFBO_Key(gpuFBO_Key&& other) noexcept {
        memcpy(this, &other, sizeof(*this));
        memset(&other, 0, sizeof(*this));
    }

    gpuFBO_Key& operator=(const gpuFBO_Key& other) {
        memcpy(this, &other, sizeof(*this));
        return *this;
    }
    gpuFBO_Key& operator=(gpuFBO_Key&& other) noexcept {
        memcpy(this, &other, sizeof(*this));
        memset(&other, 0, sizeof(*this));
        return *this;
    }

    bool operator==(const gpuFBO_Key& other) const {
        return 0 == memcmp(this, &other, sizeof(*this));
    }
    bool operator!=(const gpuFBO_Key& other) const {
        return !this->operator==(other);
    }
};
struct gpuFBO_KeyHash {
    size_t operator() (const gpuFBO_Key& k) const {
        return gpu_fbo_fnv1a(&k, sizeof(k));
    }
};

struct gpuFBO_Entry {
    std::unique_ptr<gpuFrameBuffer> fbo;
    int width = 0;
    int height = 0;
    gpuFBO_Key key;
    uint64_t last_used_frame = 0;
};

class gpuFBO_Pool {
public:
    struct Stats {
        size_t   fbo_count = 0;
        uint64_t created_total = 0;
        uint64_t hits = 0;
        uint64_t misses = 0;
        uint64_t evicted_by_texture = 0;
        uint64_t evicted_by_trim = 0;
    };
private:
    std::unordered_map<gpuFBO_Key, std::unique_ptr<gpuFBO_Entry>, gpuFBO_KeyHash> storage;
    std::unordered_map<uint64_t, std::vector<gpuFBO_Entry*>> texuid_to_fbos;
    uint64_t frame = 1;
    Stats stats;

    std::unique_ptr<gpuFBO_Entry> createEntry(const gpuFBO_Key& k, const gpuFBO_Desc& d);
    void destroyFbo(gpuFBO_Entry* f);
    void linkTextures(gpuFBO_Entry* f);
    void unlinkTextures(gpuFBO_Entry* f);
public:
    gpuFBO_Pool() {}
    gpuFBO_Pool(const gpuFBO_Pool&) = delete;
    gpuFBO_Pool& operator=(const gpuFBO_Pool&) = delete;

    void beginFrame() { ++frame; }
    void trim(uint32_t max_idle_frames);
    void clear();

    gpuFrameBuffer* acquire(const gpuFBO_Desc& desc);

    void onTextureDestroyed(uint64_t uid);

    Stats getStats() const { return stats; }
    void logStats() const;
};