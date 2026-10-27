#pragma once

#include <vector>
#include "gpu/pass/gpu_pass.hpp"


class gpuRenderSequence {
public:
    std::string dbg_name;

    std::vector<gpuPassInstance> passes;
    std::map<std::string, std::string> overrides;

    void init(
        const std::string& dbg_name,
        std::initializer_list<std::string> pass_list,
        std::initializer_list<std::pair<std::string, std::string>> overrides = {}
    );
};

