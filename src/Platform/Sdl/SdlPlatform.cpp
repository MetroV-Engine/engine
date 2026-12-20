#include "Platform/Sdl/SdlPlatform.hpp"

#include <SDL3/SDL.h>

#include "Engine/Events/EngineEvents.hpp"
#include "Engine/Events/Events.hpp"
#include "Engine/Services/Services.hpp"

namespace metrov {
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

    void SdlPlatform::pollEvents(Services& services) {
        Events<WindowCloseRequested>* closes =
            services.has<Events<WindowCloseRequested>>() ? &services.get<Events<WindowCloseRequested>>() : nullptr;
        Events<WindowResized>* resizes =
            services.has<Events<WindowResized>>() ? &services.get<Events<WindowResized>>() : nullptr;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                if (closes)
                    closes->send(WindowCloseRequested{});
            } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED &&
                       event.window.windowID == SDL_GetWindowID(_window)) {
                // A minimized window reports 0: sent as is, RenderService::resize ignores it.
                if (resizes)
                    resizes->send(WindowResized{static_cast<uint32_t>(event.window.data1),
                                                static_cast<uint32_t>(event.window.data2)});
            }
        }
    }

    PixelSize SdlPlatform::pixelSize() const {
        int width = 0;
        int height = 0;
        SDL_GetWindowSizeInPixels(_window, &width, &height);
        return PixelSize{static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
    }
}
