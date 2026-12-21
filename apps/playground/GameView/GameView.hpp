/*
    Created on: 11/17/26
    Filename: GameView.hpp
    Description: The editor's Viewport for the game: input in, the rendered frame out as an image.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#pragma once

#include "Engine/Input/Input.hpp"
#include "Engine/Rendering/DrawPass.hpp"
#include "Engine/Rendering/RenderService.hpp"

#include "Renderer/IOffscreenRenderer.hpp"

#include "ECS/ECS.hpp"
#include "scene/PlayController/PlayController.hpp"
#include "scene/ViewportView.hpp"

#include <imgui.h>

#include <cstdint>
#include <functional>

// Called by the Viewport each editor frame, inside its window: Stopped shows a free view camera
// (WASD/arrows pan, wheel zooms, while hovered); Playing and Paused show the game's Camera entity.
// The world is drawn by a DrawPass of the game's draw systems, then the free camera overrides theirs.
// It is the game's source of input in the editor: while Playing with the Viewport focused, it gives ImGui's keys and
// mouse to the engine's Input service; otherwise Input is cleared, so typing in another panel never moves the game.
class GameView
{
public:
    // Everything passed in must outlive the view; render draws on renderer, pass draws the world.
    GameView(ECS::Registry &world, gfx::IOffscreenRenderer &renderer, metrov::RenderService &render, metrov::DrawPass &pass,
        metrov::Input &input, std::function<PlayState()> playState);

    // Returns where the world landed in the panel, for the editor's mouse tools.
    ViewportView operator()(ImDrawList *drawList, ImVec2 min, ImVec2 max);

private:
    void feedInput(PlayState state, ImVec2 origin) const;
    void navigate(float deltaSeconds);

    ECS::Registry &_world;
    gfx::IOffscreenRenderer &_renderer;
    metrov::RenderService &_render;
    metrov::DrawPass &_pass;
    metrov::Input &_input;
    std::function<PlayState()> _playState;
    gfx::Camera2D _viewCamera;
    PlayState _lastState = PlayState::Stopped;
};
