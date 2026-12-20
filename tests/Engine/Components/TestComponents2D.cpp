#include <boost/ut.hpp>

#include <string>

#include "ECS/Reflection/TypeRegistry.hpp"
#include "Engine/Components/Components2D.hpp"
#include "Engine/Serialization/Serialization.hpp"

using namespace boost::ut;
using namespace metrov;
using ECS::reflect::Ref;

namespace {
    bool same(gfx::Vec2 a, gfx::Vec2 b) { return a.x == b.x && a.y == b.y; }
    bool same(gfx::Color a, gfx::Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

    // Writes `value` to text and reads it back into a default T.
    template<typename T>
    T roundTrip(T value) {
        const std::string text = serial::serialize(Ref::make(value));
        T back{};
        expect(serial::load(Ref::make(back), text)) << text;
        return back;
    }

    constexpr gfx::Color White{255, 255, 255, 255};
}

void run_components_2d_tests() {
    // ---- defaults

    "a new Transform is at the origin, unturned, at scale 1"_test = [] {
        const Transform transform;
        expect(same(transform.position, {0.0f, 0.0f}));
        expect(transform.rotation == 0.0_f);
        expect(same(transform.scale, {1.0f, 1.0f}));
    };

    "a new Sprite is the whole texture at its size, centred, white, in the world"_test = [] {
        const Sprite sprite;
        expect(sprite.texture.empty());
        expect(sprite.frame == 0);
        expect(same(sprite.frameSize, {0.0f, 0.0f}));
        expect(same(sprite.size, {0.0f, 0.0f}));
        expect(same(sprite.anchor, {0.5f, 0.5f}));
        expect(!sprite.flipX);
        expect(same(sprite.tint, White));
        expect(sprite.layer == DrawLayer::Game);
        expect(!sprite.screenSpace);
    };

    "new shapes and texts are white, on the Game layer, in the world"_test = [] {
        const RectShape rect;
        const CircleShape circle;
        const PolygonShape polygon;
        const Text text;
        expect(same(rect.size, {100.0f, 100.0f}));
        expect(circle.radius == 10.0_f);
        expect(polygon.points.empty());
        expect(text.text.empty());
        expect(same(rect.color, White) && same(circle.color, White) && same(polygon.color, White) && same(text.color, White));
        expect(rect.layer == DrawLayer::Game && circle.layer == DrawLayer::Game);
        expect(polygon.layer == DrawLayer::Game && text.layer == DrawLayer::Game);
        expect(!rect.screenSpace && !circle.screenSpace && !polygon.screenSpace && !text.screenSpace);
    };

    "a new Camera does not zoom"_test = [] {
        expect(Camera{}.zoom == 1.0_f);
    };

    // ---- layer and space

    "toGfxLayer keeps the order Background, Game, Foreground"_test = [] {
        expect(toGfxLayer(DrawLayer::Background) == gfx::Layer::Background);
        expect(toGfxLayer(DrawLayer::Game) == gfx::Layer::Game);
        expect(toGfxLayer(DrawLayer::Foreground) == gfx::Layer::Foreground);
    };

    "toGfxLayer gives Game for a value out of range"_test = [] {
        expect(toGfxLayer(static_cast<DrawLayer>(7)) == gfx::Layer::Game);
    };

    "toGfxSpace is the screen or the world"_test = [] {
        expect(toGfxSpace(true) == gfx::Space::Screen);
        expect(toGfxSpace(false) == gfx::Space::World);
    };

    // ---- registration

    "every 2D component is found by its name in the type registry"_test = [] {
        const auto& registry = ECS::reflect::TypeRegistry::instance();
        for (const char* name : {"metrov::Transform", "metrov::Sprite", "metrov::Camera", "metrov::RectShape",
                                 "metrov::CircleShape", "metrov::PolygonShape", "metrov::Text", "gfx::Vec2", "gfx::Color"})
            expect(registry.find(name) != nullptr) << name;
    };

    "the engine's draw systems are found by their name"_test = [] {
        expect(DrawSystemCatalog::instance().has("metrov::CameraDraw"));
        expect(DrawSystemCatalog::instance().has("metrov::WorldDraw"));
        expect(DrawSystemCatalog::instance().create("metrov::WorldDraw") != nullptr);
    };

    // ---- serialization round trip

    "a Transform survives a round trip"_test = [] {
        const Transform back = roundTrip(Transform{{12.5f, -3.0f}, 1.25f, {2.0f, 0.5f}});
        expect(same(back.position, {12.5f, -3.0f}));
        expect(back.rotation == 1.25_f);
        expect(same(back.scale, {2.0f, 0.5f}));
    };

    "a Sprite survives a round trip"_test = [] {
        Sprite sprite;
        sprite.texture = "hero.png";
        sprite.frame = 7;
        sprite.frameSize = {32.0f, 48.0f};
        sprite.size = {64.0f, 96.0f};
        sprite.anchor = {0.5f, 1.0f};
        sprite.flipX = true;
        sprite.tint = {10, 20, 30, 40};
        sprite.layer = DrawLayer::Foreground;
        sprite.screenSpace = true;
        const Sprite back = roundTrip(sprite);
        expect(back.texture == "hero.png");
        expect(back.frame == 7);
        expect(same(back.frameSize, {32.0f, 48.0f}));
        expect(same(back.size, {64.0f, 96.0f}));
        expect(same(back.anchor, {0.5f, 1.0f}));
        expect(back.flipX);
        expect(same(back.tint, {10, 20, 30, 40}));
        expect(back.layer == DrawLayer::Foreground);
        expect(back.screenSpace);
    };

    "a Camera survives a round trip"_test = [] {
        expect(roundTrip(Camera{2.5f}).zoom == 2.5_f);
    };

    "the shapes survive a round trip"_test = [] {
        const RectShape rect = roundTrip(RectShape{{4.0f, 5.0f}, {1, 2, 3, 4}, DrawLayer::Background, true});
        expect(same(rect.size, {4.0f, 5.0f}));
        expect(same(rect.color, {1, 2, 3, 4}));
        expect(rect.layer == DrawLayer::Background);
        expect(rect.screenSpace);
        const CircleShape circle = roundTrip(CircleShape{3.5f, {255, 0, 0, 128}, DrawLayer::Foreground, true});
        expect(circle.radius == 3.5_f);
        expect(same(circle.color, {255, 0, 0, 128}));
        expect(circle.layer == DrawLayer::Foreground);
        const PolygonShape polygon = roundTrip(PolygonShape{{{0, 0}, {10, 0}, {5, 8}}, {0, 255, 0, 255}, DrawLayer::Game, false});
        expect((polygon.points.size() == 3_ul) >> fatal);
        expect(same(polygon.points[2], {5.0f, 8.0f}));
        expect(same(polygon.color, {0, 255, 0, 255}));
    };

    "a Text survives a round trip"_test = [] {
        const Text back = roundTrip(Text{"Score: 12", {200, 100, 50, 255}, DrawLayer::Foreground, true});
        expect(back.text == "Score: 12");
        expect(same(back.color, {200, 100, 50, 255}));
        expect(back.layer == DrawLayer::Foreground);
        expect(back.screenSpace);
    };

    "a color is written as numbers from 0 to 255"_test = [] {
        gfx::Color color{0, 128, 255, 255};
        const std::string text = serial::serialize(Ref::make(color));
        expect(text.find("128") != std::string::npos) << text;
        expect(text.find("255") != std::string::npos) << text;
    };

    "a color channel above 255 is refused"_test = [] {
        gfx::Color color{1, 2, 3, 4};
        serial::Report report;
        const bool loaded = serial::load(Ref::make(color), R"({"r": 300, "g": 0, "b": 0, "a": 255})", &report);
        expect(!loaded || !report.ok() || !report.warnings.empty());
        expect(color.r != 44);   // 300 never wraps around to 44
    };

    "missing fields keep their defaults when read"_test = [] {
        Transform transform;
        expect(serial::load(Ref::make(transform), R"({"position": {"x": 1, "y": 2}})"));
        expect(same(transform.position, {1.0f, 2.0f}));
        expect(same(transform.scale, {1.0f, 1.0f}));
    };
}
