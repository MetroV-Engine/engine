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

// Registered with E_GAME: the runtime finds it in the GameCatalog without naming it. The level is data
// (scenes/level.json); this file only makes the code the level names (components, systems, draw systems)
// part of the program. Compiled in by Playground.cpp (the playground_game OBJECT library).
namespace playground {

// Nothing to add yet: PlayerSystem creates its InputState resource, and the host gives the RenderService
// (a game never creates a renderer). Keyboard input becomes an engine service with #124.
inline void install(Engine &)
{
}

}

E_GAME(playground, playground::install)
