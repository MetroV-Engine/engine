#pragma once

#include <iostream>
#include <utility>

#include "Engine/Platform/IPlatform.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Engine/Scenes/SceneManager.hpp"
#include "Engine/Services/QuitRequest.hpp"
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
             *        Adds the QuitRequest service, if there is none yet.
             * @return 0 on success, non-zero on failure.
             */
            int init();

            /**
             * @brief Runs one frame: updates the scenes with `dt` seconds.
             * @return 0 on success (also when no scene is left), 1 if init() was
             *         not called or `dt` is negative or NaN (nothing is updated).
             */
            int step(double dt);

            /**
             * @brief Draws one frame: the scene on top of the stack, through the
             *        RenderService's renderer.
             *
             * beginFrame(clearColor()), the top scene's draw(), endFrame(). The
             * scenes below the top one are not drawn. Never updates anything.
             * Without a RenderService or without a scene, does nothing (a
             * headless game keeps working). An exception of a draw system
             * propagates, after endFrame().
             * @return 0 (also when nothing is drawn), 1 if init() was not called.
             */
            int render();

            /**
             * @brief Runs the main loop until stop() is called, the game requests
             *        to quit (QuitRequest), the platform reports a quit request,
             *        or no scene is left; then exits the remaining scenes.
             *
             * Each frame: polls the platform, if any (a quit request ends the
             * loop before the frame; a new window size resizes the
             * RenderService), then step(), then render(). The QuitRequest is
             * cleared when run() starts.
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
             * @brief Asks the main loop to end after the current frame.
             * @return 0.
             */
            int stop();

            /**
             * @brief Ends the engine: exits and destroys every scene, then every
             *        service. init() is needed again before run() / step().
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

        private:
            // Declared before the scenes: destroyed after them, so a scene can
            // still use a service in onExit().
            Services _services;
            SceneManager _scenes;
            IPlatform* _platform = nullptr;
            bool _initialized = false;
            bool _running = false;
            double _targetFrameRate = 60.0;
            double _maxFrameTime = 0.25;
    };
}
