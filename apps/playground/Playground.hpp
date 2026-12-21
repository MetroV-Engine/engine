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
#include "Components/CameraFollow.hpp"
#include "Components/JumpCounter.hpp"
#include "Components/PlayerController.hpp"
#include "Components/Screen.hpp"
#include "Rendering/DrawSystems/ScreenDraws.hpp"
#include "Systems/AnimationSystem/AnimationSystem.hpp"
#include "Systems/CameraFollowSystem/CameraFollowSystem.hpp"
#include "Systems/JumpCounterSystem/JumpCounterSystem.hpp"
#include "Systems/PauseSystems/PauseSystems.hpp"
#include "Systems/PlayerSystem/PlayerSystem.hpp"

#include "Engine/Engine.hpp"
#include "Events/Jumped.hpp"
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

// No service of its own: PlayerSystem reads the engine's Input service. It adds the Jumped queue (PlayerSystem sends,
// JumpCounterSystem reads). When the host draws, it sets up the host's RenderService; it never creates a renderer.
inline void install(metrov::Engine &engine)
{
    engine.addEvents<Jumped>();
    if (engine.services().has<metrov::RenderService>())
        setUpRendering(engine.services().get<metrov::RenderService>());
}

}

E_GAME(playground, playground::install)
