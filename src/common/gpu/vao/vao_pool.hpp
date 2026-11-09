#pragma once

#include <unordered_map>
#include "vao_desc.hpp"


class gpuVAO_Pool {
    std::unordered_map<gpuVAO_Desc, GLuint, gpuVAO_DescHash> vao_map;
public:
    GLuint acquire(const gpuVAO_Desc& desc);
};