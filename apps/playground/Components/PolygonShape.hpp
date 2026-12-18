/*
    Created on: 11/17/26
    Filename: PolygonShape.hpp
    Description: A filled polygon whose points are relative to the Transform.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "Components/Layer.hpp"

#include <vector>

namespace playground {

struct PolygonShape
{
    std::vector<Vec2f> points;
    Rgba color;
    DrawLayer layer = DrawLayer::Background;
};

}

E_REFLECT(playground::PolygonShape)
    E_FIELD(points, std::vector<playground::Vec2f>)
    E_FIELD(color, playground::Rgba)
    E_FIELD(layer, playground::DrawLayer)
E_END
