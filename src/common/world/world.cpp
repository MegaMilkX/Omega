#include "world.hpp"



extern float G_TIMING_TEST;
void RuntimeWorld::update(float dt) {
    IWorld::beginFrame();

    dirty_sys.update();

    anim_sys.update(dt);
    soundscape.update(dt);

    for (auto& pc : player_controllers) {
        pc->onUpdateController(dt);
    }

    controller_sys.beginFrame();

    _processMessages();
    updateWorldControllers(dt);

    actor_sys.update(dt);
    controller_sys.updateControllers(EXEC_PRIORITY_FIRST, EXEC_PRIORITY_PRE_COLLISION, dt);

    tick_sys.update(dt);

    // TODO: Only update collision transforms
    // Updating all for now
    /*for (auto a : actors) {
    a->updateNodeTransform();
    }*/

    // Update collider transforms from scene graph
    for (int i = 0; i < collision_world->dirtyTransformCount(); ++i) {
        phyRigidBody* c = (phyRigidBody*)collision_world->getDirtyTransformArray()[i];
        auto type = c->user_data.type;
        if (type == COLLIDER_USER_NODE) {
            ActorNode* node = (ActorNode*)c->user_data.user_ptr;
            c->setPosition(node->getWorldTranslation());
            c->setRotation(node->getWorldRotation());
        } else if (type == COLLIDER_USER_ACTOR) {
            Actor* actor = (Actor*)c->user_data.user_ptr;
            c->setPosition(actor->getTranslation());
            c->setRotation(actor->getRotation());
        }
    }
    //collision_world->clearDirtyTransformArray();

    //const float COLLISION_STEP = 1.0f / 165.f;
    //const float COLLISION_STEP = .015f;
    //collision_world->update(dt, COLLISION_STEP, 1);
    collision_world->update_variableDt(dt);

    // Update transforms based on collision response
    for (int i = 0; i < collision_world->dirtyTransformCount(); ++i) {
        const phyRigidBody* c = collision_world->getDirtyTransformArray()[i];
        if (c->getFlags() & COLLIDER_NO_RESPONSE) {
            continue;
        }
        auto type = c->user_data.type;
        if (type == COLLIDER_USER_NODE) {
            ActorNode* node = (ActorNode*)c->user_data.user_ptr;
            const gfxm::vec3& pos = c->getPosition();
            const gfxm::quat& rot = c->getRotation();
            Handle<TransformNode> parent = node->getTransformHandle()->getParent();
            if (parent) {
                gfxm::mat4 world = gfxm::translate(gfxm::mat4(1.f), pos) * gfxm::to_mat4(rot);
                gfxm::mat4 local = gfxm::inverse(parent->getWorldTransform()) * world;
                node->setTranslation(local[3]);
                node->setRotation(gfxm::to_quat(gfxm::to_orient_mat3(local)));
            } else {
                node->setTranslation(pos);
                node->setRotation(rot);
            }
            // TODO: Decide how to handle child nodes
        } else if(type == COLLIDER_USER_ACTOR) {
            Actor* actor = (Actor*)c->user_data.user_ptr;
            const gfxm::vec3& pos = c->getPosition();
            const gfxm::quat& rot = c->getRotation();
            actor->setTranslation(pos);
            actor->setRotation(rot);
        }
    }

    // TODO: Update visual/audio nodes
    // Updating everything for now
    /*for (auto a : actors) {
    a->updateNodeTransform();
    }*/

    //collision_world->debugDraw();

    timer timer_TEST;
    timer_TEST.start();
    particle_sim->update(dt);
    G_TIMING_TEST = timer_TEST.stop();

    controller_sys.updateControllers(EXEC_PRIORITY_PRE_COLLISION + 1, EXEC_PRIORITY_LAST, dt);

    for (auto& s : spectators) {
        s->onUpdateSpectator(dt);
    }

    vis_sys.updateProxies();

    renderScene->update(dt); // supposedly updating transforms, skin, effects
}