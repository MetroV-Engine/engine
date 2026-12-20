#pragma once

#include <optional>

#include "Engine/Input/Keys.hpp"

/**
 * @file
 * @brief SDL3's key and mouse button codes, translated into the engine's.
 *        Plain ints in this header: SDL3 stays in the .cpp.
 */
namespace metrov {
    /**
     * @brief The Key of an SDL key event: a letter by its SDL_Keycode (the
     *        letter it types on the user's layout), any other key by its
     *        SDL_Scancode (its position). Key::Unknown for a key the engine
     *        does not know.
     */
    Key keyFromSdl(int keycode, int scancode);

    /** @brief The MouseButton of that SDL button index (SDL_BUTTON_LEFT...); nothing for another button. */
    std::optional<MouseButton> mouseButtonFromSdl(int button);
}
