#include "shader_set.hpp"

#include "log/log.hpp"
#include "filesystem/filesystem.hpp"
#include "gpu/shader_preprocessor.hpp"
#include "platform/gl/glextutil.h"
#include "util/timer.hpp"
#include "gpu/intermediate_renderable_context.hpp"
#include "gpu/ppp/ppp.hpp"
#include "gpu/ppp/default_includer.hpp"


void gpuCompileShaderSet(GPU_INTERMEDIATE_PASS_DESC& pdesc, gpuShaderSet* shaders, const gpuPermutations& perm) {
    if(!shaders) return;
    auto compiled_set = shaders->getCompiled(perm);
    for (int l = 0; l < compiled_set->shaders.size(); ++l) {
        auto compiled_shader = compiled_set->shaders[l].get();
        pdesc.shaders.push_back(compiled_shader);
    }
}

GLenum gpuShaderTypeToGLenum(SHADER_TYPE type) {
    switch (type) {
    case SHADER_VERTEX: return GL_VERTEX_SHADER;
    case SHADER_FRAGMENT: return GL_FRAGMENT_SHADER;
    case SHADER_GEOMETRY: return GL_GEOMETRY_SHADER;
    }
    return 0;
}

gpuCompiledShader::gpuCompiledShader(SHADER_TYPE type)
: type(type) {
    id = glCreateShader(gpuShaderTypeToGLenum(type));
}
gpuCompiledShader::~gpuCompiledShader() {
    glDeleteShader(id);
}
bool gpuCompiledShader::compile(const char* prefix, int32_t prefix_len, const char* source, int32_t len) {
    if(prefix) {
        const char* strings[2] = {
            prefix, source
        };
        int lengths[2] = {
            prefix_len, len
        };
        glShaderSource(id, 2, strings, lengths);
    } else {
        glShaderSource(id, 1, &source, &len);
    }

    glCompileShader(id);
    GLint res = GL_FALSE;
    int infoLogLen;
    glGetShaderiv(id, GL_COMPILE_STATUS, &res);
    glGetShaderiv(id, GL_INFO_LOG_LENGTH, &infoLogLen);
    if(infoLogLen > 1)
    {
        std::vector<char> errMsg(infoLogLen + 1);
        glGetShaderInfoLog(id, infoLogLen, NULL, &errMsg[0]);
        LOG_ERR("GLSL compile:\n" << &errMsg[0]);
    }
    if(res == GL_FALSE) {
        LOG_ERR("Dump:\n" << std::string(source, source + len));
        return false;
    }
    return true;
}

static int total_shaders_compiled = 0;
const gpuCompiledShaderSet* gpuShaderSet::getCompiled(const gpuPermutations& perms) {
    uint64_t key = 0;
    for (auto& kv : permute_slots) {
        const auto& name = kv.first;
        auto it = perms.perms.find(name);
        if (it == perms.perms.end()) {
            continue;
        }
        const auto& slot = kv.second;
        uint64_t value = it->second;
        uint64_t mask = (1 << slot.bitlen) - 1;
        key |= (value & mask) << slot.bit;
    }

    auto it = compiled_sets.find(key);
    if (it != compiled_sets.end()) {
        return it->second.get();
    }
    
    gpuCompiledShaderSet* new_set = new gpuCompiledShaderSet;
    it = compiled_sets.insert(std::make_pair(key, std::unique_ptr<gpuCompiledShaderSet>(new_set))).first;
    
    new_set->shaders.resize(segments.size());
    for (int i = 0; i < segments.size(); ++i) {
        const SEGMENT& seg = segments[i];
        auto& shader = new_set->shaders[i];
        shader.reset(new gpuCompiledShader(seg.type));
        
        std::string prefix;
        if(seg.version) {
            prefix = MKSTR("#version " << seg.version << "\n");
        }
        for (auto& kv : permute_slots) {
            const auto& name = kv.first;
            const auto& slot = kv.second;
            for (auto& en : slot.enumerators) {
                // TODO: enumerators always present, or shaders break
                // Have to come up with smth for automatic enum names.
                // GPU_AlphaMode -> ALPHA_MODE
                prefix += std::format("#define {} {}\n", en.first, en.second);
            }
            auto it = perms.perms.find(name);
            if (it == perms.perms.end()) {
                continue;
            }
            uint64_t value = it->second;
            if (slot.bitlen == 1 && value == 0) {
                continue;
            }
            prefix += std::format("#define {} {}\n", name, value);
        }

        LOG("Compiling " << gpuShaderTypeToString(seg.type) << " shader with prefix:\n" << (prefix.empty() ? "[none]" : prefix));
        timer timer_;
        timer_.start();
        if (!shader->compile(prefix.c_str(), prefix.size(), seg.raw.c_str(), seg.raw.size())) {
            LOG_ERR("Failed to compile: " << dbgGetName());
            continue;
        }
        LOG_DBG("Compiled in " << timer_.stop() * 1000.f << "ms");
        ++total_shaders_compiled;
    }
    return it->second.get();
}

bool gpuShaderSet::_loadSplitSegments(const char* name, const char* source, size_t len) {    
    struct TOKEN {
        const char* at;
        int len;

        operator bool() const {
            return len > 0;
        }
        bool operator==(const char* other) const {
            return strncmp(at, other, len) == 0;
        }
        std::string toString() const {
            return std::string(at, at + len);
        }
    };

    int nline = 0;

    auto nextLine = [source, len, &nline](int line_start, int &i)->void {
        for (;; ++i) {
            if (i >= len || source[i] == '\n') {
                ++nline;
                break;
            }
        }
    };

    auto eatWhitespace = [source, len](int &at)->bool {
        int begin = at;
        while (at < len && isspace(source[at]) && source[at] != '\n') {
            ++at;
            continue;
        }
        return begin < at;
    };

    auto eatIdentifier = [source, len](int &at)->TOKEN {
        int begin = at;
        const char* tok = source + at;
        
        if (!isalpha(source[at])) {
            return TOKEN{ tok, 0 };
        }
        ++at;

        while (at < len && isalnum(source[at])) {
            ++at;
            continue;
        }
        return TOKEN{ tok, at - begin };
    };
    auto eatVersionInt = [source, len](int &at, int& result)->bool {
        int begin = at;
        while (at < len && isdigit(source[at])) {
            ++at;
            continue;
        }
        result = 0;
        int base = 1;
        for (int i = 0; i < at - begin; ++i) {
            char c = source[at - 1 - i];
            int n = c - '0';
            result += n * base;
            base *= 10;
        }
        return begin < at;
    };

    SEGMENT part = { SHADER_UNKNOWN, "", 0, 0 };
    size_t part_begin = 0;

    auto commitPart = [this, source, &part, &part_begin](int at) {
        part.raw += std::string(source + part_begin, source + at);
        if (part.type != SHADER_UNKNOWN) {
            segments.push_back(part);
        }
    };
    auto appendPart = [source, &part, &part_begin](int at) {
        part.raw += std::string(source + part_begin, source + at);
    };    

    int i = 0;
    for (; i < len; ++i) {
        int line_start = i;

        eatWhitespace(i);
        if (source[i] == '#') {
            int part_end = i;
            ++i;
            eatWhitespace(i);
            TOKEN tok = eatIdentifier(i);
            if (tok == "vertex") {
                commitPart(part_end);
                part.type = SHADER_VERTEX;
                part.version = 0;
                part.raw.clear();
                nextLine(line_start, i);
                part_begin = i;
                part.first_line = nline;
            } else if (tok == "fragment") {
                commitPart(part_end);
                part.type = SHADER_FRAGMENT;
                part.version = 0;
                part.raw.clear();
                nextLine(line_start, i);
                part_begin = i;
                part.first_line = nline;
            } else if (tok == "geometry") {
                commitPart(part_end);
                part.type = SHADER_GEOMETRY;
                part.version = 0;
                part.raw.clear();
                nextLine(line_start, i);
                part_begin = i;
                part.first_line = nline;
            } else if (tok == "skip") {
                commitPart(part_end);
                part.type = SHADER_UNKNOWN;
                part.version = 0;
                part.raw.clear();
                nextLine(line_start, i);
                part_begin = i;
                part.first_line = nline;
            } else {
                nextLine(line_start, i);
            }
            continue;
        }

        nextLine(line_start, i);
    }
    commitPart(len);

    // ================================
    permute_slots.clear();
    permute_bitlen = 0;

    ppp::default_includer incl;
    incl.include_dirs = {
        "./core/shaders",
        "./shaders"
    };
    ppp::pp_config conf{};
    conf.includer = &incl;
    conf.log_cb = [](ppp::log_t t, const std::string& msg) {
        switch (t) {
        case ppp::log_t::msg: LOG(msg); return;
        case ppp::log_t::warn: LOG_WARN(msg); return;
        case ppp::log_t::err: LOG_ERR(msg); return;
        }
    };

    for (int i = 0; i < segments.size(); ++i) {
        SEGMENT& seg = segments[i];

        ppp::pp_result result;
        if (!ppp::preprocess(conf, name, seg.raw.data(), seg.raw.size(), result)) {
            LOG_ERR("Failed to preprocess shader segment");
            return false;
        }
        seg.raw = std::move(result.text);
        seg.version = result.version;

        if (permute_bitlen + result.permute_bitlen > 64) {
            LOG_ERR("gpuShaderSet permutation bit length exceeds 64");
            return false;
        }
        for (auto& kv : result.permute_slots) {
            const auto& name = kv.first;
            const auto& perm = kv.second;

            auto it = permute_slots.find(name);
            if (it != permute_slots.end()) {
                auto& eperm = it->second;
                if (eperm.bitlen != perm.bitlen) {
                    LOG_ERR("gpuShaderSet permutation slot '" << name << "' bitlen mismatch between segments");
                    // TODO: use largest?
                }
                continue;
            }
            auto gperm = perm;
            gperm.bit = permute_bitlen;
            permute_bitlen += gperm.bitlen;
            permute_slots[name] = gperm;
        }
    }

    return true;
}

bool gpuShaderSet::load(byte_reader& reader) {
    auto view = reader.try_slurp();
    if (!view) {
        return false;
    }

    dbg_name = reader.filename_hint();
    return _loadSplitSegments(reader.filename_hint().c_str(), (const char*)view.data, view.size);
}


int gpuDbgGetTotalCompiledShaders() {
    return total_shaders_compiled;
}