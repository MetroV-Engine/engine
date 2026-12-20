/*
    Created on: 11/17/26
    Filename: WorldDraw.hpp
    Description: Draws every visible entity of the world through the RenderService.


    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "Engine/Rendering/DrawSystemCatalog.hpp"
#include "Engine/Rendering/IDrawSystem.hpp"

#include "ECS/ECS.hpp"

#include <string>

namespace playground {

// The gradient sky, then the shapes and sprites layer by layer, then the HUD text (left out without a font).
class WorldDraw final : public metrov::IDrawSystem
{
public:
    void draw(ECS::Registry &world, metrov::RenderService &render) override;
    std::string name() const override { return "playground::WorldDraw"; }
};

}

E_DRAW_SYSTEM(playground::WorldDraw)
