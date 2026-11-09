#pragma once

#include "handle/hshared.hpp"
#include "gpu/types.hpp"
#include "gpu/texture/texture2d.hpp"
#include "gpu/gpu_framebuffer.hpp"
#include "gpu/rt_pool/rt_pool.hpp"


constexpr int RT_BUFFER_LAST_WRITTEN = -1;


class gpuPipeline;
class gpuRenderSequence;
// TODO: Rename to gpuRenderResources or smth?
// TODO: Maybe gpuRenderFrame?
class gpuRenderTarget {
    friend gpuPipeline;

    gpuRT_Pool rt_pool;

    int width = 800;
    int height = 600;
public:
    struct TextureLayer {
        gpuRT_Handle textures[2];
        int idx = 0;
        int lwt = 0; // Used to get the last written to texture for debug and stuff, dynamically updated during rendering
        gpu_channel_size size;
        bool double_buffered = false;

        TextureLayer() {}
        TextureLayer(TextureLayer&& other) noexcept {
            textures[0] = std::move(other.textures[0]);
            textures[1] = std::move(other.textures[1]);
            idx = other.idx;
            lwt = other.lwt;
            size = other.size;
            double_buffered = other.double_buffered;
        }
    };
    std::string output_name = "";
    int default_output_texture = 0;
    RT_OUTPUT default_output_mode = RT_OUTPUT_RGB;
    gpuTexture* depth_texture = 0;
    //std::vector<TextureLayer> layers;
    //std::vector<std::unique_ptr<gpuFrameBuffer>> framebuffers;

    std::vector<std::unique_ptr<TextureLayer>> channels;
    std::map<std::string, int> channel_map;
    std::vector<int> pipe_channel_to_local;

    int dbg_geomRangeBegin = 0;
    int dbg_geomRangeEnd = INT_MAX;
    bool dbg_drawWireframe = false;

    gpuRenderTarget() {}

    gpuRenderTarget(int width, int height)
        : //sequence(seq),
        width(width),
        height(height)
    {}

    ~gpuRenderTarget();

    void beginFrame();
    void endFrame();

    gpuRT_Pool* getRTPool() { return &rt_pool; }

    TextureLayer* ensureChannel(const std::string& name, bool double_buffered);
    TextureLayer* getChannel(const std::string& name);
    TextureLayer* getChannel(int i);
    TextureLayer* getChannelByPipeId(int i);
    const TextureLayer* getChannelByPipeId(int i) const;

    void setDefaultOutput(const char* name, RT_OUTPUT output_mode = RT_OUTPUT_RGB);

    gpuTexture2d* getTexture(const char* name, int buffer_idx = RT_BUFFER_LAST_WRITTEN);

    void setSize(int width, int height);

    int getWidth() const { return width; }
    int getHeight() const { return height; }

    void setDebugRenderGeometryRange(int begin, int end);
};
