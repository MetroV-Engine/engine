#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace metrov {
    /**
     * @brief Scene changes asked from inside the game: a service of the Engine
     *        (added by init()), reached from a system with
     *        getService<SceneRequests>(registry).
     *
     * A system cannot change the scene stack on the spot: popping its own
     * scene during its update would destroy the system that is running. It
     * writes a request instead; Engine::step() applies the requests after the
     * scenes' update, when no scene is running, in the order they were made.
     *
     * Scenes are named by their id in the SceneManager's registry. An id that
     * cannot be created (unknown, or a scene file that does not load) changes
     * nothing: the request is reported on std::cerr and sent as a
     * SceneRequestFailed event (below).
     *
     * @code
     * getService<SceneRequests>(registry).replaceWith("level2");
     * @endcode
     */
    class SceneRequests {
        public:
            enum class Kind {
                Push,          ///< push(id)
                Pop,           ///< pop()
                ReplaceWith,   ///< replaceWith(id)
                PopAll,        ///< popAll()
            };

            struct Request {
                Kind kind;
                std::string id;   ///< empty for Pop and PopAll

                friend bool operator==(const Request&, const Request&) = default;
            };

            /** @brief Pushes the scene `id` above the others (an overlay, a menu...). */
            void push(std::string id) { _pending.push_back({Kind::Push, std::move(id)}); }

            /** @brief Pops the scene on top. With no scene left, run() ends. */
            void pop() { _pending.push_back({Kind::Pop, {}}); }

            /**
             * @brief Pops the scene on top and pushes `id` in its place (the
             *        next level). When `id` cannot be created, nothing is popped.
             */
            void replaceWith(std::string id) { _pending.push_back({Kind::ReplaceWith, std::move(id)}); }

            /** @brief Pops every scene: run() ends after this frame. A push asked after it still happens. */
            void popAll() { _pending.push_back({Kind::PopAll, {}}); }

            /** @brief The requests not applied yet, oldest first. */
            [[nodiscard]] const std::vector<Request>& pending() const noexcept { return _pending; }
            [[nodiscard]] bool empty() const noexcept { return _pending.empty(); }
            [[nodiscard]] std::size_t size() const noexcept { return _pending.size(); }

            /** @brief Drops the requests not applied yet. */
            void cancel() { _pending.clear(); }

            /**
             * @brief Hands over the requests not applied yet and empties the
             *        list. The Engine calls it to apply them; a request made
             *        while they are applied (in a scene's onEnter()) waits for
             *        the next step.
             */
            [[nodiscard]] std::vector<Request> take() {
                std::vector<Request> requests;
                requests.swap(_pending);
                return requests;
            }

        private:
            std::vector<Request> _pending;
    };

    /**
     * @brief A scene request that changed nothing: its scene could not be
     *        created (unknown id, a scene file that does not load). Sent by
     *        Engine::step() when it applies the request; its queue is added
     *        by Engine::init(). A menu reads it to show "level not found".
     */
    struct SceneRequestFailed {
        SceneRequests::Request request;
    };
}
