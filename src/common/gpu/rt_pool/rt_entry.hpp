#pragma once

#include <memory>
#include "rt_desc.hpp"


struct gpuRT_Entry {
    std::unique_ptr<gpuTexture> tex;
    uint64_t    uid = 0;
    gpuRT_Desc   desc;
    uint64_t    last_used_frame = 0;
    bool        in_use = false;
};

