/*
    Created on: 11/17/26
    Filename: PlayerSystem.hpp
    Description: Walks and hops every entity with a PlayerController, from the InputState resource.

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
    // Creates the InputState resource when the world has none, so a host can fill it before the first update.
    void init(ECS::Registry &world) override;
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::PlayerSystem"; }
};

}

// Found by name: the scene file lists it in "systems".
E_SYSTEM(playground::PlayerSystem)
