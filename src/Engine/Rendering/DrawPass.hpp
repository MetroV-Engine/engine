#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Rendering/IDrawSystem.hpp"

namespace metrov {
    class RenderService;

    /**
     * @brief An ordered list of draw systems, called on a world: what a scene
     *        draws, and how a host draws a registry without any Engine.
     *
     * @code
     * DrawPass pass({"MyGame::BackgroundDraw", "MyGame::SpriteDraw"});
     * renderer.beginFrame(render.clearColor());
     * pass.draw(registry, render);
     * renderer.endFrame();
     * @endcode
     *
     * The pass never calls beginFrame() / endFrame(): the caller (Engine::render()
     * or the host) frames it.
     */
    class DrawPass {
        public:
            /** @brief Receives each problem met while building the pass. */
            using WarningHandler = std::function<void(const std::string& message)>;

            DrawPass() = default;

            /**
             * @brief Creates the named draw systems from the DrawSystemCatalog, in order.
             *
             * A name that cannot be created (empty, unknown, refused by the
             * catalog, or whose factory throws) is skipped with a warning.
             * @param onWarning Receives the warnings. Empty: they are printed on
             *        std::cerr, as "[draw] warning: ...".
             */
            explicit DrawPass(const std::vector<std::string>& names, WarningHandler onWarning = {});

            DrawPass(DrawPass&&) noexcept = default;
            DrawPass& operator=(DrawPass&&) noexcept = default;

            /**
             * @brief Creates the draw system named `name` and appends it.
             * @return false (nothing added, a warning given) when it cannot be created.
             */
            bool add(std::string_view name);

            /**
             * @brief Appends a draw system made by code.
             * @return false (nothing added, no warning) for a null draw system.
             */
            bool add(std::unique_ptr<IDrawSystem> system);

            /**
             * @brief Calls every draw system on the world, in order. Exceptions
             *        of a draw system propagate.
             */
            void draw(ECS::Registry& world, RenderService& render);

            /** @brief Names of the draw systems, in call order. */
            std::vector<std::string> names() const;

            std::size_t size() const { return _systems.size(); }
            bool empty() const { return _systems.empty(); }

        private:
            void warn(const std::string& message) const;

            std::vector<std::unique_ptr<IDrawSystem>> _systems;
            WarningHandler _onWarning;
    };
}
