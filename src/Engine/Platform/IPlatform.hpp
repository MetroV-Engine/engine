#pragma once

#include <cstdint>

namespace metrov {
    class Services;

    /**
     * @brief Size of a window's drawable area, in pixels.
     */
    struct PixelSize {
        uint32_t width = 0;
        uint32_t height = 0;
    };

    /**
     * @brief The operating system as the engine sees it: the window and its
     *        events. No SDL here: the host implements it (the runtime with SDL)
     *        and owns the window.
     *
     * The host gives it to the Engine with Engine::setPlatform(). Engine::run()
     * polls it at the start of every frame; step() and render() never do (a
     * host with its own loop, like the editor, polls its own events).
     */
    class IPlatform {
        public:
            virtual ~IPlatform() = default;

            /**
             * @brief Reads the pending events of the system and sends what they
             *        mean to the engine's event queues, found in `services`.
             *
             * The window's events go to Events<WindowCloseRequested> and
             * Events<WindowResized> (Engine/Events/EngineEvents.hpp), which
             * Engine::init() adds; the keyboard and the mouse go to
             * Events<KeyInput>, Events<MouseButtonInput> and Events<MouseMoved>
             * (Engine/Input), folded into Input by the next step(). A queue
             * that is missing is skipped.
             */
            virtual void pollEvents(Services& services) = 0;
    };
}
