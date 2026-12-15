#pragma once

/**
 * @file
 * @brief The single entry point of the physics: every system, in its order.
 */

#include "ECS/ECS.hpp"
#include "Engine/Resource/Physics/RenderInterpolation.hpp"
#include "Engine/System/Physics/Buoyancy/BuoyancySystem.hpp"
#include "Engine/System/Physics/Character/CharacterControllerSystem.hpp"
#include "Engine/System/Physics/Collision/CollisionResponseSystem.hpp"
#include "Engine/System/Physics/Collision/CollisionSystem.hpp"
#include "Engine/System/Physics/Collision/ContinuousCollisionSystem.hpp"
#include "Engine/System/Physics/Drag/DragSystem.hpp"
#include "Engine/System/Physics/FixedStep.hpp"
#include "Engine/System/Physics/Friction/FrictionSystem.hpp"
#include "Engine/System/Physics/Gravity/GravitySystem.hpp"
#include "Engine/System/Physics/Integration/IntegrationSystem.hpp"
#include "Engine/System/Physics/Interpolation/InterpolationSystem.hpp"
#include "Engine/System/Physics/Radial/RadialFieldSystem.hpp"
#include "Engine/System/Physics/Spring/SpringSystem.hpp"

namespace Engine::Physics {
    /**
     * @brief Registers every physics system in the order the physics needs:
     *
     * 0. InterpolationSystem: where each body starts the step
     *    (PreviousTransform), to draw it between two steps;
     * 1. forces: GravitySystem, SpringSystem, RadialFieldSystem, DragSystem,
     *    BuoyancySystem (they only add to RigidBody::force and torque);
     * 2. CharacterControllerSystem, after the forces it compensates;
     * 3. FrictionSystem, after every other force (static friction holds
     *    against all of them) and after the controller (whose grip it sees);
     * 4. IntegrationSystem: forces into velocities, velocities into motion;
     * 5. ContinuousCollisionSystem: a fast body stops where its motion first
     *    meets the scenery, instead of crossing it;
     * 6. CollisionSystem, where the bodies ended up;
     * 7. CollisionResponseSystem: separation, bounces, impact friction, and
     *    the SurfaceContacts the next step's friction and characters read.
     *
     * SystemManager runs systems in the order they were added: add the
     * game's systems that write inputs and forces (CharacterInput, a
     * RigidBody's force) before calling this, and those that read the
     * results (cameras, gameplay reading Contacts) after. Call it once per
     * SystemManager. Each system sets the resources it needs
     * (GravitySettings, CollisionSettings, Contacts) when they are not
     * there yet: set your own before to change them.
     */
    inline void install(ECS::Registry& world, ECS::SystemManager& systems) {
        systems.addSystem<System::InterpolationSystem>(world);
        systems.addSystem<System::GravitySystem>(world);
        systems.addSystem<System::SpringSystem>(world);
        systems.addSystem<System::RadialFieldSystem>(world);
        systems.addSystem<System::DragSystem>(world);
        systems.addSystem<System::BuoyancySystem>(world);
        systems.addSystem<System::CharacterControllerSystem>(world);
        systems.addSystem<System::FrictionSystem>(world);
        systems.addSystem<System::IntegrationSystem>(world);
        systems.addSystem<System::ContinuousCollisionSystem>(world);
        systems.addSystem<System::CollisionSystem>(world);
        systems.addSystem<System::CollisionResponseSystem>(world);
    }

    /**
     * @brief One displayed frame of a game loop: runs the steps of Step the
     *        frame of `frameSeconds` holds (FixedStep::advance: 0, 1 or more,
     *        at most MaxFrame of them), then sets the world's
     *        RenderInterpolation to how far the display is into the next
     *        step, for Physics::interpolated(). Returns how many steps ran.
     *
     * The game's own per-step logic belongs in systems of `systems`, so it
     * runs once per step too, not once per frame. A loop that does more
     * around each step calls clock.advance() and steps by hand instead.
     */
    inline int runFrame(ECS::Registry& world, ECS::SystemManager& systems, FixedStep& clock, double frameSeconds, double timeScale = 1.0) {
        const int steps = clock.advance(frameSeconds, timeScale);
        for (int i = 0; i < steps; ++i) {
            systems.update(world, clock.step());
        }
        world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{static_cast<float>(clock.alpha())});
        return steps;
    }
}
