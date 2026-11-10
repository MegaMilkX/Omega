#pragma once

#include "test_game.auto.hpp"

#include "game/game_base.hpp"

#include "gpu/gpu_pipeline.hpp"
#include "gpu/gpu_mesh.hpp"
#include "gpu/surface_mesh.hpp"
#include "gpu/gpu_material.hpp"
#include "gpu/gpu_renderable.hpp"

#include "assimp_load_scene.hpp"

#include "input/input.hpp"

#include "typeface/typeface.hpp"
#include "typeface/font.hpp"
#include "gpu/gpu_uniform_buffer.hpp"
#include "gpu/gpu_text.hpp"


#include "gpu/render/uniform.hpp"

#include "gpu/gpu.hpp"
#include "gpu/renderable/geometry.hpp"
#include "gpu/renderable/decal.hpp"
#include "gpu/default_instancing_desc.hpp"

#include "gui/gui.hpp"

#include "world/world.hpp"

#include "resource/resource.hpp"

#include "config.hpp"

#include "character/character.hpp"
#include "world/controller/fps_character_controller.hpp"
#include "controllers/marble_controller.hpp"
#include "world/actors/projectile.hpp"

#include "csg/csg.hpp"

#include "experimental/hl2/hl2_bsp.hpp"
#include "experimental/hl2/hl2_vtf.hpp"
#include "experimental/hl2/hl2_material.hpp"
#include "experimental/hl2/hl2_mdl.hpp"

#include "agents/fps_player_agent.hpp"
#include "agents/tps_player_agent.hpp"
#include "agents/free_cam_agent.hpp"

#include "resource_manager/resource_manager.hpp"


constexpr int TEST_INSTANCE_COUNT = 500;
[[cppi_class]];
class TestGameInstance : public IGameInstance {
    std::unique_ptr<IWorld> world;
    std::unique_ptr<IPlayer> primary_player;

    /*
    FpsPlayerAgent* fps_agent = nullptr;
    FpsSpectator* fps_spectator = nullptr;
    TpsPlayerAgent* tps_agent = nullptr;
    TpsSpectator* tps_spectator = nullptr;*/

    HSHARED<SkeletalModelInstance> garuda_instance;

    InputContext input_ctx = InputContext("TestGame");
    InputAction* inputC;
    InputAction* inputV;
    InputAction* inputZ;
    InputAction* inputToggleWireframe;
    InputAction* inputRecover;
    InputAction* inputSphereCast;
    InputRange* inputScroll;
    InputAction* inputFButtons[12];
    InputAction* inputNumButtons[9];

    //cameraState camState;
    //std::unique_ptr<Camera3d> cam;
    //std::unique_ptr<Camera3dThirdPerson> cam;
    //std::unique_ptr<playerControllerFps> playerFps;
    
    gpuSurfaceMesh surf_mesh;
    gpuSurfaceMesh mesh_sphere;
    gpuSurfaceMesh gpu_mesh_plane;

    gpuDefaultInstancingDesc   instancing_desc;
    gpuDefaultInstancingDesc::Instance instances[TEST_INSTANCE_COUNT];

    ResourceRef<gpuMaterial> material;
    ResourceRef<gpuMaterial> material2;
    ResourceRef<gpuMaterial> material3;
    ResourceRef<gpuMaterial> material_parallax;
    ResourceRef<gpuMaterial> material_modular;
    ResourceRef<gpuMaterial> material_new_decal;
    ResourceRef<gpuMaterial> material_color;
    ResourceRef<gpuMaterial> material_instancing;

    std::unique_ptr<gpuGeoRenderable> renderable;
    std::unique_ptr<gpuGeoRenderable> renderable2;
    std::unique_ptr<gpuGeoRenderable> renderable_parallax;
    std::unique_ptr<gpuGeoRenderable> renderable_new;
    std::unique_ptr<gpuDecalRenderable> renderable_new_decal;
    std::unique_ptr<gpuGeoRenderable> renderable_plane;
    std::unique_ptr<gpuGeoRenderable> renderable_sphere;

    //HL2Scene hl2bspmodel;

    // Decals
    scnDecal* test_dcl = 0;

    // Text
    std::shared_ptr<Font> font;
    std::shared_ptr<Font> font2;

    ResourceRef<AudioClip>      clip_whsh;

    Actor                       tps_camera_actor;
    std::unique_ptr<Actor>      chara_actor;
    std::unique_ptr<Actor>      chara_actor_2;
    HSHARED<Actor>              sword_actor;
    HSHARED<Actor>              redbull_actor;

    ProjectileActor*            projectile = nullptr;

    Actor                       demo_camera_actor;

    Actor                       fps_player_actor;

    Actor                       ball_actor;

    Actor                       ambient_snd_actor;

    std::unique_ptr<DoorActor> door_actor;
    actorAnimTest anim_test;
    actorUltimaWeapon ultima_weapon;
    actorJukebox jukebox;
    actorVfxTest vfx_test;

    // Dynamic bones
    float rope_terminal_velocity = 20.f;
    float rope_damping = 0.1f;
    float rope_rigidity = 1.f;
    float rope_bend_rigidity = 1.f;
    float rope_mass = .1;
    float rope_time_scale = 1.f;
    bool rope_reset = true;
    bool rope_is_sim_running = false;
    bool rope_step_once = false;

    IWorld* getWorld() { return world.get(); }

public:
    TYPE_ENABLE();

    void onInit(IEngineRuntime* rt) override;
    void onCleanup() override;

    void onUpdate(float dt) override;
    void onDraw(float dt) override;

    void onPlayerJoined(IPlayer* player) override;
    void onPlayerLeft(IPlayer* player) override;
};
