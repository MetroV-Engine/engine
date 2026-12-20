#pragma once

#include <string>

#include "ECS/ECS.hpp"

namespace metrov {
    class RenderService;

    /**
     * @brief Draws part of a world through the RenderService's renderer.
     *
     * Not an ECS::ISystem: the ECS does not know the renderer, and a world is
     * drawn even when its systems do not run (the editor draws its edited
     * document while stopped). A DrawPass creates draw systems by name from the
     * DrawSystemCatalog (E_DRAW_SYSTEM) and calls them in order, between the
     * host's beginFrame() and endFrame().
     *
     * **Drawing never changes the world**: a draw system reads components and
     * calls the renderer; game logic belongs to the update systems. The registry
     * is not const only because reading views needs it.
     *
     * The camera is set by the draw systems (renderer().setCamera()). A host may
     * call setCamera() again after the pass and before endFrame() to override it
     * (the editor's free camera): the camera set last applies to the frame.
     */
    class IDrawSystem {
        public:
            virtual ~IDrawSystem() = default;

            /** @brief Draws the world with the service's renderer, textures and font. */
            virtual void draw(ECS::Registry& world, RenderService& render) = 0;

            /** @brief Name in the DrawSystemCatalog, as written in scene files. */
            virtual std::string name() const = 0;
    };
}
