/*
    Created on: 12/18/26
    Filename: CameraDraw.cpp
    Description: Points the renderer's camera at the game's Camera entity.


    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#include "CameraDraw.hpp"

#include "Components/Camera.hpp"
#include "Components/Transform.hpp"

#include "Engine/Rendering/RenderService.hpp"

namespace playground {

std::optional<gfx::Camera2D> findCamera(ECS::Registry &world)
{
    for (auto [entity, transform, camera] : world.view<Transform, Camera>())
        return gfx::Camera2D{gfx::Vec2{transform.position.x, transform.position.y}, camera.zoom};
    return std::nullopt;
}

void CameraDraw::draw(ECS::Registry &world, metrov::RenderService &render)
{
    if (const std::optional<gfx::Camera2D> camera = findCamera(world))
        render.renderer().setCamera(*camera);
}

}
