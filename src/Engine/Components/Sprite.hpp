#pragma once

#include <string>

#include "Engine/Components/Graphics2D.hpp"

namespace metrov {
    /**
     * @brief An image, or one frame of a sprite sheet, drawn at the entity's
     *        Transform by WorldDraw.
     *
     * - texture: asset name, loaded by the RenderService's TextureCache.
     * - frameSize: size of one frame in the sheet, in pixels; {0, 0} uses
     *   the whole texture. Frames are read left to right, then row by row:
     *   frame n is at column n % columns, row n / columns.
     * - size: size drawn at scale 1, in world units; {0, 0} draws the frame
     *   at its size in pixels.
     * - anchor: the point of the image put on the Transform's position, as
     *   a fraction of its size ({0.5, 0.5}: the centre; {0.5, 1}: the
     *   middle of the bottom edge).
     * - The Transform's rotation turns the image about its centre.
     */
    struct Sprite {
        std::string texture;
        int frame = 0;
        gfx::Vec2 frameSize;
        gfx::Vec2 size;
        gfx::Vec2 anchor{0.5f, 0.5f};
        bool flipX = false;
        gfx::Color tint{255, 255, 255, 255};
        DrawLayer layer = DrawLayer::Game;
        bool screenSpace = false;
    };
}

E_REFLECT(metrov::Sprite)
    E_FIELD(texture, std::string)
    E_FIELD(frame, int)
    E_FIELD(frameSize, gfx::Vec2)
    E_FIELD(size, gfx::Vec2)
    E_FIELD(anchor, gfx::Vec2)
    E_FIELD(flipX, bool)
    E_FIELD(tint, gfx::Color)
    E_FIELD(layer, metrov::DrawLayer)
    E_FIELD(screenSpace, bool)
E_END
