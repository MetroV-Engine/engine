/*
    Created on: 12/20/26
    Filename: ScreenDraws.hpp
    Description: The playground's own drawing: the sky and the sun first (SkyDraw), the backend label last (HudDraw).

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

// Listed before metrov::WorldDraw: the sky and the sun go under the Background shapes (the hills).
class SkyDraw final : public metrov::IDrawSystem
{
public:
    void draw(ECS::Registry &world, metrov::RenderService &render) override;
    std::string name() const override { return "playground::SkyDraw"; }
};

// Listed after metrov::WorldDraw: the label goes over the HUD bar.
class HudDraw final : public metrov::IDrawSystem
{
public:
    void draw(ECS::Registry &world, metrov::RenderService &render) override;
    std::string name() const override { return "playground::HudDraw"; }
};

}

E_DRAW_SYSTEM(playground::SkyDraw)
E_DRAW_SYSTEM(playground::HudDraw)
