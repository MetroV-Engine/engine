/*
    Created on: 12/21/26
    Filename: PauseSystems.hpp
    Description: Escape opens the pause scene over the level; in it, Escape closes it and R restarts the level.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "ECS/Core/System/SystemCatalog.hpp"
#include "ECS/ECS.hpp"

#include <string>

namespace playground {

// The scene changes go through the engine's SceneRequests service: the stack changes after the frame's update.
// Without the service or the Input (the playground program, no Engine), these systems do nothing.

// In the level: Escape pushes the "pause" scene of the project. pause.json lets the level draw under it but
// not update (letsDrawThrough / letsUpdateThrough), so the level is frozen behind the menu.
class OpenPauseSystem : public ECS::ISystem
{
public:
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::OpenPauseSystem"; }
};

// In the pause scene: Escape pops it (the level runs again); R empties the stack and pushes a new "level".
// It consumes the keys it uses, so nothing under it sees them.
class PauseMenuSystem : public ECS::ISystem
{
public:
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::PauseMenuSystem"; }
};

}

// Found by name: the scene files list them in "systems".
E_SYSTEM(playground::OpenPauseSystem)
E_SYSTEM(playground::PauseMenuSystem)
