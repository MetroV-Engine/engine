#pragma once

#include <cstdint>
#include <optional>

namespace metrov {
    /**
     * @brief Size of a window's drawable area, in pixels.
     */
    struct PixelSize {
        uint32_t width = 0;
        uint32_t height = 0;
    };

    /**
     * @brief What happened to the program's window since the last poll.
     *
     * Later, the input of the engine (#124) joins it.
     */
    struct PlatformEvents {
        /** @brief The program was asked to quit (window closed, Ctrl+C on a window). */
        bool quitRequested = false;

        /** @brief The new size of the window's drawable area, when it changed. */
        std::optional<PixelSize> resized;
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

            /** @brief Reads the pending events of the system, and returns what they mean to the engine. */
            virtual PlatformEvents pollEvents() = 0;
    };
}
