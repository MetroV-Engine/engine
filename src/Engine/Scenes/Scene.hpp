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

            /**
             * @brief What this scene lets through to the scenes below it, when
             *        it is on the stack (an overlay). Both false by default:
             *        the scene hides and stops everything below.
             *
             * letsUpdateThrough: the scene below keeps updating (a HUD over
             * the level). letsDrawThrough: the scene below is drawn first,
             * then this one over it (a HUD, a pause menu over the frozen
             * level). It goes down the stack: below a scene that lets it
             * through, the next one decides in turn. A DataScene reads both
             * from its file ("letsUpdateThrough", "letsDrawThrough").
             */
            bool letsUpdateThrough = false;
            bool letsDrawThrough = false;

        private:
            std::string _name;
            ECS::Registry _registry;
            ECS::SystemManager _systems;
            DrawPass _drawPass;
    };
}
