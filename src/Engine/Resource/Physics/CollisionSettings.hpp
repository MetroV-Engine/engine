#pragma once

/**
 * @file
 * @brief Settings of the collision response, as an ECS resource.
 */

namespace Engine::Resource {
    /**
     * @brief Resource read by CollisionResponseSystem and
     *        ContinuousCollisionSystem. They set a default one in init() when
     *        none was set.
     */
    struct CollisionSettings {
        /**
         * @brief Closing speed under which an impact does not bounce, in
         *        m/s, >= 0 (Physic::bounceImpulse's restingSpeed).
         *
         * A body resting on the ground falls into it by g * dt every step
         * (0.16 m/s at 60 Hz under 9.81 m/s²); bouncing that back would make
         * it hop on the spot forever. 0.5 m/s is three times that, and only
         * cancels bounces lower than 1.3 cm. Raise it with a stronger
         * gravity or a longer step.
         */
        float restingSpeed = 0.5f;

        /**
         * @brief How far a body may move in one step, as a share of its
         *        Collider::innerRadius(), before ContinuousCollisionSystem
         *        sweeps its motion: 0.5, Box2D's safety factor.
         *
         * Slower, a body sinks at most half its inner radius into what it
         * meets: its middle stays out, and the response pushes it back out on
         * the side it came from. Faster, it could cross a thin platform in
         * one step (tunneling), so its motion is swept. 0 sweeps every moving
         * body; infinity none (continuous collision off).
         */
        float continuousFraction = 0.5f;
    };
}
