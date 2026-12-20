#include <boost/ut.hpp>

#include <SDL3/SDL.h>

#include <memory>
#include <string>

#include "Platform/Sdl/SdlPlatform.hpp"

using namespace boost::ut;
using metrov::PixelSize;
using metrov::PlatformEvents;
using metrov::SdlPlatform;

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

    void pushQuit() {
        SDL_Event event{};
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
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

    "pollEvents with no event reports nothing"_test = [] {
        auto platform = open();
        expect((platform != nullptr) >> fatal);
        platform->pollEvents();   // what SDL queued while opening the window
        const PlatformEvents events = platform->pollEvents();
        expect(!events.quitRequested);
        expect(!events.resized.has_value());
    };

    "pollEvents reports a quit"_test = [] {
        auto platform = open();
        expect((platform != nullptr) >> fatal);
        platform->pollEvents();
        pushQuit();
        expect(platform->pollEvents().quitRequested);
        expect(!platform->pollEvents().quitRequested);   // read once
    };

    "pollEvents reports the window's new pixel size"_test = [] {
        auto platform = open();
        expect((platform != nullptr) >> fatal);
        platform->pollEvents();
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 800, 600);
        const PlatformEvents events = platform->pollEvents();
        expect((events.resized.has_value()) >> fatal);
        expect(events.resized->width == 800_u);
        expect(events.resized->height == 600_u);
        expect(!events.quitRequested);
    };

    "pollEvents keeps the last of several resizes"_test = [] {
        auto platform = open();
        expect((platform != nullptr) >> fatal);
        platform->pollEvents();
        const SDL_WindowID id = SDL_GetWindowID(platform->window());
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, id, 800, 600);
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, id, 1024, 768);
        const PlatformEvents events = platform->pollEvents();
        expect((events.resized.has_value()) >> fatal);
        expect(events.resized->width == 1024_u);
        expect(events.resized->height == 768_u);
    };

    "pollEvents reports a quit and a resize of the same frame"_test = [] {
        auto platform = open();
        expect((platform != nullptr) >> fatal);
        platform->pollEvents();
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()), 640, 480);
        pushQuit();
        const PlatformEvents events = platform->pollEvents();
        expect(events.quitRequested);
        expect(events.resized.has_value());
    };

    "pollEvents ignores another window's resize and other events"_test = [] {
        auto platform = open();
        expect((platform != nullptr) >> fatal);
        platform->pollEvents();
        pushWindowEvent(SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_GetWindowID(platform->window()) + 1000, 800, 600);
        pushWindowEvent(SDL_EVENT_WINDOW_MOVED, SDL_GetWindowID(platform->window()), 10, 10);
        const PlatformEvents events = platform->pollEvents();
        expect(!events.quitRequested);
        expect(!events.resized.has_value());
    };
}
