/*
    Created on: 12/20/26
    Filename: CameraFollow.hpp
    Description: The camera follows an entity, found by its name, along x.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "ECS/Reflection/Reflection.hpp"

#include <string>

namespace playground {

// On the camera's entity (with a metrov::Camera): CameraFollowSystem copies the target's x into its Transform.
struct CameraFollow
{
    std::string target;   // name of the entity followed; empty: the camera stays put
};

}

E_REFLECT(playground::CameraFollow)
    E_FIELD(target, std::string)
E_END
