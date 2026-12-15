/*
    Created on: 30/03/2026
    Filename: PlayController.hpp
    Description: ${DESCRIPTION}

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "scene/Simulation.hpp"

#include "Engine/System/Physics/FixedStep.hpp"

#include <cstdint>
#include <functional>

enum class PlayState
{
    Stopped, // Editing: the simulation does not run
    Playing,
    Paused,
};

// Play / Pause / Stop / Step controls of the editor. It runs a Simulation from
// the editor's frame loop, with a time scale, and keeps the play time.
//
// The game always advances by whole steps of StepDuration, whatever the
// frame rate (Engine::Physics::FixedStep): each frame runs the steps its
// duration holds, the rest waits for the next frame, and the simulation is
// told how far the display is into the next step (Simulation::interpolate).
// So the game plays the same, a jump reaches the same height, at 30 or 240 Hz.
//
//   Stopped --play--> Playing <--play/pause--> Paused
//      ^                 |                       |
//      +------stop-------+---------stop----------+
//
// A failure of the simulation (exception) is logged and pauses the game,
// so a gameplay bug never closes the editor.
class PlayController
{
public:
    // Duration of one step (Engine::Physics::Step), and the longest frame
    // counted (Engine::Physics::MaxFrame): a frame after a hitch counts as
    // 0.25 s, 15 steps at most, so the game slows down instead of freezing.
    static constexpr double StepDuration = Engine::Physics::Step;
    static constexpr double MaxFrameDuration = Engine::Physics::MaxFrame;

    explicit PlayController(Simulation &simulation) : _simulation(simulation) {}

    // Starts the game, or resumes it when paused.
    void play();
    void pause();
    // Ends the game and restores the edited state. No effect when stopped.
    void stop();
    // Advances one step and pauses (starts the game paused if stopped).
    void step();

    // Call once per frame with the real frame duration: runs the steps it
    // holds (times the time scale).
    void update(double frameDuration);

    PlayState getState() const { return _state; }
    bool isStopped() const { return _state == PlayState::Stopped; }
    // Seconds of game time since Play (scaled, without the paused time): steps run times StepDuration.
    double getPlayTime() const { return _playTime; }
    // Frames played since Play (update() while playing, and step()).
    std::uint64_t getFrameCount() const { return _frames; }
    // Steps run since Play.
    std::uint64_t getStepCount() const { return _steps; }
    // How far the display is into the next step, in [0, 1) (what interpolate() got).
    double getInterpolation() const { return _clock.alpha(); }
    double getTimeScale() const { return _timeScale; }
    // Clamped to [0.05, 10].
    void setTimeScale(double scale);

    void setOnStateChanged(std::function<void(PlayState)> callback) { _onStateChanged = std::move(callback); }

    static const char *stateName(PlayState state);

private:
    Simulation &_simulation;
    PlayState _state = PlayState::Stopped;
    double _playTime = 0.0;
    std::uint64_t _frames = 0;
    std::uint64_t _steps = 0;
    Engine::Physics::FixedStep _clock{StepDuration, MaxFrameDuration};
    double _timeScale = 1.0;
    std::function<void(PlayState)> _onStateChanged;

    void setState(PlayState state);
    // Runs one step; returns false (and pauses) if it failed.
    bool advance();
};
