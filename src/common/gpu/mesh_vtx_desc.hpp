#pragma once

#include "gpu/vertex_format.hpp"
#include "log/log.hpp"


struct gpuMeshVtxAttrib {
    VFMT::GUID attrib_guid;
    uint32_t rel_offset;
};
struct gpuMeshVtxStream {
    std::vector<gpuMeshVtxAttrib> attribs;
    uint32_t divisor = 0; // instancing
    uint16_t stride = 0;
};
struct gpuMeshVtxDesc {
    // TODO: maybe key should be STREAM + DIVISOR, that way it would be simpler to split them into binding_indices
    std::unordered_map<uint64_t, gpuMeshVtxStream> streams;

    struct AttribInitializer {
        uint64_t stream;
        VFMT::GUID attrib_guid;
        int stride = 0;
        int offset = 0;
        int divisor = 0;
    };

    gpuMeshVtxDesc() {}
    gpuMeshVtxDesc(std::initializer_list<AttribInitializer> list) {
        for (auto i : list) {
            attrib(i);
        }
    }

    void attrib(uint64_t stream, VFMT::GUID attrib_guid, int stride = 0, int offset = 0, int divisor = 0) {
        attrib(AttribInitializer{ stream, attrib_guid, stride, offset, divisor });
    }
    void attrib(const AttribInitializer& in) {
        const auto stream = in.stream;
        const auto attrib_guid = in.attrib_guid;
              auto stride = in.stride;
        const auto offset = in.offset;
        const auto divisor = in.divisor;

        auto& s = streams[stream];
        if (s.stride != 0 && s.stride != stride) {
            LOG_ERR("Attribute stream stride mismatch: was: " << s.stride << ", new: " << stride);
            assert(false);
            return;
        }

        if (stride == 0) {
            if(s.stride == 0) {
                auto d = VFMT::getAttribDesc(attrib_guid);
                stride = d->elem_size * d->count;
            } else {
                stride = s.stride;
            }
        }
        s.stride = stride;

        s.divisor = divisor;

        auto& a = s.attribs.emplace_back();
        a.attrib_guid = attrib_guid;
        a.rel_offset = offset;
    }
};

