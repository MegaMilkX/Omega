#pragma once

#include "assimp_load_scene.hpp"
#include "animation/animation.hpp"
#include "collision/phy.hpp"
#include "gpu/gpu.hpp"
#include "gpu/render/uniform.hpp"
#include "animation/animation_sample_buffer.hpp"
#include "animation/animation_sampler.hpp"
#include "world/world.hpp"

#include "animation/animator/animator_instance.hpp"
#include "animation/animator/anim_unit_fsm/anim_unit_fsm.hpp"
#include "animation/animator/anim_unit_blend_tree/anim_unit_blend_tree.hpp"
#include "animation/animator/anim_unit_single.hpp"

#include "util/static_block.hpp"

#include "animation/hitbox_sequence/hitbox_seq_sample_buffer.hpp"
#include "animation/hitbox_sequence/hitbox_sequence.hpp"

#include "animation/audio_sequence/audio_sequence.hpp"

#include "animation/animator/animator_instance.hpp"

#include "animation/model_sequence/model_sequence.hpp"

struct cameraState {
    gfxm::mat4 projection;
    gfxm::mat4 transform;
    gfxm::mat4 view;

    const gfxm::mat4& getProjection() { return projection; }
    const gfxm::mat4& getTransform() { return transform; }
    const gfxm::mat4& getView() { return view; }
};

