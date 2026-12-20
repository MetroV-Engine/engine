#pragma once

#include <string>

#include "ECS/ECS.hpp"
#include "Engine/Rendering/DrawPass.hpp"

namespace metrov {
    class RenderService;

    /**
     * @brief A world: its own registry, its systems, and the draw systems that
     *        draw it.
     */
    class Scene {
        public:
            explicit Scene(std::string name = "Scene") : _name(std::move(name)) {}
            virtual ~Scene() = default;

            Scene(const Scene&) = delete;
            Scene& operator=(const Scene&) = delete;

            const std::string& name() const { return _name; }
            ECS::Registry& registry() { return _registry; }
            ECS::SystemManager& systems() { return _systems; }
            DrawPass& drawPass() { return _drawPass; }

            /** @brief Runs every system of the scene. */
            virtual void update(double dt) { _systems.update(_registry, dt); }

            /**
             * @brief Draws the scene: runs its draw pass on its registry. Called
             *        by Engine::render() between beginFrame() and endFrame().
             *        Must not change the world.
             */
            virtual void draw(RenderService& render) { _drawPass.draw(_registry, render); }

            /** @brief Lifecycle, called by the SceneManager. */
            virtual void onEnter() {}
            virtual void onExit() {}
            virtual void onPause() {}
            virtual void onResume() {}

            /** @brief If true, the scene keeps updating when another scene is above it. */
            bool updatesWhenCovered = false;

        private:
            std::string _name;
            ECS::Registry _registry;
            ECS::SystemManager _systems;
            DrawPass _drawPass;
    };
}
