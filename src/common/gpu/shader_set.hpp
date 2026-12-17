#pragma once

#include <vector>
#include <unordered_map>
#include <memory>
#include <string>
#include "resource_manager/resource.hpp"
#include "resource_manager/loadable.hpp"
#include "resource_manager/resource_ref.hpp"
#include "resource_manager/resource_manager.hpp"
#include "gpu/types.hpp"
#include "shader_key.hpp"
#include "ppp/ppp.hpp"


struct gpuCompiledShader {
    SHADER_TYPE type;
    uint32_t id; // GLuint
    gpuCompiledShader(SHADER_TYPE type);
    ~gpuCompiledShader();
    bool compile(const char* prefix, int32_t prefix_len, const char* source, int32_t len);
};

struct gpuCompiledShaderSet {
    std::vector<std::unique_ptr<gpuCompiledShader>> shaders;
};

struct GPU_INTERMEDIATE_PASS_DESC;
class gpuShaderSet;
void gpuCompileShaderSet(GPU_INTERMEDIATE_PASS_DESC& pdesc, gpuShaderSet* shaders, const gpuPermutations& perm);

class gpuShaderSet
: public Resource
, public ILoadable
{
    std::string dbg_name;

    struct SEGMENT {
        SHADER_TYPE type = SHADER_UNKNOWN;
        std::string raw;
        int first_line = 0;
        int version = 0;
    };
    std::vector<SEGMENT> segments;

    int permute_bitlen = 0;
    std::map<std::string, ppp::permute_slot> permute_slots;

    std::unordered_map<uint64_t, std::unique_ptr<gpuCompiledShaderSet>> compiled_sets;

    bool _loadSplitSegments(const char* name, const char* source, size_t len);
public:
    gpuShaderSet() = default;
    gpuShaderSet(const gpuShaderSet& other) = delete;
    gpuShaderSet& operator=(const gpuShaderSet&) = delete;

    const gpuCompiledShaderSet* getCompiled(const gpuPermutations& p);
    const std::string& dbgGetName() const { return dbg_name; }

    DEFINE_EXTENSIONS(e_glsl);
    bool load(byte_reader& reader);
};

int gpuDbgGetTotalCompiledShaders();


