#include "Engine/Engine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

namespace metrov {
    Engine::Engine()
    {
        _scenes.setInitializer([this](Scene& scene) { _services.injectInto(scene.registry()); });
    }

    int Engine::init()
    {
        addEvents<AppExit>();
        addEvents<WindowCloseRequested>();
        addEvents<WindowResized>();
        addEvents<KeyInput>();
        addEvents<MouseButtonInput>();
        addEvents<MouseMoved>();
        addEvents<SceneRequestFailed>();
        if (!_services.has<Input>())
            addService<Input>();
        if (!_services.has<SceneRequests>())
            addService<SceneRequests>();
        _initialized = true;
        return 0;
    }

    int Engine::step(double dt)
    {
        if (!_initialized || !(dt >= 0.0))
            return 1;
        collectInput();
        _scenes.update(dt);
        applySceneRequests();
        for (const auto& [type, age] : _ageEvents)
            age();
        return 0;
    }

    void Engine::collectInput()
    {
        if (!_services.has<Input>())
            return;
        Input& input = _services.get<Input>();
        input.beginFrame();
        if (_services.has<Events<KeyInput>>())
            for (const KeyInput& event : _keyInputs.read(_services.get<Events<KeyInput>>()))
                input.apply(event);
        if (_services.has<Events<MouseButtonInput>>())
            for (const MouseButtonInput& event : _buttonInputs.read(_services.get<Events<MouseButtonInput>>()))
                input.apply(event);
        if (_services.has<Events<MouseMoved>>())
            for (const MouseMoved& event : _mouseMoves.read(_services.get<Events<MouseMoved>>()))
                input.apply(event);
    }

    void Engine::applySceneRequests()
    {
        if (!_services.has<SceneRequests>())
            return;
        for (SceneRequests::Request& request : _services.get<SceneRequests>().take()) {
            bool done = true;
            switch (request.kind) {
                case SceneRequests::Kind::Push:
                    done = _scenes.push(request.id);
                    break;
                case SceneRequests::Kind::Pop:
                    _scenes.pop();
                    break;
                case SceneRequests::Kind::ReplaceWith:
                    done = _scenes.replace(request.id);
                    break;
                case SceneRequests::Kind::PopAll:
                    _scenes.clear();
                    break;
            }
            if (done)
                continue;
            std::cerr << "[scenes] warning: cannot create the scene '" << request.id << "', request ignored\n";
            if (_services.has<Events<SceneRequestFailed>>())
                _services.get<Events<SceneRequestFailed>>().send(SceneRequestFailed{std::move(request)});
        }
    }

    int Engine::render()
    {
        if (!_initialized)
            return 1;
        if (_scenes.empty() || !_services.has<RenderService>())
            return 0;
        RenderService& render = _services.get<RenderService>();
        gfx::IRenderer& renderer = render.renderer();
        renderer.beginFrame(render.clearColor());
        try {
            _scenes.draw(render);
        } catch (...) {
            renderer.endFrame();   // the frame is closed before the exception goes on
            throw;
        }
        renderer.endFrame();
        return 0;
    }

    int Engine::run()
    {
        if (!_initialized)
            return 1;

        using Clock = std::chrono::steady_clock;
        auto previous = Clock::now();
        auto nextFrame = previous;

        // The engine's own readers: what was sent before run() is not a quit nor a resize.
        EventReader<AppExit> exits;
        EventReader<WindowCloseRequested> closes;
        EventReader<WindowResized> resizes;
        exits.skip(events<AppExit>());
        closes.skip(events<WindowCloseRequested>());
        resizes.skip(events<WindowResized>());

        _running = true;
        while (_running && !_scenes.empty()) {
            if (_platform)
                _platform->pollEvents(_services);
            const EventRange<WindowResized> resized = resizes.read(events<WindowResized>());
            if (!resized.empty() && _services.has<RenderService>()) {
                const WindowResized* last = nullptr;
                for (const WindowResized& size : resized)
                    last = &size;
                _services.get<RenderService>().resize(last->width, last->height);
            }
            if (!closes.read(events<WindowCloseRequested>()).empty() && _quitOnWindowClose)
                break;

            const auto now = Clock::now();
            double dt = std::chrono::duration<double>(now - previous).count();
            previous = now;
            if (_maxFrameTime > 0.0)
                dt = std::min(dt, _maxFrameTime);

            step(dt);
            render();
            if (!exits.read(events<AppExit>()).empty())
                break;

            // Frame rate cap: sleep until the next frame is due. A late frame
            // starts the schedule again from now instead of being caught up.
            if (_targetFrameRate > 0.0 && _running && !_scenes.empty()) {
                const auto period = std::chrono::duration_cast<Clock::duration>(
                    std::chrono::duration<double>(1.0 / _targetFrameRate));
                nextFrame += period;
                const auto end = Clock::now();
                if (nextFrame < end)
                    nextFrame = end;
                std::this_thread::sleep_until(nextFrame);
            }
        }
        _running = false;
        _scenes.clear();
        return 0;
    }

    bool Engine::setTargetFrameRate(double fps)
    {
        if (!std::isfinite(fps) || fps < 0.0)
            return false;
        _targetFrameRate = fps;
        return true;
    }

    bool Engine::setMaxFrameTime(double seconds)
    {
        if (!std::isfinite(seconds) || seconds < 0.0)
            return false;
        _maxFrameTime = seconds;
        return true;
    }

    int Engine::stop()
    {
        _running = false;
        return 0;
    }

    int Engine::shutdown()
    {
        _running = false;
        _scenes.clear();
        _services.clear();
        _ageEvents.clear();
        _keyInputs = {};
        _buttonInputs = {};
        _mouseMoves = {};
        _initialized = false;
        return 0;
    }
}
