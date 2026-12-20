#pragma once

/**
 * @file
 * @brief The engine's 2D components and the draw systems that draw them.
 *
 * Included by DataScene.cpp, which every program that loads a scene file
 * links: their registrations (E_REFLECT, E_DRAW_SYSTEM) are then compiled
 * in, so a scene file finds them by name ("metrov::Transform",
 * "metrov::WorldDraw"...) without the game including anything.
 */
#include "Engine/Components/Camera.hpp"
#include "Engine/Components/Graphics2D.hpp"
#include "Engine/Components/Shapes.hpp"
#include "Engine/Components/Sprite.hpp"
#include "Engine/Components/Text.hpp"
#include "Engine/Components/Transform.hpp"
#include "Engine/Rendering/DrawSystems/CameraDraw.hpp"
#include "Engine/Rendering/DrawSystems/WorldDraw.hpp"
