#pragma once

#include "Engine/Components/Graphics2D.hpp"

namespace metrov {
    /**
     * @brief Where an entity is in the 2D world: the one position every
     *        engine component and system reads.
     *
     * - position: in world units (pixels at zoom 1), y down; in pixels of
     *   the screen for a component drawn in screen space.
     * - rotation: radians, clockwise.
     * - scale: multiplies the size of what is drawn (a sprite's size, a
     *   shape's size, radius and points); 1 by default.
     */
    struct Transform {
        gfx::Vec2 position;
        float rotation = 0.0f;
        gfx::Vec2 scale{1.0f, 1.0f};
    };
}

E_REFLECT(metrov::Transform)
    E_FIELD(position, gfx::Vec2)
    E_FIELD(rotation, float)
    E_FIELD(scale, gfx::Vec2)
E_END
