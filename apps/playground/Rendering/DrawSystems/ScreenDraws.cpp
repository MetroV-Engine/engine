/*
    Created on: 12/20/26
    Filename: ScreenDraws.cpp
    Description: The playground's own drawing: the sky and the sun first (SkyDraw), the backend label last (HudDraw).

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#include "ScreenDraws.hpp"

#include "Components/Screen.hpp"

#include "Engine/Components/Transform.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Renderer/IRenderer.hpp"

#include <array>
#include <cstdint>

namespace playground {

namespace {

gfx::Vertex vertex(const float x, const float y, const gfx::Color color)
{
    return gfx::Vertex{x, y, 0.0f, 0.0f, color.r, color.g, color.b, color.a};
}

} // namespace

void SkyDraw::draw(ECS::Registry &world, metrov::RenderService &render)
{
    gfx::IRenderer &renderer = render.renderer();
    const gfx::Vec2 viewport = render.viewport();
    for (auto [entity, sky] : world.view<Sky>()) {
        const std::array<gfx::Vertex, 4> quad{{vertex(0.0f, 0.0f, sky.top), vertex(viewport.x, 0.0f, sky.top),
            vertex(viewport.x, viewport.y, sky.bottom), vertex(0.0f, viewport.y, sky.bottom)}};
        const std::array<uint16_t, 6> indices{0, 1, 2, 0, 2, 3};
        renderer.drawMesh(gfx::MeshDraw{quad, indices, gfx::TextureHandle::Invalid, gfx::Layer::Background, gfx::Space::Screen});
    }
    for (auto [entity, circle] : world.view<ScreenCircle>()) {
        const gfx::Vec2 center{circle.fraction.x * viewport.x, circle.fraction.y * viewport.y};
        renderer.drawCircle({center, circle.radius, circle.color, 0, gfx::Layer::Background, gfx::Space::Screen});
    }
}

void HudDraw::draw(ECS::Registry &world, metrov::RenderService &render)
{
    if (render.font() == nullptr)
        return;
    gfx::IRenderer &renderer = render.renderer();
    for (auto [entity, transform, label] : world.view<metrov::Transform, BackendLabel>()) {
        gfx::TextDraw draw;
        draw.font = render.font();
        draw.text = renderer.backendName();
        draw.position = transform.position;
        draw.color = label.color;
        draw.layer = gfx::Layer::Foreground;
        draw.space = gfx::Space::Screen;
        renderer.drawText(draw);
    }
}

}
