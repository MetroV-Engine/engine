#pragma once

/**
 * @file
 * @brief The Transform a body had before the last physics step.
 */

#include "Engine/Common/Math/Vector.hpp"

namespace Engine::Component {
    /**
     * @brief Component: where a body was at the start of the last physics
     *        step, kept for drawing between two steps (Physics::interpolated).
     *
     * System::InterpolationSystem writes it at the start of every step, and
     * adds it to every body (an entity with a RigidBody) that has none: the
     * game does not add it. Not reflected, so not saved with a level nor
     * shown in the editor. After moving a body by hand (a teleport), call
     * Physics::rememberTransform() on it, or it is drawn sliding there for
     * one step.
     */
    struct PreviousTransform {
        /** @brief Position at the start of the last step, in m. */
        Math::Vector2f position;

        /** @brief Rotation at the start of the last step, in radians. */
        float rotation = 0.f;
    };
}
