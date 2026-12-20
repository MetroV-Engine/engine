#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "Engine/Platform/IPlatform.hpp"

struct SDL_Window;

namespace metrov {
    /**
     * @brief A host's window (the runtime's), made with SDL3, as the engine's IPlatform:
     *        closing it (or Ctrl+C) sends WindowCloseRequested, resizing it
     *        sends WindowResized with its new size in pixels.
     *
     * Starts SDL's video when created and stops it when destroyed: anything
     * drawing in the window (the renderer) must be destroyed first.
     */
    class SdlPlatform final : public IPlatform {
        public:
            /**
             * @brief Opens a resizable window of width x height.
             * @return The platform, or nullptr (with the reason in `error`,
             *         if given) when a size is 0 or SDL cannot open it.
             */
            static std::unique_ptr<SdlPlatform> create(const std::string& title, uint32_t width, uint32_t height,
                                                       std::string* error = nullptr);
            ~SdlPlatform() override;

            SdlPlatform(const SdlPlatform&) = delete;
            SdlPlatform& operator=(const SdlPlatform&) = delete;

            /**
             * @brief Reads SDL's pending events: SDL_EVENT_QUIT sends
             *        WindowCloseRequested, each pixel size change of this
             *        window sends WindowResized. Other events are dropped.
             */
            void pollEvents(Services& services) override;

            /** @brief The window, for gfx::makeRenderer. */
            SDL_Window* window() const { return _window; }

            /** @brief The window's drawable size in pixels (may differ from its size on a high-density screen). */
            PixelSize pixelSize() const;

        private:
            SdlPlatform() = default;

            SDL_Window* _window = nullptr;
    };
}
