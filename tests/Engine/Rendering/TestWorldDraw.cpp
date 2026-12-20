#include <boost/ut.hpp>

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include "Engine/Rendering/DrawSystems/CameraDraw.hpp"
#include "Engine/Rendering/DrawSystems/WorldDraw.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Renderer/NullRenderer/NullRenderer.hpp"

using namespace boost::ut;
using namespace metrov;
using Kind = gfx::NullRenderer::Recorded::Kind;

namespace {
    const std::string Assets = ENGINE_TEST_ASSETS_DIR;
    const std::string Sheet = "bongo_repos_spritesheet.png";
    const std::string FontFile = "DejaVuSans.ttf";

    bool near(float a, float b) { return std::fabs(a - b) < 1e-3f; }
    bool near(gfx::Vec2 a, gfx::Vec2 b) { return near(a.x, b.x) && near(a.y, b.y); }

    // A world drawn by WorldDraw on a NullRenderer, which records every draw.
    struct Fixture {
        gfx::NullRenderer renderer{640, 480};
        RenderService render{renderer, Assets};
        ECS::Registry world;
        WorldDraw draw;

        ECS::Entity add(Transform transform = {}) {
            const ECS::Entity entity = world.spawnEntity();
            world.addComponent(entity, transform);
            return entity;
        }
        const std::vector<gfx::NullRenderer::Recorded>& run() {
            renderer.clearRecorded();
            renderer.beginFrame(gfx::Color{});   // the NullRenderer records draws inside a frame only
            draw.draw(world, render);
            renderer.endFrame();
            return renderer.recorded();
        }
        gfx::Vec2 sheetSize() { return renderer.textureSize(render.textures().get(Sheet)); }
    };
}

void run_world_draw_tests() {
    "WorldDraw is named metrov::WorldDraw"_test = [] {
        expect(WorldDraw{}.name() == "metrov::WorldDraw");
    };

    "an empty world draws nothing"_test = [] {
        Fixture f;
        expect(f.run().empty());
    };

    "a component without a Transform is not drawn"_test = [] {
        Fixture f;
        const ECS::Entity entity = f.world.spawnEntity();
        f.world.addComponent(entity, RectShape{});
        f.world.addComponent(entity, CircleShape{});
        expect(f.run().empty());
    };

    // ---- rectangles

    "a rectangle is drawn from its top-left corner, at its size times the scale"_test = [] {
        Fixture f;
        const ECS::Entity e = f.add({{10.0f, 20.0f}, 0.0f, {2.0f, 3.0f}});
        f.world.addComponent(e, RectShape{{5.0f, 4.0f}, {1, 2, 3, 4}, DrawLayer::Foreground, true});
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(drawn[0].kind == Kind::Rect);
        expect(near(drawn[0].rect.dest.x, 10.0f) && near(drawn[0].rect.dest.y, 20.0f));
        expect(near(drawn[0].rect.dest.w, 10.0f) && near(drawn[0].rect.dest.h, 12.0f));
        expect(drawn[0].rect.color.r == 1 && drawn[0].rect.color.a == 4);
        expect(drawn[0].rect.layer == gfx::Layer::Foreground);
        expect(drawn[0].rect.space == gfx::Space::Screen);
    };

    "a negative scale mirrors a rectangle about its corner"_test = [] {
        Fixture f;
        f.world.addComponent(f.add({{10.0f, 10.0f}, 0.0f, {-1.0f, 1.0f}}), RectShape{{4.0f, 2.0f}});
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(near(drawn[0].rect.dest.x, 6.0f));
        expect(near(drawn[0].rect.dest.w, 4.0f));
    };

    "a turned rectangle is drawn as a quad turned about its corner"_test = [] {
        Fixture f;
        const float quarter = std::numbers::pi_v<float> / 2.0f;
        f.world.addComponent(f.add({{100.0f, 100.0f}, quarter, {1.0f, 1.0f}}), RectShape{{10.0f, 4.0f}});
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(drawn[0].kind == Kind::Quad);
        const auto& corners = drawn[0].quad.corners;
        expect(near(corners[0], {100.0f, 100.0f}));
        expect(near(corners[1], {100.0f, 110.0f}));   // clockwise, y down: +x turns to +y
        expect(near(corners[2], {96.0f, 110.0f}));
        expect(near(corners[3], {96.0f, 100.0f}));
    };

    "a rectangle of zero size, or at scale 0, draws nothing"_test = [] {
        Fixture f;
        f.world.addComponent(f.add(), RectShape{{0.0f, 10.0f}});
        f.world.addComponent(f.add({{0, 0}, 0.0f, {1.0f, 0.0f}}), RectShape{{10.0f, 10.0f}});
        expect(f.run().empty());
    };

    // ---- circles

    "a circle is centred on the Transform, its radius times the larger scale"_test = [] {
        Fixture f;
        f.world.addComponent(f.add({{5.0f, 6.0f}, 0.0f, {2.0f, -3.0f}}), CircleShape{4.0f, {9, 9, 9, 9}, DrawLayer::Background});
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(drawn[0].kind == Kind::Circle);
        expect(near(drawn[0].circle.center, {5.0f, 6.0f}));
        expect(near(drawn[0].circle.radius, 12.0f));
        expect(drawn[0].circle.layer == gfx::Layer::Background);
        expect(drawn[0].circle.space == gfx::Space::World);
    };

    "a circle of radius 0 or negative draws nothing"_test = [] {
        Fixture f;
        f.world.addComponent(f.add(), CircleShape{0.0f});
        f.world.addComponent(f.add(), CircleShape{-5.0f});
        expect(f.run().empty());
    };

    // ---- polygons

    "a polygon's points are scaled, turned and moved to the Transform"_test = [] {
        Fixture f;
        const float half = std::numbers::pi_v<float>;
        f.world.addComponent(f.add({{50.0f, 50.0f}, half, {2.0f, 2.0f}}),
                             PolygonShape{{{0, 0}, {10, 0}, {0, 5}}, {1, 1, 1, 1}, DrawLayer::Game, true});
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(drawn[0].kind == Kind::Polygon);
        expect((drawn[0].polygonPoints.size() == 3_ul) >> fatal);
        expect(near(drawn[0].polygonPoints[0], {50.0f, 50.0f}));
        expect(near(drawn[0].polygonPoints[1], {30.0f, 50.0f}));   // a half turn
        expect(near(drawn[0].polygonPoints[2], {50.0f, 40.0f}));
        expect(drawn[0].polygon.space == gfx::Space::Screen);
    };

    "a polygon of fewer than 3 points draws nothing"_test = [] {
        Fixture f;
        f.world.addComponent(f.add(), PolygonShape{{{0, 0}, {1, 1}}});
        f.world.addComponent(f.add(), PolygonShape{});
        expect(f.run().empty());
    };

    // ---- sprites

    "a sprite with no frame size draws the whole texture at its size, centred"_test = [] {
        Fixture f;
        Sprite sprite;
        sprite.texture = Sheet;
        f.world.addComponent(f.add({{100.0f, 100.0f}}), sprite);
        const auto& drawn = f.run();
        const gfx::Vec2 size = f.sheetSize();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(drawn[0].kind == Kind::Sprite);
        expect(drawn[0].sprite.texture != gfx::TextureHandle::Invalid);
        expect(drawn[0].sprite.source.w == 0.0_f);   // the whole texture
        expect(near(drawn[0].sprite.dest.w, size.x) && near(drawn[0].sprite.dest.h, size.y));
        expect(near(drawn[0].sprite.dest.x, 100.0f - size.x / 2.0f));
        expect(near(drawn[0].sprite.dest.y, 100.0f - size.y / 2.0f));
    };

    "a sprite's frames are read left to right, then row by row"_test = [] {
        Fixture f;
        const gfx::Vec2 sheet = f.sheetSize();
        const float frameWidth = sheet.x / 4.0f;   // 4 columns
        Sprite sprite;
        sprite.texture = Sheet;
        sprite.frameSize = {frameWidth, sheet.y / 2.0f};
        sprite.frame = 5;   // second row, second column
        f.world.addComponent(f.add(), sprite);
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(near(drawn[0].sprite.source.x, frameWidth));
        expect(near(drawn[0].sprite.source.y, sheet.y / 2.0f));
        expect(near(drawn[0].sprite.source.w, frameWidth));
        expect(near(drawn[0].sprite.dest.w, frameWidth));   // drawn at the frame's size
    };

    "a negative frame is the first one; a frame wider than the texture is one column"_test = [] {
        Fixture f;
        const gfx::Vec2 sheet = f.sheetSize();
        Sprite sprite;
        sprite.texture = Sheet;
        sprite.frameSize = {sheet.x * 2.0f, 10.0f};
        sprite.frame = 3;
        f.world.addComponent(f.add(), sprite);
        sprite.frame = -4;
        sprite.frameSize = {16.0f, 16.0f};
        f.world.addComponent(f.add(), sprite);
        const auto& drawn = f.run();
        expect((drawn.size() == 2_ul) >> fatal);
        expect(near(drawn[0].sprite.source.x, 0.0f));
        expect(near(drawn[0].sprite.source.y, 30.0f));   // row 3 of a one-column sheet
        expect(near(drawn[1].sprite.source.x, 0.0f) && near(drawn[1].sprite.source.y, 0.0f));
    };

    "a sprite's size, anchor, scale, rotation, flip, tint, layer and space are applied"_test = [] {
        Fixture f;
        Sprite sprite;
        sprite.texture = Sheet;
        sprite.size = {40.0f, 20.0f};
        sprite.anchor = {0.5f, 1.0f};
        sprite.flipX = true;
        sprite.tint = {1, 2, 3, 4};
        sprite.layer = DrawLayer::Background;
        sprite.screenSpace = true;
        f.world.addComponent(f.add({{100.0f, 100.0f}, 0.5f, {-2.0f, 1.0f}}), sprite);
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        const gfx::SpriteDraw& d = drawn[0].sprite;
        expect(near(d.dest.w, 80.0f) && near(d.dest.h, 20.0f));   // the scale's size, never negative
        expect(near(d.dest.x, 60.0f) && near(d.dest.y, 80.0f));   // the bottom middle on the Transform
        expect(d.rotation == 0.5_f);
        expect(d.flipX);
        expect(d.tint.r == 1 && d.tint.a == 4);
        expect(d.layer == gfx::Layer::Background);
        expect(d.space == gfx::Space::Screen);
    };

    "a sprite whose texture cannot be loaded, or at scale 0, draws nothing"_test = [] {
        Fixture f;
        Sprite missing;
        missing.texture = "missing.png";
        f.world.addComponent(f.add(), missing);
        f.world.addComponent(f.add(), Sprite{});   // no texture
        Sprite flat;
        flat.texture = Sheet;
        f.world.addComponent(f.add({{0, 0}, 0.0f, {0.0f, 1.0f}}), flat);
        expect(f.run().empty());
    };

    // ---- texts

    "a text is drawn with the default font at the Transform"_test = [] {
        Fixture f;
        expect(f.render.loadFont(FontFile, 16.0f) >> fatal);
        f.world.addComponent(f.add({{7.0f, 8.0f}}), Text{"Hello", {5, 6, 7, 8}, DrawLayer::Foreground, true});
        const auto& drawn = f.run();
        expect((drawn.size() == 1_ul) >> fatal);
        expect(drawn[0].kind == Kind::Text);
        expect(drawn[0].textContent == "Hello");
        expect(near(drawn[0].text.position, {7.0f, 8.0f}));
        expect(drawn[0].text.color.r == 5);
        expect(drawn[0].text.layer == gfx::Layer::Foreground);
        expect(drawn[0].text.space == gfx::Space::Screen);
    };

    "a text without a font, or empty, draws nothing"_test = [] {
        Fixture f;
        f.world.addComponent(f.add(), Text{"no font"});
        expect(f.run().empty());
        expect(f.render.loadFont(FontFile, 16.0f) >> fatal);
        f.world.addComponent(f.add(), Text{""});
        expect(f.run().size() == 1_ul);   // only "no font", now that there is one
    };

    // ---- order

    "layers are drawn Background, Game, Foreground; within one, circles, polygons, rects, sprites, texts"_test = [] {
        Fixture f;
        expect(f.render.loadFont(FontFile, 16.0f) >> fatal);
        Sprite sprite;
        sprite.texture = Sheet;
        f.world.addComponent(f.add(), Text{"t"});
        f.world.addComponent(f.add(), sprite);
        f.world.addComponent(f.add(), RectShape{});
        f.world.addComponent(f.add(), PolygonShape{{{0, 0}, {1, 0}, {0, 1}}});
        f.world.addComponent(f.add(), CircleShape{});
        f.world.addComponent(f.add(), RectShape{{1, 1}, {}, DrawLayer::Foreground});
        f.world.addComponent(f.add(), RectShape{{1, 1}, {}, DrawLayer::Background});
        const auto& drawn = f.run();
        std::vector<Kind> kinds;
        for (const auto& record : drawn)
            kinds.push_back(record.kind);
        expect(kinds == std::vector<Kind>{Kind::Rect, Kind::Circle, Kind::Polygon, Kind::Rect, Kind::Sprite, Kind::Text,
                                          Kind::Rect});
        expect(drawn.front().rect.layer == gfx::Layer::Background);
        expect(drawn.back().rect.layer == gfx::Layer::Foreground);
    };
}

void run_camera_draw_tests() {
    "CameraDraw is named metrov::CameraDraw"_test = [] {
        expect(CameraDraw{}.name() == "metrov::CameraDraw");
    };

    "findCamera gives the Camera entity's position and zoom"_test = [] {
        ECS::Registry world;
        const ECS::Entity e = world.spawnEntity();
        world.addComponent(e, Transform{{30.0f, 40.0f}});
        world.addComponent(e, Camera{2.0f});
        const auto camera = findCamera(world);
        expect((camera.has_value()) >> fatal);
        expect(camera->center.x == 30.0_f && camera->center.y == 40.0_f);
        expect(camera->zoom == 2.0_f);
    };

    "findCamera finds nothing without a Camera, or a Camera without a Transform"_test = [] {
        ECS::Registry world;
        expect(!findCamera(world).has_value());
        world.addComponent(world.spawnEntity(), Camera{});
        world.addComponent(world.spawnEntity(), Transform{});
        expect(!findCamera(world).has_value());
    };

    "CameraDraw sets the renderer's camera"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        ECS::Registry world;
        const ECS::Entity e = world.spawnEntity();
        world.addComponent(e, Transform{{5.0f, 6.0f}});
        world.addComponent(e, Camera{3.0f});
        CameraDraw{}.draw(world, render);
        expect(renderer.camera().center.x == 5.0_f);
        expect(renderer.camera().zoom == 3.0_f);
    };

    "CameraDraw without a Camera leaves the renderer's camera as it is"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, Assets);
        renderer.setCamera(gfx::Camera2D{{1.0f, 2.0f}, 4.0f});
        ECS::Registry world;
        CameraDraw{}.draw(world, render);
        expect(renderer.camera().center.x == 1.0_f);
        expect(renderer.camera().zoom == 4.0_f);
    };
}
