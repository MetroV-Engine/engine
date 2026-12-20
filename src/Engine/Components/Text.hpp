#pragma once

#include <string>

#include "Engine/Components/Graphics2D.hpp"

namespace metrov {
    /**
     * @brief A line of text, drawn by WorldDraw with the RenderService's
     *        default font; nothing is drawn without a font. The Transform's
     *        position is the top-left of the text; its scale and rotation
     *        do not apply (the font has one size).
     */
    struct Text {
        std::string text;
        gfx::Color color{255, 255, 255, 255};
        DrawLayer layer = DrawLayer::Game;
        bool screenSpace = false;
    };
}

E_REFLECT(metrov::Text)
    E_FIELD(text, std::string)
    E_FIELD(color, gfx::Color)
    E_FIELD(layer, metrov::DrawLayer)
    E_FIELD(screenSpace, bool)
E_END
