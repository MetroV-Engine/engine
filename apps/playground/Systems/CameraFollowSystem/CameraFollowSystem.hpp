/*
    Created on: 11/17/26
    Filename: CameraFollowSystem.hpp
    Description: Keeps each Camera on the x of the entity it follows.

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

class CameraFollowSystem : public ECS::ISystem
{
public:
    void update(ECS::Registry &world, double dt) override;
    const std::string name() const override { return "playground::CameraFollowSystem"; }
};

}

// Found by name: the scene file lists it in "systems".
E_SYSTEM(playground::CameraFollowSystem)
