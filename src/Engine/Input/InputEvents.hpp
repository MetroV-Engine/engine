#pragma once

#include "Engine/Input/Keys.hpp"

/**
 * @file
 * @brief The raw input events: what a source of input (the platform, the
 *        editor's Viewport, a terminal) sends, in the order it happened.
 *
 * They are the one source of the input: the Engine folds them into the Input
 * service at the start of every step(). A system reads Input for "is it held,
 * was it pressed"; it reads these queues when the order of the presses within
 * a frame matters.
 *
 * Positions are in pixels of the window (or the Viewport), origin at the top
 * left, y down.
 */
namespace metrov {
    /** @brief A key went down (pressed) or up. A key held down sends nothing more until it goes up. */
    struct KeyInput {
        Key key = Key::Unknown;
        bool pressed = false;
    };

    /** @brief A mouse button went down (pressed) or up. */
    struct MouseButtonInput {
        MouseButton button = MouseButton::Left;
        bool pressed = false;
    };

    /** @brief The mouse moved to (x, y). */
    struct MouseMoved {
        float x = 0.0f;
        float y = 0.0f;
    };
}
