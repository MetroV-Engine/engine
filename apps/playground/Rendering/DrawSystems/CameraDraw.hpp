/*
    Created on: 12/18/26
    Filename: CameraDraw.hpp
    Description: Points the renderer's camera at the game's Camera entity.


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

#include "Renderer/RendererTypes.hpp"

#include "ECS/ECS.hpp"

#include <optional>
#include <string>

namespace playground {

// The camera of the first entity with a Transform and a Camera; none without such an entity.
std::optional<gfx::Camera2D> findCamera(ECS::Registry &world);

// Sets the camera found by findCamera(); leaves the renderer's camera as it is without one.
class CameraDraw final : public metrov::IDrawSystem
{
public:
    void draw(ECS::Registry &world, metrov::RenderService &render) override;
    std::string name() const override { return "playground::CameraDraw"; }
};

}

E_DRAW_SYSTEM(playground::CameraDraw)
