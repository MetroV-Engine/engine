#pragma once

#include <cstdint>

/**
 * @file
 * @brief The events of the engine itself. Their queues are added by
 *        Engine::init(), so they exist in every initialized Engine. The input
 *        events are in Engine/Input/InputEvents.hpp, SceneRequestFailed in
 *        Engine/Scenes/SceneRequests.hpp.
 */
namespace metrov {
    /**
     * @brief Ask the engine to quit: run() ends after the frame in which it
     *        was sent (that frame is drawn).
     *
     * Sent by a game (a "Quit" button, a key: bound to the engine's input
     * with #124), or by the engine itself. A host with its own loop (the
     * editor) reads it with an EventReader and decides what to do (stop the
     * Play).
     */
    struct AppExit {};

    /**
     * @brief The window was asked to close (its close button, Ctrl+C on the
     *        runtime's window). Written by the platform.
     *
     * By default run() quits at once (Engine::setQuitOnWindowClose). A game
     * that turns that off reads it and decides: ask "save before quitting?",
     * then send AppExit.
     */
    struct WindowCloseRequested {};

    /**
     * @brief The window's drawable size changed, in pixels. Written by the
     *        platform. run() resizes the RenderService from it (a size of 0,
     *        a minimized window, is ignored there).
     */
    struct WindowResized {
        std::uint32_t width = 0;
        std::uint32_t height = 0;
    };
}
