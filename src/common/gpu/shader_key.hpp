#pragma once

#include <stdint.h>
#include <string>
#include <format>
#include <initializer_list>
#include "gpu/types.hpp"


struct gpuPermutations {
    std::map<std::string, int> perms;

    struct Perm {
        const char* name = nullptr;
        int value = 0;
    };

    void set(const char* name, int value) {
        perms[name] = value;
    }
    void set(const std::initializer_list<Perm>& list) {
        for (auto& i : list) {
            perms[i.name] = i.value;
        }
    }
};

