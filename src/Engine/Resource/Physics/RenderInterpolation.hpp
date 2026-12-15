#pragma once

/**
 * @file
 * @brief Where the displayed frame stands between two physics steps.
 */

namespace Engine::Resource {
    /**
     * @brief Resource: how far the displayed frame is past the last physics
     *        step, as a share of a step, in [0, 1]. Written by the game loop
     *        after each frame's steps (Physics::runFrame(), from
     *        Physics::FixedStep::alpha()); read by
     *        Physics::interpolated() to draw each body between where it was
     *        before the last step and where it is now.
     *
     * 1, or no such resource: bodies are drawn where they are (no
     * interpolation), what a loop without FixedStep gets.
     */
    struct RenderInterpolation {
        float alpha = 1.f;
    };
}
