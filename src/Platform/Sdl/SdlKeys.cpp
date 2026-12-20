#include "Platform/Sdl/SdlKeys.hpp"

#include <SDL3/SDL.h>

namespace metrov {
    Key keyFromSdl(int keycode, int scancode) {
        // A letter by what it types; SDL3 gives letters as lowercase keycodes.
        if (keycode >= static_cast<int>(SDLK_A) && keycode <= static_cast<int>(SDLK_Z))
            return static_cast<Key>(static_cast<int>(Key::A) + (keycode - static_cast<int>(SDLK_A)));
        // A letter's place that types no latin letter on this layout (a Cyrillic one): unknown to the engine.
        if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
            return Key::Unknown;
        if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)   // SDL puts 0 after 9
            return static_cast<Key>(static_cast<int>(Key::Num1) + (scancode - SDL_SCANCODE_1));
        if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12)
            return static_cast<Key>(static_cast<int>(Key::F1) + (scancode - SDL_SCANCODE_F1));
        switch (scancode) {
            case SDL_SCANCODE_0: return Key::Num0;
            case SDL_SCANCODE_SPACE: return Key::Space;
            case SDL_SCANCODE_RETURN: return Key::Enter;
            case SDL_SCANCODE_KP_ENTER: return Key::Enter;
            case SDL_SCANCODE_ESCAPE: return Key::Escape;
            case SDL_SCANCODE_TAB: return Key::Tab;
            case SDL_SCANCODE_BACKSPACE: return Key::Backspace;
            case SDL_SCANCODE_INSERT: return Key::Insert;
            case SDL_SCANCODE_DELETE: return Key::Delete;
            case SDL_SCANCODE_HOME: return Key::Home;
            case SDL_SCANCODE_END: return Key::End;
            case SDL_SCANCODE_PAGEUP: return Key::PageUp;
            case SDL_SCANCODE_PAGEDOWN: return Key::PageDown;
            case SDL_SCANCODE_LEFT: return Key::Left;
            case SDL_SCANCODE_RIGHT: return Key::Right;
            case SDL_SCANCODE_UP: return Key::Up;
            case SDL_SCANCODE_DOWN: return Key::Down;
            case SDL_SCANCODE_LSHIFT: return Key::LeftShift;
            case SDL_SCANCODE_RSHIFT: return Key::RightShift;
            case SDL_SCANCODE_LCTRL: return Key::LeftCtrl;
            case SDL_SCANCODE_RCTRL: return Key::RightCtrl;
            case SDL_SCANCODE_LALT: return Key::LeftAlt;
            case SDL_SCANCODE_RALT: return Key::RightAlt;
            default: return Key::Unknown;
        }
    }

    std::optional<MouseButton> mouseButtonFromSdl(int button) {
        switch (button) {
            case SDL_BUTTON_LEFT: return MouseButton::Left;
            case SDL_BUTTON_MIDDLE: return MouseButton::Middle;
            case SDL_BUTTON_RIGHT: return MouseButton::Right;
            case SDL_BUTTON_X1: return MouseButton::X1;
            case SDL_BUTTON_X2: return MouseButton::X2;
            default: return std::nullopt;
        }
    }
}
