#include <boost/ut.hpp>

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

#include "Engine/Events/EngineEvents.hpp"
#include "Engine/Events/Events.hpp"
#include "Engine/Input/InputEvents.hpp"
#include "Engine/Services/Services.hpp"
#include "Platform/Sdl/SdlPlatform.hpp"

using namespace boost::ut;
using metrov::EventReader;
using metrov::Events;
using metrov::Key;
using metrov::KeyInput;
using metrov::MouseButton;
using metrov::MouseButtonInput;
using metrov::MouseMoved;
using metrov::PixelSize;
using metrov::SdlPlatform;
using metrov::Services;
using metrov::WindowCloseRequested;
using metrov::WindowResized;

namespace {
    // Headless: SDL's dummy video driver opens windows without a display.
    void useDummyVideo() { SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy"); }

    std::unique_ptr<SdlPlatform> open(uint32_t width = 320, uint32_t height = 200) {
        useDummyVideo();
        return SdlPlatform::create("tests", width, height);
    }

    void pushWindowEvent(SDL_EventType type, SDL_WindowID window, int data1, int data2) {
        SDL_Event event{};
        event.type = type;
        event.window.windowID = window;
        event.window.data1 = data1;
        event.window.data2 = data2;
        SDL_PushEvent(&event);
    }

    void pushKey(SDL_EventType type, SDL_WindowID window, SDL_Keycode key, SDL_Scancode scancode, bool repeat = false) {
        SDL_Event event{};
        event.type = type;
        event.key.windowID = window;
        event.key.key = key;
        event.key.scancode = scancode;
        event.key.down = type == SDL_EVENT_KEY_DOWN;
        event.key.repeat = repeat;
        SDL_PushEvent(&event);
    }

    void pushButton(SDL_EventType type, SDL_WindowID window, Uint8 button) {
        SDL_Event event{};
        event.type = type;
        event.button.windowID = window;
        event.button.button = button;
        event.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        SDL_PushEvent(&event);
    }

    void pushMotion(SDL_WindowID window, float x, float y) {
        SDL_Event event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.windowID = window;
        event.motion.x = x;
        event.motion.y = y;
        SDL_PushEvent(&event);
    }

    void pushQuit() {
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
    }

    // The engine's window queues, with a reader on each: what one poll sent.
    struct Queues {
        Services services;
        EventReader<WindowCloseRequested> closeReader;
        EventReader<WindowResized> resizeReader;
        EventReader<KeyInput> keyReader;
        EventReader<MouseButtonInput> buttonReader;
        EventReader<MouseMoved> moveReader;

        Queues() {
            services.set<Events<WindowCloseRequested>>();
            services.set<Events<WindowResized>>();
            services.set<Events<KeyInput>>();
            services.set<Events<MouseButtonInput>>();
            services.set<Events<MouseMoved>>();
        }
        std::vector<KeyInput> keys() {
            std::vector<KeyInput> out;
            for (const KeyInput& k : keyReader.read(services.get<Events<KeyInput>>()))
                out.push_back(k);
            return out;
        }
        std::vector<MouseButtonInput> buttons() {
            std::vector<MouseButtonInput> out;
            for (const MouseButtonInput& b : buttonReader.read(services.get<Events<MouseButtonInput>>()))
                out.push_back(b);
            return out;
        }
        std::vector<MouseMoved> moves() {
            std::vector<MouseMoved> out;
            for (const MouseMoved& m : moveReader.read(services.get<Events<MouseMoved>>()))
                out.push_back(m);
            return out;
        }
        std::size_t closes() { return closeReader.read(services.get<Events<WindowCloseRequested>>()).size(); }
        std::vector<PixelSize> resizes() {
            std::vector<PixelSize> out;
            for (const WindowResized& r : resizeReader.read(services.get<Events<WindowResized>>()))
                out.push_back({r.width, r.height});
            return out;
        }
    };

    // Opens a platform and drops what SDL queued while opening the window.
    std::unique_ptr<SdlPlatform> openQuiet(Queues& queues) {
        auto platform = open();
        if (platform) {
            platform->pollEvents(queues.services);
            (void)queues.closes();
            (void)queues.resizes();
            (void)queues.keys();
            (void)queues.buttons();
            (void)queues.moves();
        }
        return platform;
    }
}

void run_sdl_platform_tests() {
    // ---- create

    "create opens a window of the given size"_test = [] {
        auto platform = open(320, 200);
        expect((platform != nullptr) >> fatal);
        expect(platform->window() != nullptr);
        const PixelSize size = platform->pixelSize();
        expect(size.width == 320_u);
        expect(size.height == 200_u);
    };

    "create refuses a 0 size and says why"_test = [] {
        useDummyVideo();
        std::string error;
        expect(SdlPlatform::create("tests", 0, 200, &error) == nullptr);
        expect(error.find("must not be 0") != std::string::npos);
        error.clear();
        expect(SdlPlatform::create("tests", 200, 0, &error) == nullptr);
        expect(!error.empty());
    };

    "create without an error string still fails cleanly"_test = [] {
        useDummyVideo();
        expect(SdlPlatform::create("tests", 0, 0) == nullptr);
    };

    "create fails when SDL video cannot start"_test = [] {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "no-such-driver");
        std::string error;
        expect(SdlPlatform::create("tests", 320, 200, &error) == nullptr);
        expect(error.find("cannot start SDL video") != std::string::npos);
        useDummyVideo();
    };

    "a platform can be opened again after one is destroyed"_test = [] {
        expect(open() != nullptr);
        expect(open() != nullptr);
    };

    // ---- pollEvents

    "pollEvents with no event sends nothing"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        platform->pollEvents(queues.services);
        expect(queues.closes() == 0_ul);
        expect(queues.resizes().empty());
    };

    "pollEvents sends a WindowCloseRequested on a quit, once"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        pushQuit();
        platform->pollEvents(queues.services);
        expect(queues.closes() == 1_ul);
        platform->pollEvents(queues.services);
        expect(queues.closes() == 0_ul);
    };

    "pollEvents sends the window's new pixel size"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 800, 600);
        platform->pollEvents(queues.services);
        const std::vector<PixelSize> sizes = queues.resizes();
        expect((sizes.size() == 1_ul) >> fatal);
        expect(sizes[0].width == 800_u);
        expect(sizes[0].height == 600_u);
        expect(queues.closes() == 0_ul);
    };

    "pollEvents sends every resize, in order"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, id, 800, 600);
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, id, 1024, 768);
        platform->pollEvents(queues.services);
        const std::vector<PixelSize> sizes = queues.resizes();
        expect((sizes.size() == 2_ul) >> fatal);
        expect(sizes[0].width == 800_u);
        expect(sizes[1].width == 1024_u);
        expect(sizes[1].height == 768_u);
    };

    "pollEvents sends a minimized window's 0 size as is"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 0, 0);
        platform->pollEvents(queues.services);
        const std::vector<PixelSize> sizes = queues.resizes();
        expect((sizes.size() == 1_ul) >> fatal);
        expect(sizes[0].width == 0_u);
    };

    "pollEvents sends a quit and a resize of the same frame"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 640, 480);
        pushQuit();
        platform->pollEvents(queues.services);
        expect(queues.closes() == 1_ul);
        expect(queues.resizes().size() == 1_ul);
    };

    "pollEvents ignores another window's resize and other events"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()) + 1000, 800, 600);
        pushWindowEvent(SDL_EVENT_WINDOW_MOVED, SDL_GetWindowID(platform->window()), 10, 10);
        platform->pollEvents(queues.services);
        expect(queues.closes() == 0_ul);
        expect(queues.resizes().empty());
    };

    "pollEvents without the queues drains SDL and sends nothing"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        Services none;
        pushQuit();
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 800, 600);
        platform->pollEvents(none);   // no throw
        expect(none.size() == 0_ul);
        platform->pollEvents(queues.services);
        expect(queues.closes() == 0_ul);   // consumed by the first poll
        expect(queues.resizes().empty());
    };

    "pollEvents with only one of the queues fills that one"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        Services onlyCloses;
        Events<WindowCloseRequested>& closes = onlyCloses.set<Events<WindowCloseRequested>>();
        pushQuit();
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 800, 600);
        platform->pollEvents(onlyCloses);
        expect(closes.size() == 1_ul);
        expect(!onlyCloses.has<Events<WindowResized>>());
    };

    // ---- pollEvents: keyboard and mouse

    "pollEvents sends a key of this window going down then up"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        pushKey(SDL_EVENT_KEY_DOWN, id, SDLK_SPACE, SDL_SCANCODE_SPACE);
        pushKey(SDL_EVENT_KEY_UP, id, SDLK_SPACE, SDL_SCANCODE_SPACE);
        platform->pollEvents(queues.services);
        const std::vector<KeyInput> keys = queues.keys();
        expect((keys.size() == 2_ul) >> fatal);
        expect(keys[0].key == Key::Space);
        expect(keys[0].pressed);
        expect(!keys[1].pressed);
    };

    "pollEvents names a letter by what it types"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        pushKey(SDL_EVENT_KEY_DOWN, SDL_GetWindowID(platform->window()), SDLK_A, SDL_SCANCODE_Q);   // AZERTY
        platform->pollEvents(queues.services);
        const std::vector<KeyInput> keys = queues.keys();
        expect((keys.size() == 1_ul) >> fatal);
        expect(keys[0].key == Key::A);
    };

    "pollEvents drops key repeats, unknown keys and another window's keys"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        pushKey(SDL_EVENT_KEY_DOWN, id, SDLK_D, SDL_SCANCODE_D, true);
        pushKey(SDL_EVENT_KEY_DOWN, id, SDLK_CAPSLOCK, SDL_SCANCODE_CAPSLOCK);
        pushKey(SDL_EVENT_KEY_DOWN, id + 1000, SDLK_D, SDL_SCANCODE_D);
        platform->pollEvents(queues.services);
        expect(queues.keys().empty());
    };

    "pollEvents sends this window's mouse buttons and drops unknown ones"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, id, SDL_BUTTON_LEFT);
        pushButton(SDL_EVENT_MOUSE_BUTTON_UP, id, SDL_BUTTON_LEFT);
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, id, 9);
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, id + 1000, SDL_BUTTON_RIGHT);
        platform->pollEvents(queues.services);
        const std::vector<MouseButtonInput> buttons = queues.buttons();
        expect((buttons.size() == 2_ul) >> fatal);
        expect(buttons[0].button == MouseButton::Left);
        expect(buttons[0].pressed);
        expect(!buttons[1].pressed);
    };

    "pollEvents sends this window's mouse moves in pixels"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        const float density = SDL_GetWindowPixelDensity(platform->window());
        pushMotion(id, 10.0f, 20.0f);
        pushMotion(id + 1000, 1.0f, 1.0f);
        platform->pollEvents(queues.services);
        const std::vector<MouseMoved> moves = queues.moves();
        expect((moves.size() == 1_ul) >> fatal);
        expect(moves[0].x == 10.0f * (density > 0.0f ? density : 1.0f));
        expect(moves[0].y == 20.0f * (density > 0.0f ? density : 1.0f));
    };

    "pollEvents without the input queues drops the keyboard and the mouse"_test = [] {
        Queues queues;
        auto platform = openQuiet(queues);
        expect((platform != nullptr) >> fatal);
        Services none;
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        pushKey(SDL_EVENT_KEY_DOWN, id, SDLK_A, SDL_SCANCODE_A);
        pushButton(SDL_EVENT_MOUSE_BUTTON_DOWN, id, SDL_BUTTON_LEFT);
        pushMotion(id, 5.0f, 5.0f);
        platform->pollEvents(none);   // no throw
        platform->pollEvents(queues.services);
        expect(queues.keys().empty());
        expect(queues.buttons().empty());
        expect(queues.moves().empty());
    };
}
