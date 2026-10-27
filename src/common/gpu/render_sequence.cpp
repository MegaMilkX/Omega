#include "render_sequence.hpp"
#include <set>
#include "gpu/gpu.hpp"
#include "gpu/skinning/skinning_compute.hpp"


void gpuRenderSequence::init(
    const std::string& dbg_name,
    std::initializer_list<std::string> pass_list,
    std::initializer_list<std::pair<std::string, std::string>> overrides
) {
    this->dbg_name = dbg_name;
    this->overrides = std::map<std::string, std::string>(overrides.begin(), overrides.end());

    passes.clear();
    auto pipeline = gpuGetPipeline();
    for (auto pass_name : pass_list) {
        pipe_pass_id_t id = pipeline->getPassId(pass_name.c_str());
        if (id < 0) {
            continue;
        }
        gpuPass* pass = pipeline->getPass(id);
        if (pass->hasAnyFlags(PASS_FLAG_DISABLED)) {
            continue;
        }
        passes.push_back(gpuPassInstance{ pass });
    }
}

