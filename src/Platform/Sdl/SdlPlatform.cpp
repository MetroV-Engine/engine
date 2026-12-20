#include "Platform/Sdl/SdlPlatform.hpp"

#include <SDL3/SDL.h>

#include "Engine/Events/EngineEvents.hpp"
#include "Engine/Events/Events.hpp"
#include "Engine/Input/InputEvents.hpp"
#include "Engine/Services/Services.hpp"
#include "Platform/Sdl/SdlKeys.hpp"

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

    namespace {
        // The queue of T in the services, or nullptr when there is none: its events are then dropped.
        template<typename T>
        Events<T>* queue(Services& services) {
            return services.has<Events<T>>() ? &services.get<Events<T>>() : nullptr;
        }
    }

    void SdlPlatform::pollEvents(Services& services) {
        Events<WindowCloseRequested>* closes = queue<WindowCloseRequested>(services);
        Events<WindowResized>* resizes = queue<WindowResized>(services);
        Events<KeyInput>* keys = queue<KeyInput>(services);
        Events<MouseButtonInput>* buttons = queue<MouseButtonInput>(services);
        Events<MouseMoved>* moves = queue<MouseMoved>(services);
        const SDL_WindowID id = SDL_GetWindowID(_window);
        // SDL gives the mouse in window coordinates; the engine works in pixels.
        const float density = SDL_GetWindowPixelDensity(_window);
        const float scale = density > 0.0f ? density : 1.0f;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    if (closes)
                        closes->send(WindowCloseRequested{});
                    break;
                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                    // A minimized window reports 0: sent as is, RenderService::resize ignores it.
                    if (resizes && event.window.windowID == id)
                        resizes->send(WindowResized{static_cast<uint32_t>(event.window.data1),
                                                    static_cast<uint32_t>(event.window.data2)});
                    break;
                case SDL_EVENT_KEY_DOWN:
                case SDL_EVENT_KEY_UP: {
                    // A key held down repeats: only its first press is sent. When the window loses
                    // the focus, SDL releases the keys held, so none stays down.
                    if (!keys || event.key.windowID != id || event.key.repeat)
                        break;
                    const Key key = keyFromSdl(static_cast<int>(event.key.key), static_cast<int>(event.key.scancode));
                    if (key != Key::Unknown)
                        keys->send(KeyInput{key, event.key.down});
                    break;
                }
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                case SDL_EVENT_MOUSE_BUTTON_UP: {
                    if (!buttons || event.button.windowID != id)
                        break;
                    if (const std::optional<MouseButton> button = mouseButtonFromSdl(event.button.button))
                        buttons->send(MouseButtonInput{*button, event.button.down});
                    break;
                }
                case SDL_EVENT_MOUSE_MOTION:
                    if (moves && event.motion.windowID == id)
                        moves->send(MouseMoved{event.motion.x * scale, event.motion.y * scale});
                    break;
                default:
                    break;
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
