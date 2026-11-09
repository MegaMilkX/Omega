#pragma once

#include <stdint.h>
#include <format>
#include "platform/gl/glextutil.h"
#include "gpu/types.hpp"
#include "log/log.hpp"


// exactly 64 BYTES
inline uint64_t gpu_hash64bytes(const void* data) {
    uint64_t w[8];
    memcpy(w, data, 64);

    constexpr uint64_t K0 = 0x9E3779B97F4A7C15ull;
    constexpr uint64_t K1 = 0xC2B2AE3D27D4EB4Full;
    uint64_t a = 0x243F6A8885A308D3ull;
    uint64_t b = 0x13198A2E03707344ull;

    for (int i = 0; i < 8; i += 2) {
        a = (a ^ w[i])     * K0;  a ^= a >> 32;
        b = (b ^ w[i + 1]) * K1;  b ^= b >> 32;
    }
    uint64_t h = (a + ((b << 31) | (b >> 33))) * K0;
    return h ^ (h >> 32);
}

enum class GPU_AttribType : uint8_t {
    i8,
    i16,
    i32,
    Fixed,
    Float,
    HalfFloat,
    Double,
    u8,
    u16,
    u32,
    //GL_INT_2_10_10_10_REV,
    //GL_UNSIGNED_INT_2_10_10_10_REV,
    //GL_UNSIGNED_INT_10F_11F_11F_REV,
    COUNT
};
static_assert(int(GPU_AttribType::COUNT) < (1 << 5));
inline const char* GPU_AttribTypeToString(GPU_AttribType t) {
    switch (t) {
    case GPU_AttribType::i8: return "i8";
    case GPU_AttribType::i16: return "i16";
    case GPU_AttribType::i32: return "i32";
    case GPU_AttribType::Fixed: return "Fixed";
    case GPU_AttribType::Float: return "Float";
    case GPU_AttribType::HalfFloat: return "HalfFloat";
    case GPU_AttribType::Double: return "Double";
    case GPU_AttribType::u8: return "u8";
    case GPU_AttribType::u16: return "u16";
    case GPU_AttribType::u32: return "u32";
    }
    return "<unk>";
}
inline GLenum GPU_AttribTypeToGL(GPU_AttribType t) {
    switch (t) {
    case GPU_AttribType::i8: return GL_BYTE;
    case GPU_AttribType::i16: return GL_SHORT;
    case GPU_AttribType::i32: return GL_INT;
    case GPU_AttribType::Fixed: return GL_FIXED;
    case GPU_AttribType::Float: return GL_FLOAT;
    case GPU_AttribType::HalfFloat: return GL_HALF_FLOAT;
    case GPU_AttribType::Double: return GL_DOUBLE;
    case GPU_AttribType::u8: return GL_UNSIGNED_BYTE;
    case GPU_AttribType::u16: return GL_UNSIGNED_SHORT;
    case GPU_AttribType::u32: return GL_UNSIGNED_INT;
    }
    return GL_FALSE;
}
inline GPU_AttribType GPU_GLenumToAttribType(GLenum t) {
    switch (t) {
    case GL_BYTE: return GPU_AttribType::i8;
    case GL_SHORT: return GPU_AttribType::i16;
    case GL_INT: return GPU_AttribType::i32;
    case GL_FIXED: return GPU_AttribType::Fixed;
    case GL_FLOAT: return GPU_AttribType::Float;
    case GL_HALF_FLOAT: return GPU_AttribType::HalfFloat;
    case GL_DOUBLE: return GPU_AttribType::Double;
    case GL_UNSIGNED_BYTE: return GPU_AttribType::u8;
    case GL_UNSIGNED_SHORT: return GPU_AttribType::u16;
    case GL_UNSIGNED_INT: return GPU_AttribType::u32;
    }
    return GPU_AttribType(0);
}


struct gpuVertexAttrib {
    uint16_t bits = 0;
    uint16_t relative_offset = 0;

    // NOTE: divisor is a binding_index state,
    // but it's stored here to keep vao desc at 64bytes

    // layout: [0..2] count (0 = disabled), [3..6] type, [7] normalized,
    //         [8] integer, [9..12] binding, [13..15] divisor (see below)
    bool     enabled()          const { return count() != 0; }
    unsigned count()            const { return bits & 7; }
    GPU_AttribType type()       const { return GPU_AttribType((bits >> 3) & 15); }
    bool     normalized()       const { return (bits >> 7) & 1; }
    bool     integer()          const { return (bits >> 8) & 1; }
    unsigned binding_index()    const { return (bits >> 9) & 15; }
    unsigned divisor()          const { return (bits >> 13) & 7; }

    void set_count(unsigned c) { bits |= (c & 7); }
    void set_type(GPU_AttribType t) { bits |= ((unsigned(t) & 15) << 3); }
    void set_normalized(bool b) { bits |= ((b & 1) << 7); }
    void set_integer(bool b) { bits |= ((b & 1) << 8); }
    void set_binding_index(unsigned i) { bits |= ((i & 15) << 9); }
    void set_divisor(unsigned d) { bits |= ((d & 7) << 13); }
};


struct gpuVAO_Desc {
    gpuVertexAttrib attribs[GPU_MAX_VERTEX_ATTRIBS];
    // divisor is kept in attribs even though it belongs to binding indices

    gpuVAO_Desc() {
        memset(this, 0, sizeof(*this));
    }
    gpuVAO_Desc(const gpuVAO_Desc& other) {
        memcpy(this, &other, sizeof(*this));
    }
    gpuVAO_Desc(gpuVAO_Desc&& other) noexcept {
        memcpy(this, &other, sizeof(*this));
    }
    gpuVAO_Desc& operator=(gpuVAO_Desc&& other) noexcept {
        memcpy(this, &other, sizeof(*this));
        return *this;
    }
    gpuVAO_Desc& operator=(const gpuVAO_Desc& other) {
        memcpy(this, &other, sizeof(*this));
        return *this;
    }

    bool operator==(const gpuVAO_Desc& other) const {
        return 0 == memcmp(this, &other, sizeof(*this));
    }
    bool operator!=(const gpuVAO_Desc& other) const {
        return !this->operator==(other);
    }

    size_t hash() const {
        static_assert(sizeof(*this) == 64);
        return gpu_hash64bytes(this);
    }

    void dbgLog() const {
        LOG_DBG("VAO Desc:");
        for (int i = 0; i < GPU_MAX_VERTEX_ATTRIBS; ++i) {
            const auto& a = attribs[i];
            if (!a.enabled()) {
                continue;
            }
            LOG_DBG(std::format(
                "\tA[{}]->B[{}]: count: {}, type: {}, offset: {}",
                i,
                a.binding_index(),
                a.count(),
                GPU_AttribTypeToString(a.type()),
                a.relative_offset
            ));
        }
    }
};
struct gpuVAO_DescHash {
    size_t operator() (const gpuVAO_Desc& k) const { return k.hash(); }
};

struct gpuAttribBindOps {
    uint64_t stream_identifier; // Can be a gl buffer id, pointer, whatever
    uint32_t offset_adjust;
    uint16_t stride;
    uint8_t binding_index;
};
struct gpuMeshBindOps {
    std::vector<gpuAttribBindOps> ops;
};

