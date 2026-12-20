#include "SdlPlatform.hpp"

#include <SDL3/SDL.h>

namespace runtime {
    using metrov::PixelSize;
    using metrov::PlatformEvents;

    std::unique_ptr<SdlPlatform> SdlPlatform::create(const std::string& title, uint32_t width, uint32_t height,
                                                     std::string* error) {
        const auto fail = [error](std::string message) {
            if (error)
                *error = std::move(message);
            return nullptr;
        };
        if (width == 0 || height == 0)
            return fail("the window size must not be 0");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
            return fail(std::string("cannot start SDL video: ") + SDL_GetError());
        std::unique_ptr<SdlPlatform> platform(new SdlPlatform());
        platform->_window = SDL_CreateWindow(title.c_str(), static_cast<int>(width), static_cast<int>(height),
                                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!platform->_window)
            return fail(std::string("cannot open the window: ") + SDL_GetError());   // the destructor stops video
        return platform;
    }

    SdlPlatform::~SdlPlatform() {
        if (_window)
            SDL_DestroyWindow(_window);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }

    PlatformEvents SdlPlatform::pollEvents() {
        PlatformEvents events;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                events.quitRequested = true;
            } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
                       event.window.windowID == SDL_GetWindowID(_window)) {
                // A minimized window reports 0: kept as is, RenderService::resize ignores it.
                events.resized = PixelSize{static_cast<uint32_t>(event.window.data1),
                                           static_cast<uint32_t>(event.window.data2)};
            }
        }
        return events;
    }

    PixelSize SdlPlatform::pixelSize() const {
        int width = 0;
        int height = 0;
        SDL_GetWindowSizeInPixels(_window, &width, &height);
        return PixelSize{static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    }
}
