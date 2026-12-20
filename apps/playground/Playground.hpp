/*
    Created on: 12/18/26
    Filename: Playground.hpp
    Description: The playground game: its components, systems and draw systems, and how it prepares the Engine.


    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "Components/Animator.hpp"
#include "Components/Camera.hpp"
#include "Components/CircleShape.hpp"
#include "Components/GradientBackground.hpp"
#include "Components/HudText.hpp"
#include "Components/Layer.hpp"
#include "Components/PlayerController.hpp"
#include "Components/PolygonShape.hpp"
#include "Components/RectShape.hpp"
#include "Components/Sprite.hpp"
#include "Components/Transform.hpp"
#include "Rendering/DrawSystems/CameraDraw.hpp"
#include "Rendering/DrawSystems/WorldDraw.hpp"
#include "Systems/AnimationSystem/AnimationSystem.hpp"
#include "Systems/CameraFollowSystem/CameraFollowSystem.hpp"
#include "Systems/PlayerSystem/PlayerSystem.hpp"

#include "Engine/Engine.hpp"
#include "Engine/Game/GameCatalog.hpp"
#include "Engine/Rendering/RenderService.hpp"

#include "Renderer/Colors/Colors.hpp"

// Registered with E_GAME: the runtime finds it in the GameCatalog without naming it. The level is data
// (scenes/level.json); this file only makes the code the level names (components, systems, draw systems)
// part of the program. Compiled in by Playground.cpp (the playground_game OBJECT library).
namespace playground {

constexpr float FontPixelHeight = 24.0f;
constexpr gfx::Color Background = gfx::fromHex(0x181A20FF);

// The game's look on the host's RenderService: the HUD's font (DejaVuSans.ttf of its assets) and the clear colour.
// Returns false when the font cannot be loaded (logged; the HUD then has no text).
inline bool setUpRendering(metrov::RenderService &render)
{
    render.setClearColor(Background);
    return render.loadFont("DejaVuSans.ttf", FontPixelHeight);
}

// No service of its own: PlayerSystem creates its InputState resource (keyboard input becomes an engine service
// with #124). When the host draws, it sets up the host's RenderService; it never creates a renderer.
inline void install(metrov::Engine &engine)
{
    if (engine.services().has<metrov::RenderService>())
        setUpRendering(engine.services().get<metrov::RenderService>());
}

}

E_GAME(playground, playground::install)
