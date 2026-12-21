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

#include "Engine/Rendering/DrawSystems/CameraDraw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

namespace {

constexpr float PanSpeed = 700.0f; // world units per second at zoom 1
constexpr float ZoomStep = 1.12f;
constexpr float MinZoom = 0.2f;
constexpr float MaxZoom = 8.0f;

// ImGui's keys that the engine knows: ImGui names a letter by what it types, as the engine does.
struct KeyPair {
    ImGuiKey imgui;
    metrov::Key key;
};

constexpr std::array KeyMap{
    KeyPair{ImGuiKey_Space, metrov::Key::Space}, KeyPair{ImGuiKey_Enter, metrov::Key::Enter},
    KeyPair{ImGuiKey_KeypadEnter, metrov::Key::Enter}, KeyPair{ImGuiKey_Escape, metrov::Key::Escape},
    KeyPair{ImGuiKey_Tab, metrov::Key::Tab}, KeyPair{ImGuiKey_Backspace, metrov::Key::Backspace},
    KeyPair{ImGuiKey_Insert, metrov::Key::Insert}, KeyPair{ImGuiKey_Delete, metrov::Key::Delete},
    KeyPair{ImGuiKey_Home, metrov::Key::Home}, KeyPair{ImGuiKey_End, metrov::Key::End},
    KeyPair{ImGuiKey_PageUp, metrov::Key::PageUp}, KeyPair{ImGuiKey_PageDown, metrov::Key::PageDown},
    KeyPair{ImGuiKey_LeftArrow, metrov::Key::Left}, KeyPair{ImGuiKey_RightArrow, metrov::Key::Right},
    KeyPair{ImGuiKey_UpArrow, metrov::Key::Up}, KeyPair{ImGuiKey_DownArrow, metrov::Key::Down},
    KeyPair{ImGuiKey_LeftShift, metrov::Key::LeftShift}, KeyPair{ImGuiKey_RightShift, metrov::Key::RightShift},
    KeyPair{ImGuiKey_LeftCtrl, metrov::Key::LeftCtrl}, KeyPair{ImGuiKey_RightCtrl, metrov::Key::RightCtrl},
    KeyPair{ImGuiKey_LeftAlt, metrov::Key::LeftAlt}, KeyPair{ImGuiKey_RightAlt, metrov::Key::RightAlt},
};

// A, 0 and F1 open runs of keys in the same order in ImGui and in the engine.
metrov::Key offset(const metrov::Key first, const int index)
{
    return static_cast<metrov::Key>(static_cast<int>(first) + index);
}

void feedKey(metrov::Input &input, const ImGuiKey imgui, const metrov::Key key)
{
    if (ImGui::IsKeyPressed(imgui, false))
        input.apply(metrov::KeyInput{key, true});
    if (ImGui::IsKeyReleased(imgui))
        input.apply(metrov::KeyInput{key, false});
}

bool held(const ImGuiKey a, const ImGuiKey b)
{
    return ImGui::IsKeyDown(a) || ImGui::IsKeyDown(b);
}

} // namespace

GameView::GameView(ECS::Registry &world, gfx::IOffscreenRenderer &renderer, metrov::RenderService &render, metrov::DrawPass &pass,
    metrov::Input &input, std::function<PlayState()> playState)
    : _world(world), _renderer(renderer), _render(render), _pass(pass), _input(input), _playState(std::move(playState))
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
    feedInput(state, min);
    if (state == PlayState::Stopped)
        navigate(ImGui::GetIO().DeltaTime);

    // Stopped, or a game without a Camera entity: the free view camera overrides the draw systems' one.
    const std::optional<gfx::Camera2D> game = state == PlayState::Stopped ? std::nullopt : metrov::findCamera(_world);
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

void GameView::feedInput(const PlayState state, const ImVec2 origin) const
{
    // Typing in another panel must never move the game.
    if (state != PlayState::Playing || !ImGui::IsWindowFocused()) {
        _input.clear();
        return;
    }
    _input.beginFrame();
    for (int i = 0; i < 26; ++i)
        feedKey(_input, static_cast<ImGuiKey>(ImGuiKey_A + i), offset(metrov::Key::A, i));
    for (int i = 0; i < 10; ++i)
        feedKey(_input, static_cast<ImGuiKey>(ImGuiKey_0 + i), offset(metrov::Key::Num0, i));
    for (int i = 0; i < 12; ++i)
        feedKey(_input, static_cast<ImGuiKey>(ImGuiKey_F1 + i), offset(metrov::Key::F1, i));
    for (const KeyPair &pair : KeyMap)
        feedKey(_input, pair.imgui, pair.key);

    // ImGui's mouse buttons 0, 1, 2 are left, right, middle.
    constexpr std::array Buttons{metrov::MouseButton::Left, metrov::MouseButton::Right, metrov::MouseButton::Middle};
    for (int i = 0; i < static_cast<int>(Buttons.size()); ++i) {
        if (ImGui::IsMouseClicked(i))
            _input.apply(metrov::MouseButtonInput{Buttons[static_cast<std::size_t>(i)], true});
        if (ImGui::IsMouseReleased(i))
            _input.apply(metrov::MouseButtonInput{Buttons[static_cast<std::size_t>(i)], false});
    }
    // In pixels of the game's image, which the Viewport shows at 1:1.
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    _input.apply(metrov::MouseMoved{mouse.x - origin.x, mouse.y - origin.y});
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
