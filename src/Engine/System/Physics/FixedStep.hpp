#pragma once

/**
 * @file
 * @brief The step the physics runs at, and the accumulator of a game loop
 *        that keeps to it whatever the frame rate. No ECS here: any loop
 *        (a game, the editor's play mode) can use it.
 */

#include <algorithm>

namespace Engine::Physics {
    /**
     * @brief The step the physics is tuned for, in s: 1/60. Call
     *        SystemManager::update with it, a fixed step: jump heights,
     *        resting speeds and the stability of springs depend on it.
     *        FixedStep turns the frames of a game loop into such steps.
     */
    inline constexpr double Step = 1.0 / 60.0;

    /**
     * @brief Longest frame the physics catches up on, in s: 0.25 (15 steps
     *        of 1/60 s). A longer frame (a hitch, a breakpoint, a window
     *        being dragged) counts as 0.25 s: the game slows down for it.
     *        Catching up all of it would take more steps than one frame can
     *        run, making the next frame longer still, and so on (the spiral
     *        of death).
     */
    inline constexpr double MaxFrame = 0.25;

    /**
     * @brief The accumulator of a fixed-step game loop (G. Fiedler, "Fix
     *        Your Timestep!"): turns the durations of displayed frames,
     *        whatever they are, into whole steps of one fixed duration.
     *
     * The physics always advances by the same step, so it gives the same
     * jump height, and the same run bit for bit, at 30, 60, 144 or 240 Hz,
     * or with a varying frame rate. What is left of a frame (less than a
     * step) waits for the next one; alpha() tells how far the display is
     * into the next step, to draw the bodies between their last two states
     * (Physics::interpolated(), Resource::RenderInterpolation).
     *
     * @code
     * Physics::FixedStep clock;
     * while (running) {
     *     Physics::runFrame(world, systems, clock, frameSeconds);  // 0, 1 or more steps
     *     draw(world);  // each body at Physics::interpolated(world, entity)
     * }
     * @endcode
     */
    class FixedStep {
    public:
        /** @param step The fixed step, in s, > 0. @param maxFrame Longest frame counted, in s. */
        explicit constexpr FixedStep(double step = Step, double maxFrame = MaxFrame) noexcept : _step(step), _maxFrame(maxFrame) {}

        /**
         * @brief Adds a frame of `frameSeconds` (capped at maxFrame; nothing
         *        if negative or NaN), times `timeScale` (slow motion under 1),
         *        and returns how many steps are due now.
         */
        [[nodiscard]] int advance(double frameSeconds, double timeScale = 1.0) noexcept {
            const double frame = frameSeconds > 0.0 ? std::min(frameSeconds, _maxFrame) : 0.0;
            _accumulated += timeScale > 0.0 ? frame * timeScale : 0.0;
            // A step is due a hair before the time adds up to it: in doubles, 1 440 frames of 1/144 s
            // make 10 s minus 2e-15 s, and would give 599 steps instead of 600.
            constexpr double Rounding = 1e-9;  // of a step: 17 ps
            int steps = 0;
            while (_accumulated >= _step * (1.0 - Rounding)) {
                _accumulated -= _step;
                ++steps;
            }
            return steps;
        }

        /** @brief How far the display is into the next step, in [0, 1): time accumulated over the step. */
        [[nodiscard]] double alpha() const noexcept { return std::max(0.0, _accumulated / _step); }

        /** @brief The fixed step, in s. */
        [[nodiscard]] constexpr double step() const noexcept { return _step; }

        /** @brief Drops the time accumulated (a new game, a level loaded). */
        void reset() noexcept { _accumulated = 0.0; }

    private:
        double _step;
        double _maxFrame;
        double _accumulated = 0.0;
    };
}
