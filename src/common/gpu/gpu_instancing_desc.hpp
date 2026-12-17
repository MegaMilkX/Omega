#pragma once

#include <algorithm>
#include <vector>

#include "gpu/vertex_format.hpp"
#include "gpu/gpu_buffer.hpp"
#include "gpu/intermediate_renderable_context.hpp"
#include "gpu/mesh/mesh_view.hpp"


class gpuInstancingDesc {
public:
    struct AttribDesc {
        VFMT::GUID guid;
        const gpuBuffer* buffer;
        int stride;
        int offset;
    };

private:
    std::vector<AttribDesc> attribs;
    int instance_count = 0;

    mutable gpuMeshVtxDesc vtx_desc;
    mutable gpuMeshView view;
    mutable bool is_view_dirty = true;

    void updateView() const {
        std::map<const gpuBuffer*, int> buf_map;
        std::vector<GLuint> buffers;

        vtx_desc.streams.clear();
        for (int i = 0; i < attribs.size(); ++i) {
            auto& a = attribs[i];
            auto it = buf_map.find(a.buffer);
            if (it == buf_map.end()) {
                it = buf_map.insert(std::make_pair(a.buffer, int(buffers.size()))).first;
                buffers.push_back(a.buffer->getId());
            }
            vtx_desc.attrib(it->second, a.guid, a.stride, a.offset, 1);
        }

        view = { 0 };
        view.base_vertex = 0;
        view.count = instance_count;
        view.first = 0;
        view.format = &vtx_desc;
        for (int i = 0; i < buffers.size(); ++i) {
            view.streams[i].buf = buffers[i];
            view.streams[i].offset = 0;
        }
        //view.index_type = TODO

        is_view_dirty = false;
    }

    int findAttribDesc(VFMT::GUID guid) const {
        if (attribs.empty()) {
            return -1;
        }

        for (int i = 0; i < attribs.size(); ++i) {
            if (attribs[i].guid == guid) {
                return i;
            }
        }
        return -1;
    }

public:
    gpuInstancingDesc() = default;
    gpuInstancingDesc(const gpuInstancingDesc&) = delete;
    gpuInstancingDesc(gpuInstancingDesc&&) noexcept = default;
    gpuInstancingDesc& operator=(const gpuInstancingDesc&) = delete;
    gpuInstancingDesc& operator=(gpuInstancingDesc&&) noexcept = default;
    virtual ~gpuInstancingDesc() {}

    void setInstanceCount(int count) {
        instance_count = count;
    }
    int getInstanceCount() const {
        return instance_count;
    }

    const gpuMeshView* getView() const {
        if (is_view_dirty) {
            updateView();
        }
        return &view;
    }

    void setInstanceAttribArray(VFMT::GUID attrib_guid, const gpuBuffer* buffer, int stride = 0, int offset = 0) {
        is_view_dirty = true;
        int found_idx = findAttribDesc(attrib_guid);
        if(found_idx == -1) {
            AttribDesc desc;
            desc.guid = attrib_guid;
            desc.buffer = buffer;
            desc.stride = stride;
            desc.offset = offset;
            attribs.push_back(desc);
            std::sort(attribs.begin(), attribs.end(), [](const AttribDesc& a, const AttribDesc& b) -> bool {
                return a.guid < b.guid;
            });
        } else {
            AttribDesc& desc = attribs[found_idx];
            desc.guid = attrib_guid;
            desc.buffer = buffer;
            desc.stride = stride;
            desc.offset = offset;
        }
    }

    int getLocalInstanceAttribId(VFMT::GUID attrib_guid) const {
        int id = findAttribDesc(attrib_guid);
        return id;
    }
    const AttribDesc& getLocalInstanceAttribDesc(int id) const {
        return attribs[id];
    }

    virtual void collectPermutations(gpuPermutations& p) const {}
    virtual void apply(GPU_INTERMEDIATE_PASS_DESC& ctx) const {}
};

