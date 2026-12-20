#pragma once

#include <cstdint>

#include "ECS/Reflection/Descriptor.hpp"
#include "ECS/Reflection/TypeRegistry.hpp"   // defines the registration E_REFLECT calls
#include "Renderer/RendererTypes.hpp"

/**
 * @file
 * @brief The types shared by the engine's 2D components: the renderer's
 *        gfx::Vec2 and gfx::Color, reflected so a scene file and the
 *        Inspector can read them, and the DrawLayer of a drawn component.
 *
 * Colors are bytes, 0 to 255, as the renderer draws them.
 */
namespace metrov {
    /**
     * @brief Where a drawn component goes: Background first, Foreground last.
     *        Within a layer, the order of submission decides (see WorldDraw).
     *
     * Stored as a number in the scene files: 0, 1, 2.
     */
    enum class DrawLayer : uint8_t {
        Background,
        Game,
        Foreground,
    };

    /** @brief The renderer's layer of a DrawLayer; a value out of range is Game. */
    constexpr gfx::Layer toGfxLayer(DrawLayer layer) {
        switch (layer) {
            case DrawLayer::Background: return gfx::Layer::Background;
            case DrawLayer::Foreground: return gfx::Layer::Foreground;
            case DrawLayer::Game:
            default: return gfx::Layer::Game;
        }
    }

    /** @brief The renderer's space: the screen (ignores the camera) or the world. */
    constexpr gfx::Space toGfxSpace(bool screenSpace) {
        return screenSpace ? gfx::Space::Screen : gfx::Space::World;
    }
}

E_REFLECT(gfx::Vec2)
    E_FIELD(x, float)
    E_FIELD(y, float)
E_END

E_REFLECT(gfx::Color)
    E_FIELD(r, uint8_t)
    E_FIELD(g, uint8_t)
    E_FIELD(b, uint8_t)
    E_FIELD(a, uint8_t)
E_END
