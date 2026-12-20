#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "Engine/Platform/IPlatform.hpp"

struct SDL_Window;

namespace runtime {
    /**
     * @brief The runtime's window, made with SDL3, as the engine's IPlatform:
     *        closing it (or Ctrl+C) is a quit request, resizing it reports
     *        its new size in pixels.
     *
     * Starts SDL's video when created and stops it when destroyed: anything
     * drawing in the window (the renderer) must be destroyed first.
     */
    class SdlPlatform final : public metrov::IPlatform {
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

            /** @brief Reads SDL's pending events: SDL_EVENT_QUIT and the window's pixel size changes. */
            metrov::PlatformEvents pollEvents() override;

            /** @brief The window, for gfx::makeRenderer. */
            SDL_Window* window() const { return _window; }

            /** @brief The window's drawable size in pixels (may differ from its size on a high-density screen). */
            metrov::PixelSize pixelSize() const;

        private:
            SdlPlatform() = default;

            SDL_Window* _window = nullptr;
    };
}
