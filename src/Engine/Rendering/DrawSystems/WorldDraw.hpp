#pragma once

#include <string>

#include "ECS/ECS.hpp"
#include "Engine/Components/Shapes.hpp"
#include "Engine/Components/Sprite.hpp"
#include "Engine/Components/Text.hpp"
#include "Engine/Components/Transform.hpp"
#include "Engine/Rendering/DrawSystemCatalog.hpp"
#include "Engine/Rendering/IDrawSystem.hpp"

namespace metrov {
    /**
     * @brief Draws the engine's 2D components of every entity that also has
     *        a Transform: the shapes, the sprites and the texts.
     *
     * Layer by layer (Background, Game, Foreground), and within a layer:
     * circles, polygons, rectangles, sprites, then texts. A game that uses
     * these components shows with no draw code of its own: its scene file
     * lists "metrov::CameraDraw" then "metrov::WorldDraw" in "drawSystems".
     *
     * Nothing is drawn for a sprite whose texture cannot be loaded, a shape
     * of zero size, a polygon of fewer than 3 points, a text without a font
     * or an empty text.
     */
    class WorldDraw final : public IDrawSystem {
        public:
            void draw(ECS::Registry& registry, RenderService& render) override;
            std::string name() const override { return "metrov::WorldDraw"; }
    };
}

E_DRAW_SYSTEM(metrov::WorldDraw)
