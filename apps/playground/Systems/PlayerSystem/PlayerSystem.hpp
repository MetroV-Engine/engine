/*
    Created on: 11/17/26
    Filename: PlayerSystem.hpp
    Description: Walks and hops every entity with a PlayerController, from the engine's Input service.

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

class PlayerSystem : public ECS::ISystem
{
public:
    // Reads the engine's Input service: A / D or the arrows walk, Space hops.
    // Without the service (a host that gives no input), nothing is held.
    // Sends a Jumped event when a player leaves the ground, if the Events<Jumped> queue exists.
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::PlayerSystem"; }
};

}

// Found by name: the scene file lists it in "systems".
E_SYSTEM(playground::PlayerSystem)
