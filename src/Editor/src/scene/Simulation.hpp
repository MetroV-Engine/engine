/*
    Created on: 30/03/2026
    Filename: Simulation.hpp
    Description: ${DESCRIPTION}

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

// What the editor runs in play mode. The PlayController calls begin() on
// Play, update() for each fixed step while playing (0, 1 or more per frame),
// then interpolate() once per frame, and end() on Stop.
//
// For an ECS world (EcsSimulation), update() calls SystemManager::update(world,
// dt), begin() saves the world and end() restores it, so that what happens in
// play mode never changes the edited level.
class Simulation
{
public:
    virtual ~Simulation() = default;

    // Saves the edited state and prepares the game.
    virtual void begin() = 0;
    // Advances the game by one step of dt seconds (PlayController::StepDuration).
    virtual void update(double dt) = 0;
    // After a frame's steps: how far the display is into the next step, in
    // [0, 1], to draw what moves between its last two steps. Nothing by default.
    virtual void interpolate(double alpha) { static_cast<void>(alpha); }
    // Stops the game and restores the edited state.
    virtual void end() = 0;
};
