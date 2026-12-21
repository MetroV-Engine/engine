#pragma once

#include <functional>
#include <iostream>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Engine/Events/EngineEvents.hpp"
#include "Engine/Events/Events.hpp"
#include "Engine/Input/Input.hpp"
#include "Engine/Input/InputEvents.hpp"
#include "Engine/Platform/IPlatform.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Engine/Scenes/SceneManager.hpp"
#include "Engine/Scenes/SceneRequests.hpp"
#include "Engine/Services/Services.hpp"

namespace metrov {
    /**
     * @brief Entry point of the engine: owns the services and the scenes, and
     *        drives them frame by frame.
     *
     * A game runs the whole loop with run(). A host that has its own loop (the
     * editor) calls step() then render() once per frame instead.
     *
     * The engine never creates a renderer, a window or a graphics context: the
     * host creates its gfx::IRenderer and gives it to a RenderService. Without a
     * RenderService, nothing is drawn and the game runs headless. In the same
     * way, the host owns the window and gives the engine its events through an
     * IPlatform (setPlatform()).
     *
     * Events (Engine/Events/Events.hpp): every Events<T> queue is a service,
     * added with addEvents<T>(); the engine ages them all at the end of each
     * step(). The engine's own events (AppExit, WindowCloseRequested,
     * WindowResized) are added by init().
     *
     * Input (Engine/Input/Input.hpp): a source (the platform, a host) sends
     * the raw input events (KeyInput, MouseButtonInput, MouseMoved); at the
     * start of each step() the engine folds the new ones into the Input
     * service, which the systems read. init() adds the queues and Input.
     *
     * Scenes (Engine/Scenes/): the scene stack is updated from the top down
     * and drawn from the bottom up, through the scenes that let it through
     * (Scene::letsUpdateThrough, Scene::letsDrawThrough). A system changes
     * the stack through the SceneRequests service (added by init()); step()
     * applies the requests once the scenes are updated.
     *
     * Usage:
     * @code
     * Engine engine;
     * engine.init();
     * engine.addService<RenderService>(*renderer, "assets/");   // optional
     * engine.scenes().registry().add("menu", [] { return std::make_unique<MenuScene>(); });
     * engine.scenes().push("menu");
     * return engine.run();
     * @endcode
     */
    class Engine {
        public:
            Engine();
            ~Engine() = default;

            Engine(const Engine&) = delete;
            Engine& operator=(const Engine&) = delete;

            /**
             * @brief Initializes the engine. Must be called before run() / step().
             *        Adds the queues of the engine's events (AppExit,
             *        WindowCloseRequested, WindowResized, KeyInput,
             *        MouseButtonInput, MouseMoved, SceneRequestFailed) and the
             *        Input and SceneRequests services, if they are not there yet.
             * @return 0 on success, non-zero on failure.
             */
            int init();

            /**
             * @brief Runs one frame: folds the new raw input events into the
             *        Input service (beginFrame() first), updates the scenes
             *        with `dt` seconds (SceneManager::update()), applies the
             *        SceneRequests made so far, in order, then ages every event
             *        queue (see Events.hpp: an event is kept until the end of
             *        the frame after the one it is sent in).
             *
             * A request whose scene cannot be created changes nothing: it is
             * printed on std::cerr and sent as a SceneRequestFailed event. A
             * request made while the requests are applied (in a scene's
             * onEnter()) is applied at the next step.
             * @return 0 on success (also when no scene is left), 1 if init() was
             *         not called or `dt` is negative or NaN (nothing is updated,
             *         no queue is aged).
             */
            int step(double dt);

            /**
             * @brief Draws one frame: the scenes that show, through the
             *        RenderService's renderer.
             *
             * beginFrame(clearColor()), SceneManager::draw() (the top scene,
             * over the scenes it lets the drawing through to), endFrame().
             * Never updates anything.
             * Without a RenderService or without a scene, does nothing (a
             * headless game keeps working). An exception of a draw system
             * propagates, after endFrame().
             * @return 0 (also when nothing is drawn), 1 if init() was not called.
             */
            int render();

            /**
             * @brief Runs the main loop until stop() is called, an AppExit is
             *        sent, the window is closed (unless setQuitOnWindowClose(false)),
             *        or no scene is left; then exits the remaining scenes.
             *
             * Each frame: polls the platform, if any, which writes its events;
             * a WindowResized resizes the RenderService (the last size of the
             * frame), a WindowCloseRequested ends the loop before the frame when
             * quitOnWindowClose(); then step(), then render(); an AppExit sent
             * during the frame ends the loop after it. The events sent before
             * run() starts are not taken as a quit or a resize.
             *
             * Each frame's dt is the real time since the previous frame, capped
             * by maxFrameTime(). With a target frame rate, the loop sleeps until
             * the next frame is due; a late frame is not caught up.
             * @return 0 on a normal exit, non-zero if init() was not called.
             */
            int run();

            /**
             * @brief Frames per second run() aims for (60 by default): after
             *        each frame it sleeps until the next one is due. 0: no limit,
             *        the loop runs as fast as it can (and keeps a core busy).
             *
             * Only run() uses it: step() never sleeps, since a host that drives
             * the frames itself (the editor) has its own pace.
             * @return false (nothing changed) when fps is negative, NaN or infinite.
             */
            bool setTargetFrameRate(double fps);
            double targetFrameRate() const { return _targetFrameRate; }

            /**
             * @brief Longest dt run() gives a frame, in seconds (0.25 by default).
             *        After a long pause (debugger, window moved), the next frame
             *        gets this dt instead of the whole pause. 0: no cap.
             *
             * Only run() uses it: step() passes its dt as it is.
             * @return false (nothing changed) when seconds is negative, NaN or infinite.
             */
            bool setMaxFrameTime(double seconds);
            double maxFrameTime() const { return _maxFrameTime; }

            /**
             * @brief Gives the engine the window's events (non-owning; null:
             *        none). The platform must outlive its use by run().
             */
            void setPlatform(IPlatform* platform) { _platform = platform; }
            IPlatform* platform() const { return _platform; }

            /**
             * @brief Whether run() quits when the window is asked to close
             *        (true by default). A game that wants to handle the close
             *        itself ("save before quitting?") turns it off, typically in
             *        its install(), then reads WindowCloseRequested and sends
             *        AppExit when it is done.
             */
            void setQuitOnWindowClose(bool quit) { _quitOnWindowClose = quit; }
            bool quitOnWindowClose() const { return _quitOnWindowClose; }

            /**
             * @brief Asks the main loop to end after the current frame.
             * @return 0.
             */
            int stop();

            /**
             * @brief Ends the engine: exits and destroys every scene, then every
             *        service (event queues included). init() is needed again
             *        before run() / step().
             * @return 0.
             */
            int shutdown();

            /** @brief The scene stack driven by run() and step(). */
            SceneManager& scenes() { return _scenes; }

            /** @brief The services shared by every scene. */
            Services& services() { return _services; }

            /**
             * @brief Constructs (or replaces) a service and injects it into the
             *        scenes already on the stack. Scenes pushed later get it too.
             * @return Reference to the service.
             */
            template<typename T, typename... Params>
            T& addService(Params&&... params) {
                T& service = _services.set<T>(std::forward<Params>(params)...);
                _scenes.forEach([this](Scene& scene) { _services.injectInto(scene.registry()); });
                return service;
            }

            /**
             * @brief Adds the queue of the events of type T, as a service
             *        (Events<T>), and has it aged at the end of every step().
             *        A queue already there (even one added with addService) is
             *        kept as it is, with its events, and is aged from now on.
             *
             * A game adds its own in its install(): engine.addEvents<PlayerDied>().
             * Its systems reach it with getService<Events<T>>(registry).
             * @return The queue.
             */
            template<typename T>
            Events<T>& addEvents() {
                Events<T>& events = _services.has<Events<T>>() ? _services.get<Events<T>>()
                                                               : addService<Events<T>>();
                // Found again by type at each step: the queue may be replaced with addService.
                _ageEvents.try_emplace(std::type_index(typeid(T)), [this] {
                    if (_services.has<Events<T>>())
                        _services.get<Events<T>>().update();
                });
                return events;
            }

            /** @throws std::out_of_range when addEvents<T>() was not called (init() adds the engine's). */
            template<typename T>
            [[nodiscard]] Events<T>& events() { return _services.get<Events<T>>(); }

        private:
            void collectInput();
            void applySceneRequests();

            // Declared before the scenes: destroyed after them, so a scene can
            // still use a service in onExit().
            Services _services;
            SceneManager _scenes;
            IPlatform* _platform = nullptr;
            // One per event type given to addEvents(): calls its queue's update().
            std::unordered_map<std::type_index, std::function<void()>> _ageEvents;
            // Where step() stopped folding the raw input events into Input.
            EventReader<KeyInput> _keyInputs;
            EventReader<MouseButtonInput> _buttonInputs;
            EventReader<MouseMoved> _mouseMoves;
            bool _initialized = false;
            bool _running = false;
            bool _quitOnWindowClose = true;
            double _targetFrameRate = 60.0;
            double _maxFrameTime = 0.25;
    };
}
