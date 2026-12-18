/*
    Created on: 11/17/26
    Filename: Transform.hpp
    Description: Where an entity is in the world: the point its shapes and sprite are placed from.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "Components/Layer.hpp"

namespace playground {

// Same shape as the engine physics Transform, so moving to the shared one is a rename.
struct Transform
{
    Vec2f position;
    float rotation = 0.0f;
};

}

E_REFLECT(playground::Transform)
    E_FIELD(position, playground::Vec2f)
    E_FIELD(rotation, float)
E_END
