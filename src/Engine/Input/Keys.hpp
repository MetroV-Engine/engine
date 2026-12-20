#pragma once

#include <cstddef>
#include <cstdint>

/**
 * @file
 * @brief The keys and mouse buttons the engine knows, without any SDL type:
 *        the platform translates its own codes into these.
 *
 * A letter key is the key that types that letter on the user's layout:
 * Key::A is the key marked A, on a QWERTY or an AZERTY keyboard alike (the
 * editor's ImGui names keys the same way, so a game reads the same keys in
 * the editor and in the runtime). The other keys (digits, arrows, F1...)
 * are found by their position. A game that wants WASD movement on every
 * layout binds both (W/Z, A/Q). The character a key types (text input) is
 * not a Key: it will come as its own event when the engine needs text.
 */
namespace metrov {
    enum class Key : uint8_t {
        Unknown,
        A, B, C, D, E, F, G, H, I, J, K, L, M,
        N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
        Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
        F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,
        Space, Enter, Escape, Tab, Backspace,
        Insert, Delete, Home, End, PageUp, PageDown,
        Left, Right, Up, Down,
        LeftShift, RightShift, LeftCtrl, RightCtrl, LeftAlt, RightAlt,
        Count   ///< Number of keys, not a key.
    };

    enum class MouseButton : uint8_t {
        Left,
        Middle,
        Right,
        X1,
        X2,
        Count   ///< Number of buttons, not a button.
    };

    inline constexpr std::size_t KeyCount = static_cast<std::size_t>(Key::Count);
    inline constexpr std::size_t MouseButtonCount = static_cast<std::size_t>(MouseButton::Count);
}
