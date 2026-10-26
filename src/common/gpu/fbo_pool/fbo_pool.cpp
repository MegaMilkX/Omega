#include "fbo_pool.hpp"

static gpuFBO_AttachmentKey makeAttachmentKey(const gpuFBO_AttachmentRef& a) {
    gpuFBO_AttachmentKey k;   // defaults == canonical "unused"
    memset(&k, 0, sizeof(gpuFBO_AttachmentKey));

    if (a.tex_entry) {
        k.tex_uid = a.tex_entry->uid;
        k.level   = a.level;
        k.layer   = a.layer;
    }
    return k;
}
static gpuFBO_Key makeKey(const gpuFBO_Desc& desc) {
    gpuFBO_Key k;

    k.depth = makeAttachmentKey(desc.depth);
    for (int i = 0; i < gpuFBO_MAX_COLOR_ATTACHMENTS; ++i) {
        k.color[i] = makeAttachmentKey(desc.color[i]);
    }
    return k;
}


static void attachColor(gpuFrameBuffer* fbo, int attachment_index, const gpuFBO_AttachmentRef& a) {
    const gpuRT_Entry& t = *a.tex_entry;
    if (t.desc.type == gpuTextureType::Tex2d) {
        fbo->addColorTarget(attachment_index, "TODO:?", dynamic_cast<gpuTexture2d*>(t.tex.get()));
    } else if(t.desc.type == gpuTextureType::Array2d) {
        fbo->addColorTarget(attachment_index, "TODO:?", dynamic_cast<gpuArrayTexture2d*>(t.tex.get()), a.layer);
    } else {
        LOG_ERR("Unsupported color attachment type: " << int(t.desc.type));
        assert(false);
    }
}
static void attachDepth(gpuFrameBuffer* fbo, const gpuFBO_AttachmentRef& a) {
    const gpuRT_Entry& t = *a.tex_entry;
    if (t.desc.type == gpuTextureType::Tex2d) {
        fbo->addDepthTarget(dynamic_cast<gpuTexture2d*>(t.tex.get()));
    } else if(t.desc.type == gpuTextureType::Array2d) {
        fbo->addDepthTarget(dynamic_cast<gpuArrayTexture2d*>(t.tex.get()), a.layer);
    } else {
        LOG_ERR("Unsupported depth attachment type: " << int(t.desc.type));
        assert(false);
    }
}
std::unique_ptr<gpuFBO_Entry> gpuFBO_Pool::createEntry(const gpuFBO_Key& k, const gpuFBO_Desc& desc) {    
    auto f = std::make_unique<gpuFBO_Entry>();
    f->key = k;
    f->fbo.reset(new gpuFrameBuffer);

    LOG_DBG("### Creating an FBO: " << gpuFBO_KeyHash()(k));
    for (int i = 0; i < gpuFBO_MAX_COLOR_ATTACHMENTS; ++i) {
        if (!desc.color[i].tex_entry) {
            continue;
        }
        LOG_DBG(std::format("\t{}: {}", i, desc.color[i].tex_entry->desc.dbg_name));
    }
    if (desc.depth.tex_entry) {
        LOG_DBG(std::format("\tDEPTH: {}", desc.depth.tex_entry->desc.dbg_name));
    }
    LOG_DBG("### ===============:")

    int w = -1, h = -1;
    auto noteSize = [&](const gpuFBO_AttachmentRef& a) {
        const int tw = a.tex_entry->desc.w;
        const int th = a.tex_entry->desc.h;
        const int aw = std::max(1, a.tex_entry->desc.w >> a.level);
        const int ah = std::max(1, a.tex_entry->desc.h >> a.level);
        if (w < 0) {
            w = aw;
            h = ah;
        } else if(w != aw || h != ah) {
            LOG_ERR(std::format("FBO attachment size mismatch, expected [{}, {}], got [{}, {}]", w, h, tw, th));
            assert(w == aw && h == ah && "FBO attachment size mismatch");
        }
    };

    // depth / depth-stencil
    if (desc.depth.tex_entry) {
        attachDepth(f->fbo.get(), desc.depth);
        noteSize(desc.depth);
    }

    // color
    GLenum draw_bufs[gpuFBO_MAX_COLOR_ATTACHMENTS];
    int draw_buf_count = 0;
    for (int i = 0; i < gpuFBO_MAX_COLOR_ATTACHMENTS; ++i) {
        if (desc.color[i].tex_entry) {
            attachColor(f->fbo.get(), i, desc.color[i]);
            noteSize(desc.color[i]);
            draw_bufs[i] = GL_COLOR_ATTACHMENT0 + i;
            draw_buf_count = i + 1;
        } else {
            draw_bufs[i] = GL_NONE;
        }
    }

    f->width = std::max(w, 0);
    f->height = std::max(h, 0);
/*
#ifndef NDEBUG
    const GLenum status = glCheckNamedFramebufferStatus(f->name, GL_DRAW_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "FboCache: incomplete framebuffer (status 0x%x)\n", status);
        assert(false && "incomplete framebuffer");
    }
#endif*/
    return f;
}

template<typename F>
void forEachUid(const gpuFBO_Key& k, F&& fn) {
    if (k.depth.tex_uid) {
        fn(k.depth.tex_uid);
    }
    for (const auto& c : k.color) {
        if (c.tex_uid) {
            fn(c.tex_uid);
        }
    }
}
void gpuFBO_Pool::linkTextures(gpuFBO_Entry* f) {
    forEachUid(f->key, [&](uint64_t uid) {
        auto& v = texuid_to_fbos[uid];
        if (std::find(v.begin(), v.end(), f) == v.end()) v.push_back(f);
    });
}
void gpuFBO_Pool::unlinkTextures(gpuFBO_Entry* f) {
    forEachUid(f->key, [&](uint64_t uid) {
        auto it = texuid_to_fbos.find(uid);
        if (it == texuid_to_fbos.end()) {
            return;
        }
        auto& v = it->second;
        v.erase(std::remove(v.begin(), v.end(), f), v.end());
        if (v.empty()) {
            texuid_to_fbos.erase(it);
        }
    });
}
void gpuFBO_Pool::destroyFbo(gpuFBO_Entry* f) {
    LOG_DBG("### Deleting an FBO: " << gpuFBO_KeyHash()(f->key));
    unlinkTextures(f);
    storage.erase(f->key);
    stats.fbo_count = storage.size();
}


void gpuFBO_Pool::trim(uint32_t max_idle_frames) {
    std::vector<gpuFBO_Entry*> victims;
    for (auto& kv : storage) {
        if (frame - kv.second->last_used_frame > max_idle_frames) {
            victims.push_back(kv.second.get());
        }
    }
    for (gpuFBO_Entry* f : victims) {
        destroyFbo(f);
        ++stats.evicted_by_trim;
    }
}

void gpuFBO_Pool::clear() {
    storage.clear();
    texuid_to_fbos.clear();
    stats.fbo_count = 0;
}

gpuFrameBuffer* gpuFBO_Pool::acquire(const gpuFBO_Desc& desc) {
    const gpuFBO_Key key = makeKey(desc);

    auto it = storage.find(key);
    if (it != storage.end()) {
        it->second->last_used_frame = frame;
        ++stats.hits;
        return it->second->fbo.get();
    }

    ++stats.misses;
    std::unique_ptr<gpuFBO_Entry> fbo = createEntry(key, desc);
    gpuFBO_Entry* raw = fbo.get();
    raw->last_used_frame = frame;
    linkTextures(raw);
    storage.emplace(key, std::move(fbo));
    ++stats.created_total;
    stats.fbo_count = storage.size();
    return raw->fbo.get();
}

void gpuFBO_Pool::onTextureDestroyed(uint64_t uid) {    
    auto it = texuid_to_fbos.find(uid);
    if (it == texuid_to_fbos.end()) {
        return;
    }

    const std::vector<gpuFBO_Entry*> victims = it->second;   // copy: destroyFbo mutates by_tex_
    for (gpuFBO_Entry* f : victims) {
        destroyFbo(f);
        ++stats.evicted_by_texture;
    }
}

void gpuFBO_Pool::logStats() const {
    LOG_DBG("\n=== FBO Pool Stats ===" <<
        "\n\tfbo_count: " << stats.fbo_count <<
        "\n\tcreated_total: " << stats.created_total <<
        "\n\thits: " << stats.hits <<
        "\n\tmisses: " << stats.misses <<
        "\n\tevicted_by_texture: " << stats.evicted_by_texture <<
        "\n\tevicted_by_trim: " << stats.evicted_by_trim <<
        "\n======================"
    );
}