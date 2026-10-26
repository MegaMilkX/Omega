#pragma once

#include "rt_entry.hpp"


class gpuRT_Handle {
    friend class gpuRT_Pool;
    gpuRT_Pool* m_pool = nullptr;
    gpuRT_Entry* m_tex = nullptr;

    gpuRT_Handle(gpuRT_Pool* pool, gpuRT_Entry* tex) : m_pool(pool), m_tex(tex)
    {}
public:
    gpuRT_Handle() = default;
    gpuRT_Handle(const gpuRT_Handle&) = delete;
    gpuRT_Handle(std::nullptr_t)
    : m_pool(nullptr), m_tex(nullptr) {}
    gpuRT_Handle(gpuRT_Handle&& other) noexcept {
        if (this == &other) { return; }
        reset();
        m_pool = other.m_pool;
        m_tex = other.m_tex;
        other.m_pool = nullptr;
        other.m_tex = nullptr;
    }
    ~gpuRT_Handle() {
        reset();
    }

    gpuRT_Handle& operator=(const gpuRT_Handle&) = delete;
    gpuRT_Handle& operator=(gpuRT_Handle&& other) noexcept {
        if (this == &other) { return *this; }
        reset();
        m_pool = other.m_pool;
        m_tex = other.m_tex;
        other.m_pool = nullptr;
        other.m_tex = nullptr;
        return *this;
    }

    explicit operator bool() const { return m_tex != nullptr; }

    gpuRT_Entry* get() const { return m_tex; }
    gpuRT_Entry* operator->() const { return m_tex; }
    uint64_t uid() const { return m_tex ? m_tex->uid : 0; }
    const gpuRT_Desc& desc() const { return m_tex->desc; }

    void reset();
};

