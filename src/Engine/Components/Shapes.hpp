#pragma once

#include <vector>

#include "Engine/Components/Graphics2D.hpp"

/**
 * @file
 * @brief Filled shapes, drawn at the entity's Transform by WorldDraw. The
 *        Transform's scale multiplies their size; its rotation turns a
 *        rectangle and a polygon about the Transform's position.
 */
namespace metrov {
    /** @brief A rectangle whose top-left corner is on the Transform's position. */
    struct RectShape {
        gfx::Vec2 size{100.0f, 100.0f};
        gfx::Color color{255, 255, 255, 255};
        DrawLayer layer = DrawLayer::Game;
        bool screenSpace = false;
    };

    /** @brief A disc centred on the Transform's position; scaled by the larger of the two scales. */
    struct CircleShape {
        float radius = 10.0f;
        gfx::Color color{255, 255, 255, 255};
        DrawLayer layer = DrawLayer::Game;
        bool screenSpace = false;
    };

    /** @brief A convex polygon: its points are relative to the Transform's position. Fewer than 3 points draw nothing. */
    struct PolygonShape {
        std::vector<gfx::Vec2> points;
        gfx::Color color{255, 255, 255, 255};
        DrawLayer layer = DrawLayer::Game;
        bool screenSpace = false;
    };
}

E_REFLECT(metrov::RectShape)
    E_FIELD(size, gfx::Vec2)
    E_FIELD(color, gfx::Color)
    E_FIELD(layer, metrov::DrawLayer)
    E_FIELD(screenSpace, bool)
E_END

E_REFLECT(metrov::CircleShape)
    E_FIELD(radius, float)
    E_FIELD(color, gfx::Color)
    E_FIELD(layer, metrov::DrawLayer)
    E_FIELD(screenSpace, bool)
E_END

E_REFLECT(metrov::PolygonShape)
    E_FIELD(points, std::vector<gfx::Vec2>)
    E_FIELD(color, gfx::Color)
    E_FIELD(layer, metrov::DrawLayer)
    E_FIELD(screenSpace, bool)
E_END
