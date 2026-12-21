#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Engine/Scenes/Scene.hpp"
#include "Engine/Scenes/SceneRegistry.hpp"

namespace metrov {
    /**
     * @brief A stack of scenes: the top one is active.
     */
    class SceneManager {
        public:
            ~SceneManager() { clear(); }

            /** @brief Pushes a scene. A null scene is ignored. */
            void push(std::unique_ptr<Scene> scene);

            /** @brief Ignored, like any null scene. Keeps push(nullptr) unambiguous. */
            void push(std::nullptr_t) {}

            /**
             * @brief Creates the scene registered under `id` and pushes it.
             * @return false (nothing pushed) when the id is unknown.
             */
            bool push(const std::string& id);

            void pop();
            void clear();

            /**
             * @brief Pops the top scene and pushes `scene` in its place: the
             *        scene below is not resumed in between (no onResume(), no
             *        onPause()). With an empty stack, it is a push. A null
             *        scene changes nothing.
             */
            void replace(std::unique_ptr<Scene> scene);

            /**
             * @brief Creates the scene registered under `id`, then replaces the
             *        top scene with it.
             * @return false (nothing popped, nothing pushed) when the id is
             *         unknown or its factory returned nothing.
             */
            bool replace(const std::string& id);

            /**
             * @brief Updates the scenes that run, from the top one down: the
             *        top scene, then the one below while each scene lets the
             *        update through (Scene::letsUpdateThrough). Top first, so a
             *        HUD sees the input before the level and can consume() it.
             */
            void update(double dt);

            /**
             * @brief Draws the scenes that show, from the lowest one up: the
             *        top scene and, below it, every scene reached while each
             *        lets the drawing through (Scene::letsDrawThrough).
             *        Nothing without a scene.
             */
            void draw(RenderService& render);

            /** @brief The factories used by push(id). */
            SceneRegistry& registry() { return _registry; }
            const SceneRegistry& registry() const { return _registry; }

            /**
             * @brief Sets a function called on every pushed scene before its
             *        onEnter() (the Engine uses it to inject its services).
             */
            void setInitializer(std::function<void(Scene&)> initializer) { _initializer = std::move(initializer); }

            /** @brief Calls `fn` on every scene, bottom to top. */
            void forEach(const std::function<void(Scene&)>& fn) const;

            Scene* top() const { return _scenes.empty() ? nullptr : _scenes.back().get(); }
            bool empty() const { return _scenes.empty(); }

        private:
            // Index of the lowest scene reached from the top through `letsThrough`.
            std::size_t lowestReached(bool Scene::*letsThrough) const;

            std::vector<std::unique_ptr<Scene>> _scenes;
            SceneRegistry _registry;
            std::function<void(Scene&)> _initializer;
    };
}
