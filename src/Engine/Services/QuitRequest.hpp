#pragma once

namespace metrov {
    /**
     * @brief Lets the game ask the engine to quit, from a system:
     *        getService<QuitRequest>(registry).request().
     *
     * A service of every initialized Engine (added by Engine::init()). run()
     * ends after the frame in which it was requested, as with stop(); a host
     * that drives its own loop (step() / render()) reads requested() itself.
     *
     * The request itself stays. What triggers it today is game code reading its
     * own keys (the demo's terminal); with the engine's input (#124), a game will
     * bind its quit action to an input of the engine instead.
     */
    class QuitRequest {
        public:
            /** @brief Asks the engine to quit after the current frame. */
            void request() { _requested = true; }

            /** @brief Whether request() was called since the last clear(). */
            bool requested() const { return _requested; }

            /** @brief Forgets the request (run() does it when it starts). */
            void clear() { _requested = false; }

        private:
            bool _requested = false;
    };
}
