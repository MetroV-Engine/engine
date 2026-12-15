#pragma once

/**
 * @file
 * @brief Keeps where each body starts the step, to draw it between two
 *        steps; and where to draw it.
 */

#include <string>

#include "ECS/ECS.hpp"
#include "Engine/Common/Math/Scalar.hpp"
#include "Engine/Component/Physics/PreviousTransform.hpp"
#include "Engine/Component/Physics/RigidBody.hpp"
#include "Engine/Component/Transform.hpp"
#include "Engine/Resource/Physics/RenderInterpolation.hpp"

namespace Engine::System {
    /**
     * @brief Copies every body's Transform into its PreviousTransform, adding
     *        one to the bodies (entities with a RigidBody) that have none.
     *
     * The first system of Physics::install: what the step starts from, so a
     * renderer can draw each body between it and where the step leaves it
     * (Physics::interpolated). A game system registered before install that
     * moves a Transform itself (rather than a velocity) moves it before this
     * copy: drawn there at once, not slid there.
     */
    class InterpolationSystem : public ECS::ISystem {
        public:
            void update(ECS::Registry& world, double) override {
                for (auto [entity, transform, previous] : world.view<Component::Transform, Component::PreviousTransform>()) {
                    previous = {transform.position, transform.rotation};
                }
                for (auto [entity, transform, body] : world.view<Component::Transform, Component::RigidBody>()) {
                    if (!world.hasComponents<Component::PreviousTransform>(entity)) {
                        // Deferred by SystemManager until this system returns: the view is not disturbed.
                        world.addComponent(entity, Component::PreviousTransform{transform.position, transform.rotation});
                    }
                }
            }

            const std::string name() const override { return "InterpolationSystem"; }
    };
}

namespace Engine::Physics {
    /**
     * @brief Where to draw an entity with a Transform this frame: between its
     *        PreviousTransform and its Transform, at the world's
     *        RenderInterpolation::alpha. Its Transform when it has no
     *        PreviousTransform, or the world no RenderInterpolation.
     *
     * The drawing lags the physics by up to one step (1/60 s): the price of
     * motion as smooth as the display, whatever its rate. The rotation turns
     * the short way.
     */
    [[nodiscard]] inline Component::Transform interpolated(const ECS::Registry& world, ECS::Entity entity) {
        Component::Transform drawn = world.getComponent<Component::Transform>(entity);
        if (!world.hasResource<Resource::RenderInterpolation>() || !world.hasComponents<Component::PreviousTransform>(entity)) {
            return drawn;
        }
        const float alpha = world.getResource<Resource::RenderInterpolation>().alpha;
        if (alpha >= 1.f) {
            return drawn;  // exactly where it is, not where before + (now - before) rounds to
        }
        const Component::PreviousTransform& before = world.getComponent<Component::PreviousTransform>(entity);
        drawn.position = before.position + (drawn.position - before.position) * alpha;
        drawn.rotation = before.rotation + Math::wrapAngle(drawn.rotation - before.rotation) * alpha;
        return drawn;
    }

    /**
     * @brief After moving a body by hand between two steps (a teleport): its
     *        PreviousTransform becomes its Transform, so it is drawn there at
     *        once rather than sliding there during one step.
     */
    inline void rememberTransform(ECS::Registry& world, ECS::Entity entity) {
        const Component::Transform& transform = world.getComponent<Component::Transform>(entity);
        const Component::PreviousTransform now{transform.position, transform.rotation};
        if (world.hasComponents<Component::PreviousTransform>(entity)) {
            world.getComponent<Component::PreviousTransform>(entity) = now;
        } else {
            world.addComponent(entity, Component::PreviousTransform{now});
        }
    }
}
