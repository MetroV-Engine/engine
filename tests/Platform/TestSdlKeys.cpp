#include <boost/ut.hpp>

#include <SDL3/SDL.h>

#include "Platform/Sdl/SdlKeys.hpp"

using namespace boost::ut;
using metrov::Key;
using metrov::MouseButton;
using metrov::keyFromSdl;
using metrov::mouseButtonFromSdl;

namespace {
    Key key(SDL_Keycode keycode, SDL_Scancode scancode) {
        return keyFromSdl(static_cast<int>(keycode), static_cast<int>(scancode));
    }
}

void run_sdl_keys_tests() {
    // ---- keyFromSdl: letters, by what they type

    "a letter is the one it types, wherever it sits"_test = [] {
        expect(key(SDLK_A, SDL_SCANCODE_A) == Key::A);
        expect(key(SDLK_Z, SDL_SCANCODE_Z) == Key::Z);
        expect(key(SDLK_A, SDL_SCANCODE_Q) == Key::A);   // AZERTY: A sits at QWERTY's Q
        expect(key(SDLK_Z, SDL_SCANCODE_W) == Key::Z);
        expect(key(SDLK_M, SDL_SCANCODE_SEMICOLON) == Key::M);
    };

    "every letter maps in order"_test = [] {
        for (int i = 0; i < 26; ++i)
            expect(key(static_cast<SDL_Keycode>(SDLK_A + i), static_cast<SDL_Scancode>(SDL_SCANCODE_A + i)) ==
                   static_cast<Key>(static_cast<int>(Key::A) + i));
    };

    "a letter's place that types no latin letter is unknown"_test = [] {
        expect(key(0x0444, SDL_SCANCODE_A) == Key::Unknown);   // a Cyrillic layout
    };

    // ---- keyFromSdl: other keys, by position

    "digits are found by position, 0 after 9 as SDL orders them"_test = [] {
        expect(key(SDLK_1, SDL_SCANCODE_1) == Key::Num1);
        expect(key(SDLK_9, SDL_SCANCODE_9) == Key::Num9);
        expect(key(SDLK_0, SDL_SCANCODE_0) == Key::Num0);
        expect(key(SDLK_AMPERSAND, SDL_SCANCODE_1) == Key::Num1);   // AZERTY: the 1 key types &
    };

    "function keys map F1 to F12"_test = [] {
        expect(key(SDLK_F1, SDL_SCANCODE_F1) == Key::F1);
        expect(key(SDLK_F12, SDL_SCANCODE_F12) == Key::F12);
        expect(key(SDLK_F13, SDL_SCANCODE_F13) == Key::Unknown);
    };

    "named keys map one to one"_test = [] {
        expect(key(SDLK_SPACE, SDL_SCANCODE_SPACE) == Key::Space);
        expect(key(SDLK_RETURN, SDL_SCANCODE_RETURN) == Key::Enter);
        expect(key(SDLK_KP_ENTER, SDL_SCANCODE_KP_ENTER) == Key::Enter);
        expect(key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE) == Key::Escape);
        expect(key(SDLK_TAB, SDL_SCANCODE_TAB) == Key::Tab);
        expect(key(SDLK_BACKSPACE, SDL_SCANCODE_BACKSPACE) == Key::Backspace);
        expect(key(SDLK_INSERT, SDL_SCANCODE_INSERT) == Key::Insert);
        expect(key(SDLK_DELETE, SDL_SCANCODE_DELETE) == Key::Delete);
        expect(key(SDLK_HOME, SDL_SCANCODE_HOME) == Key::Home);
        expect(key(SDLK_END, SDL_SCANCODE_END) == Key::End);
        expect(key(SDLK_PAGEUP, SDL_SCANCODE_PAGEUP) == Key::PageUp);
        expect(key(SDLK_PAGEDOWN, SDL_SCANCODE_PAGEDOWN) == Key::PageDown);
        expect(key(SDLK_LEFT, SDL_SCANCODE_LEFT) == Key::Left);
        expect(key(SDLK_RIGHT, SDL_SCANCODE_RIGHT) == Key::Right);
        expect(key(SDLK_UP, SDL_SCANCODE_UP) == Key::Up);
        expect(key(SDLK_DOWN, SDL_SCANCODE_DOWN) == Key::Down);
        expect(key(SDLK_LSHIFT, SDL_SCANCODE_LSHIFT) == Key::LeftShift);
        expect(key(SDLK_RSHIFT, SDL_SCANCODE_RSHIFT) == Key::RightShift);
        expect(key(SDLK_LCTRL, SDL_SCANCODE_LCTRL) == Key::LeftCtrl);
        expect(key(SDLK_RCTRL, SDL_SCANCODE_RCTRL) == Key::RightCtrl);
        expect(key(SDLK_LALT, SDL_SCANCODE_LALT) == Key::LeftAlt);
        expect(key(SDLK_RALT, SDL_SCANCODE_RALT) == Key::RightAlt);
    };

    "a key the engine does not know is unknown"_test = [] {
        expect(key(SDLK_CAPSLOCK, SDL_SCANCODE_CAPSLOCK) == Key::Unknown);
        expect(key(SDLK_UNKNOWN, SDL_SCANCODE_UNKNOWN) == Key::Unknown);
        expect(keyFromSdl(-1, -1) == Key::Unknown);
    };

    // ---- mouseButtonFromSdl

    "the five SDL mouse buttons map in order"_test = [] {
        expect(mouseButtonFromSdl(SDL_BUTTON_LEFT) == MouseButton::Left);
        expect(mouseButtonFromSdl(SDL_BUTTON_MIDDLE) == MouseButton::Middle);
        expect(mouseButtonFromSdl(SDL_BUTTON_RIGHT) == MouseButton::Right);
        expect(mouseButtonFromSdl(SDL_BUTTON_X1) == MouseButton::X1);
        expect(mouseButtonFromSdl(SDL_BUTTON_X2) == MouseButton::X2);
    };

    "another mouse button is nothing"_test = [] {
        expect(!mouseButtonFromSdl(0).has_value());
        expect(!mouseButtonFromSdl(6).has_value());
        expect(!mouseButtonFromSdl(-1).has_value());
    };
}
