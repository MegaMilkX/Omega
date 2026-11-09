#include "gpu/gpu_render_target.hpp"

#include "gpu/gpu.hpp"
#include "gpu/gpu_pipeline.hpp"


gpuRenderTarget::~gpuRenderTarget() {

}

static bool initTexture(gpuPipeline::RenderChannel* pipe_ch, gpuRenderTarget::TextureLayer* rt_layer, gpuRT_Pool& pool, const gfxm::ivec2& sz, int ibuf) {
    if (pipe_ch->depth == 1) {
        rt_layer->textures[ibuf] = pool.acquire(
            pipe_ch->name.c_str(),
            gpuTextureType::Tex2d,
            sz.x, sz.y,
            pipe_ch->format,
            1, 1, 1
        );
    } else if (pipe_ch->depth > 1) {
        rt_layer->textures[ibuf] = pool.acquire(
            pipe_ch->name.c_str(),
            gpuTextureType::Array2d,
            sz.x, sz.y,
            pipe_ch->format,
            pipe_ch->depth, 1, 1
        );
    } else {
        LOG_ERR("Invalid target texture depth value: " << pipe_ch->depth);
        assert(false);
        return false;
    }
    return true;
}

void gpuRenderTarget::beginFrame() {
    rt_pool.beginFrame();
}

void gpuRenderTarget::endFrame() {
    rt_pool.trim();
}

gpuRenderTarget::TextureLayer* gpuRenderTarget::ensureChannel(const std::string& name, bool double_buffered) {
    auto it = channel_map.find(name);
    if (it == channel_map.end()) {
        int pipe_ch_idx = gpuGetPipeline()->getChannelIndex(name.c_str());
        if (pipe_ch_idx < 0) {
            LOG_ERR("ensureChannel: channel '" << name << "' is not defined in the pipeline");
            assert(false);
            return nullptr;
        }

        int rt_ch_idx = channels.size();
        pipe_channel_to_local[pipe_ch_idx] = rt_ch_idx;

        // meh
        if (pipe_ch_idx == gpuGetPipeline()->_getOutputTargetIdx()) {
            default_output_texture = rt_ch_idx;
        }

        it = channel_map.insert(std::make_pair(name, rt_ch_idx)).first;
        auto& pch = channels.emplace_back();
        pch.reset(new TextureLayer);
        TextureLayer& ch = *pch.get();
        ch.idx = rt_ch_idx;

        auto pipe_ch = gpuGetPipeline()->getChannel(pipe_ch_idx);
        ch.size = pipe_ch->size;
        
        auto sz = pipe_ch->size.resolve(width, height);
        initTexture(pipe_ch, &ch, rt_pool, sz, 0);
        LOG_DBG("ensureChannel: '" << name << "'");
    }
    
    TextureLayer* ch = channels[it->second].get();
    if (!ch->double_buffered && double_buffered) {
        int pipe_ch_idx = gpuGetPipeline()->getChannelIndex(name.c_str());
        auto pipe_ch = gpuGetPipeline()->getChannel(pipe_ch_idx);
        
        auto sz = ch->size.resolve(width, height);
        initTexture(pipe_ch, ch, rt_pool, sz, 1);
        ch->double_buffered = true;
        LOG_DBG("ensureChannel: '" << name << "': double");
    }

    return ch;
}
gpuRenderTarget::TextureLayer* gpuRenderTarget::getChannel(const std::string& name) {
    auto it = channel_map.find(name);
    if (it == channel_map.end()) {
        return nullptr;
    }
    return channels[it->second].get();
}
gpuRenderTarget::TextureLayer* gpuRenderTarget::getChannel(int i) {
    return channels[i].get();
}
gpuRenderTarget::TextureLayer* gpuRenderTarget::getChannelByPipeId(int i) {
    assert(i >= 0 && i < int(pipe_channel_to_local.size()));
    int lcl_idx = pipe_channel_to_local[i];
    if (lcl_idx < 0) {
        return nullptr;
    }
    return channels[lcl_idx].get();
}
const gpuRenderTarget::TextureLayer* gpuRenderTarget::getChannelByPipeId(int i) const {
    assert(i >= 0 && i < int(pipe_channel_to_local.size()));
    int lcl_idx = pipe_channel_to_local[i];
    if (lcl_idx < 0) {
        return nullptr;
    }
    return channels[lcl_idx].get();
}

void gpuRenderTarget::setDefaultOutput(const char* name, RT_OUTPUT output_mode) {
    output_name = name;
    default_output_mode = output_mode;

    // TODO: Old stuff, remove
    auto ch = getChannel(name);
    if (!ch) {
        LOG_WARN("'" << name << "': not found");
        return;
    }
    LOG_DBG("'" << name << "': " << ch->idx);
    default_output_texture = ch->idx;
}

gpuTexture2d* gpuRenderTarget::getTexture(const char* name, int buffer_idx) {
    auto ch = getChannel(name);
    if(!ch) return nullptr;
    if (buffer_idx == RT_BUFFER_LAST_WRITTEN) {
        return dynamic_cast<gpuTexture2d*>(ch->textures[ch->lwt]->tex.get());
    }
    return dynamic_cast<gpuTexture2d*>(ch->textures[buffer_idx]->tex.get());
}

void gpuRenderTarget::setSize(int width, int height) {
    if (this->width == width && this->height == height) {
        return;
    }
    this->width = width;
    this->height = height;
    for (int i = 0; i < channels.size(); ++i) {
        auto& layer = channels[i];
        auto sz = layer->size.resolve(width, height);

        // TODO: Anything other than a 2d texture will not be resized
        gpuRT_Entry* e0 = layer->textures[0].get();
        gpuRT_Entry* e1 = layer->textures[1].get();
        if (e0) {
            gpuTexture2d* t = dynamic_cast<gpuTexture2d*>(e0->tex.get());
            if(t) t->resize(sz.x, sz.y);
        }
        if (e1) {
            gpuTexture2d* t = dynamic_cast<gpuTexture2d*>(e1->tex.get());
            if(t) t->resize(sz.x, sz.y);
        }
    }
}

void gpuRenderTarget::setDebugRenderGeometryRange(int begin, int end) {
    dbg_geomRangeBegin = begin;
    dbg_geomRangeEnd = end;
}