/*
    Created on: 12/20/26
    Filename: Screen.hpp
    Description: What the playground draws beyond the engine's components: the sky, the sun, the backend label.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "Engine/Components/Graphics2D.hpp"

namespace playground {

// A vertical gradient over the whole screen, under everything (SkyDraw).
struct Sky
{
    gfx::Color top{0, 0, 0, 255};
    gfx::Color bottom{0, 0, 0, 255};
};

// A disc at a fraction of the screen ({1, 0}: top right), so the sun stays in its corner whatever the window's
// size (SkyDraw, on the Background layer, before the engine's shapes).
struct ScreenCircle
{
    gfx::Vec2 fraction;
    float radius = 10.0f;
    gfx::Color color{255, 255, 255, 255};
};

// The renderer's backend name ("SDL3", "bgfx"), drawn at the entity's metrov::Transform, in screen space, over
// everything (HudDraw). Nothing without a font.
struct BackendLabel
{
    gfx::Color color{255, 255, 255, 255};
};

}

E_REFLECT(playground::Sky)
    E_FIELD(top, gfx::Color)
    E_FIELD(bottom, gfx::Color)
E_END

E_REFLECT(playground::ScreenCircle)
    E_FIELD(fraction, gfx::Vec2)
    E_FIELD(radius, float)
    E_FIELD(color, gfx::Color)
E_END

E_REFLECT(playground::BackendLabel)
    E_FIELD(color, gfx::Color)
E_END
