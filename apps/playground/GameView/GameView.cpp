/*
    Created on: 11/17/26
    Filename: GameView.cpp
    Description: The editor's Viewport for the game: input in, the rendered frame out as an image.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

#include "GameView.hpp"

#include "Rendering/ViewMapping/ViewMapping.hpp"

#include "Input/InputMapping/InputMapping.hpp"
#include "Input/InputState.hpp"
#include "Rendering/DrawSystems/CameraDraw.hpp"
#include "Rendering/DrawSystems/WorldDraw.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace {

constexpr float PanSpeed = 700.0f; // world units per second at zoom 1
constexpr float ZoomStep = 1.12f;
constexpr float MinZoom = 0.2f;
constexpr float MaxZoom = 8.0f;

bool held(const ImGuiKey a, const ImGuiKey b)
{
    return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b);
}

} // namespace

GameView::GameView(ECS::Registry &world, gfx::IOffscreenRenderer &renderer, RenderService &render,
    std::function<PlayState()> playState)
    : _world(world), _renderer(renderer), _render(render),
      _pass({"playground::CameraDraw", "playground::WorldDraw"}), _playState(std::move(playState))
{
    // Where the playground's play mode starts: 240 above the bull's hooves.
    _viewCamera.center = gfx::Vec2{120.0f, 360.0f};
}

ViewportView GameView::operator()(ImDrawList *drawList, const ImVec2 min, const ImVec2 max)
{
    const long width = std::lround(max.x - min.x);
    const long height = std::lround(max.y - min.y);
    if (width < 1 || height < 1)
        return {};
    const gfx::Vec2 size{static_cast<float>(width), static_cast<float>(height)};
    if (size.x != _render.viewport().x || size.y != _render.viewport().y)
        _render.resize(static_cast<uint32_t>(width), static_cast<uint32_t>(height));

    const PlayState state = _playState();
    // Play pressed on the toolbar focuses the toolbar: the game would not hear the keys until a click here.
    if (state == PlayState::Playing && _lastState != PlayState::Playing)
        ImGui::SetWindowFocus();
    _lastState = state;
    feedInput(state);
    if (state == PlayState::Stopped)
        navigate(ImGui::GetIO().DeltaTime);

    // Stopped, or a game without a Camera entity: the free view camera overrides the draw systems' one.
    const std::optional<gfx::Camera2D> game = state == PlayState::Stopped ? std::nullopt : playground::findCamera(_world);
    const gfx::Camera2D camera = game.value_or(_viewCamera);
    _renderer.beginFrame(_render.clearColor());
    _pass.draw(_world, _render);
    if (!game)
        _renderer.setCamera(camera);
    _renderer.endFrame();

    drawList->AddImage(static_cast<ImTextureID>(_renderer.outputTexture()), min, max);

    const ViewMapping mapping = viewMapping(camera, gfx::Vec2{min.x, min.y}, size);
    return ViewportView{ImVec2(mapping.origin.x, mapping.origin.y), mapping.scale};
}

void GameView::feedInput(const PlayState state) const
{
    if (!_world.hasResource<InputState>())
        return;
    // Typing in another panel must never move the game.
    const bool active = state == PlayState::Playing && ImGui::IsWindowFocused();
    _world.getResource<InputState>() = inputFromKeys(active, held(ImGuiKey_A, ImGuiKey_LeftArrow),
        held(ImGuiKey_D, ImGuiKey_RightArrow), ImGui::IsKeyPressed(ImGuiKey_Space, false));
}

void GameView::navigate(const float deltaSeconds)
{
    if (!ImGui::IsWindowHovered())
        return;
    const float step = PanSpeed * deltaSeconds / _viewCamera.zoom; // constant speed on screen
    if (held(ImGuiKey_A, ImGuiKey_LeftArrow))
        _viewCamera.center.x -= step;
    if (held(ImGuiKey_D, ImGuiKey_RightArrow))
        _viewCamera.center.x += step;
    if (held(ImGuiKey_W, ImGuiKey_UpArrow))
        _viewCamera.center.y -= step;
    if (held(ImGuiKey_S, ImGuiKey_DownArrow))
        _viewCamera.center.y += step;

    const float wheel = ImGui::GetIO().MouseWheel;
    if (wheel != 0.0f)
        _viewCamera.zoom = std::clamp(_viewCamera.zoom * (wheel > 0.0f ? ZoomStep : 1.0f / ZoomStep), MinZoom, MaxZoom);
}
