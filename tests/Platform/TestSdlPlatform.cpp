#include <boost/ut.hpp>

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

#include "Engine/Events/EngineEvents.hpp"
#include "Engine/Events/Events.hpp"
#include "Engine/Services/Services.hpp"
#include "Platform/Sdl/SdlPlatform.hpp"

using namespace boost::ut;
using metrov::EventReader;
using metrov::Events;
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

        Queues() {
            services.set<Events<WindowCloseRequested>>();
            services.set<Events<WindowResized>>();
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
}
