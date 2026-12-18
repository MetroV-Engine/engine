/*
    Created on: 11/17/26
    Filename: AnimationSystem.hpp
    Description: Picks the bull's clip from its controller and advances its frames into its Sprite.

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

class AnimationSystem : public ECS::ISystem
{
public:
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::AnimationSystem"; }
};

}

// Found by name: the scene file lists it in "systems".
E_SYSTEM(playground::AnimationSystem)
