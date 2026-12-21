#include "Engine/Rendering/DrawSystems/WorldDraw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "Engine/Rendering/RenderService.hpp"
#include "Renderer/IRenderer.hpp"

namespace metrov {
    namespace {
        constexpr std::array Layers{DrawLayer::Background, DrawLayer::Game, DrawLayer::Foreground};

        // Scales then turns `point` (clockwise, y down) about the origin, then moves it to `origin`.
        gfx::Vec2 place(gfx::Vec2 point, const Transform& transform) {
            const float x = point.x * transform.scale.x;
            const float y = point.y * transform.scale.y;
            const float c = std::cos(transform.rotation);
            const float s = std::sin(transform.rotation);
            return gfx::Vec2{transform.position.x + x * c - y * s, transform.position.y + x * s + y * c};
        }

        void drawCircles(ECS::Registry& registry, gfx::IRenderer& renderer, DrawLayer layer) {
            for (auto [entity, transform, circle] : registry.view<Transform, CircleShape>()) {
                (void)entity;
                const float radius =
                    circle.radius * std::max(std::fabs(transform.scale.x), std::fabs(transform.scale.y));
                if (circle.layer != layer || !(radius > 0.0f))
                    continue;
                renderer.drawCircle({transform.position, radius, circle.color, 0, toGfxLayer(layer),
                                     toGfxSpace(circle.screenSpace)});
            }
        }

        void drawPolygons(ECS::Registry& registry, gfx::IRenderer& renderer, DrawLayer layer) {
            std::vector<gfx::Vec2> points;
            for (auto [entity, transform, polygon] : registry.view<Transform, PolygonShape>()) {
                (void)entity;
                if (polygon.layer != layer || polygon.points.size() < 3)
                    continue;
                points.clear();
                for (const gfx::Vec2& point : polygon.points)
                    points.push_back(place(point, transform));
                renderer.drawPolygon({points, polygon.color, toGfxLayer(layer), toGfxSpace(polygon.screenSpace)});
            }
        }

        void drawRects(ECS::Registry& registry, gfx::IRenderer& renderer, DrawLayer layer) {
            for (auto [entity, transform, rect] : registry.view<Transform, RectShape>()) {
                (void)entity;
                const float width = rect.size.x * transform.scale.x;
                const float height = rect.size.y * transform.scale.y;
                if (rect.layer != layer || width == 0.0f || height == 0.0f)
                    continue;
                const gfx::Layer gfxLayer = toGfxLayer(layer);
                const gfx::Space space = toGfxSpace(rect.screenSpace);
                if (transform.rotation == 0.0f) {
                    // A negative scale mirrors the rectangle about its corner.
                    const float x = std::min(transform.position.x, transform.position.x + width);
                    const float y = std::min(transform.position.y, transform.position.y + height);
                    renderer.drawRect({gfx::Rect{x, y, std::fabs(width), std::fabs(height)}, rect.color, gfxLayer, space});
                    continue;
                }
                const std::array<gfx::Vec2, 4> corners{
                    place({0.0f, 0.0f}, transform), place({rect.size.x, 0.0f}, transform),
                    place({rect.size.x, rect.size.y}, transform), place({0.0f, rect.size.y}, transform)};
                renderer.drawQuad({corners, rect.color, gfxLayer, space});
            }
        }

        // The frame's place in the sheet, in pixels; w = h = 0 for the whole texture.
        gfx::Rect frameSource(const Sprite& sprite, gfx::Vec2 textureSize) {
            if (!(sprite.frameSize.x > 0.0f) || !(sprite.frameSize.y > 0.0f))
                return gfx::Rect{};
            const int columns = std::max(1, static_cast<int>(textureSize.x / sprite.frameSize.x));
            const int frame = std::max(0, sprite.frame);
            return gfx::Rect{static_cast<float>(frame % columns) * sprite.frameSize.x,
                             static_cast<float>(frame / columns) * sprite.frameSize.y, sprite.frameSize.x,
                             sprite.frameSize.y};
        }

        void drawSprites(ECS::Registry& registry, gfx::IRenderer& renderer, TextureCache& textures, DrawLayer layer) {
            for (auto [entity, transform, sprite] : registry.view<Transform, Sprite>()) {
                (void)entity;
                if (sprite.layer != layer)
                    continue;
                const gfx::TextureHandle texture = textures.get(sprite.texture);
                if (texture == gfx::TextureHandle::Invalid)
                    continue;
                const gfx::Rect source = frameSource(sprite, renderer.textureSize(texture));
                const gfx::Vec2 frame = source.w > 0.0f ? gfx::Vec2{source.w, source.h} : renderer.textureSize(texture);
                const gfx::Vec2 size = sprite.size.x > 0.0f && sprite.size.y > 0.0f ? sprite.size : frame;
                const float width = size.x * std::fabs(transform.scale.x);
                const float height = size.y * std::fabs(transform.scale.y);
                if (width == 0.0f || height == 0.0f)
                    continue;
                gfx::SpriteDraw draw;
                draw.texture = texture;
                draw.source = source;
                draw.dest = gfx::Rect{transform.position.x - width * sprite.anchor.x,
                                      transform.position.y - height * sprite.anchor.y, width, height};
                draw.rotation = transform.rotation;
                draw.flipX = sprite.flipX;
                draw.tint = sprite.tint;
                draw.layer = toGfxLayer(layer);
                draw.space = toGfxSpace(sprite.screenSpace);
                renderer.drawSprite(draw);
            }
        }

        void drawTexts(ECS::Registry& registry, gfx::IRenderer& renderer, const gfx::Font* font, DrawLayer layer) {
            if (font == nullptr)
                return;
            for (auto [entity, transform, text] : registry.view<Transform, Text>()) {
                (void)entity;
                if (text.layer != layer || text.text.empty())
                    continue;
                gfx::TextDraw draw;
                draw.font = font;
                draw.text = text.text;
                draw.position = transform.position;
                draw.color = text.color;
                draw.layer = toGfxLayer(layer);
                draw.space = toGfxSpace(text.screenSpace);
                renderer.drawText(draw);
            }
        }
    }

    void WorldDraw::draw(ECS::Registry& registry, RenderService& render) {
        gfx::IRenderer& renderer = render.renderer();
        for (const DrawLayer layer : Layers) {
            drawCircles(registry, renderer, layer);
            drawPolygons(registry, renderer, layer);
            drawRects(registry, renderer, layer);
            drawSprites(registry, renderer, render.textures(), layer);
            drawTexts(registry, renderer, render.font(), layer);
        }
    }
}
