#include <boost/ut.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <variant>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Common/Shapes/Polygon.hpp"
#include "Engine/System/Physics/Physics.hpp"
#include "../../Support/Approx.hpp"

using namespace boost::ut;
using namespace Engine;
using Component::Collider;
using Component::RigidBody;
using Component::TileMap;
using Component::Transform;
using TestSupport::near;
using Tile = Component::TileMap::Tile;
using V = Math::Vector2f;

namespace {
/** @brief CollisionSettings::continuousFraction: continuous collision off, or on (the default). */
constexpr float Off = std::numeric_limits<float>::infinity();
constexpr float On = Resource::CollisionSettings{}.continuousFraction;

/** @brief A world running the whole physics (Physics::install). */
struct Scene {
    ECS::Registry world;
    ECS::SystemManager systems;

    explicit Scene(float continuousFraction = On) {
        Resource::CollisionSettings settings;
        settings.continuousFraction = continuousFraction;
        world.setResource<Resource::CollisionSettings>(settings);
        Physics::install(world, systems);
    }

    void step() { systems.update(world, Physics::Step); }

    /** @brief Static scenery. */
    ECS::Entity spawn(V position, Collider::Shape shape, float rotation = 0.f) {
        const ECS::Entity entity = world.spawnEntity();
        world.addComponent(entity, Transform{position, rotation});
        Collider collider;
        collider.shape = shape;
        world.addComponent(entity, Collider{collider});
        return entity;
    }

    /** @brief A dynamic body, or a kinematic one (mass 0: a moving platform). */
    ECS::Entity body(V position, Collider::Shape shape, V velocity, float mass = 1.f, float rotation = 0.f) {
        const ECS::Entity entity = spawn(position, shape, rotation);
        RigidBody body{mass};
        body.velocity = velocity;
        world.addComponent(entity, RigidBody{body});
        return entity;
    }

    void tiles(const TileMap& map) { world.addComponent(world.spawnEntity(), TileMap{map}); }

    Transform& at(ECS::Entity entity) { return world.getComponent<Transform>(entity); }
    RigidBody& motion(ECS::Entity entity) { return world.getComponent<RigidBody>(entity); }
};

/** @brief A regular hexagon of circumradius `radius`, centered on its vertex average. */
Shapes::Polygon hexagon(float radius) {
    const float h = radius * std::sqrt(3.f) / 2.f;
    return {V(radius, 0.f), V(radius / 2.f, h), V(-radius / 2.f, h), V(-radius, 0.f), V(-radius / 2.f, -h), V(radius / 2.f, -h)};
}

/** @brief A projectile: its shape, and how far it reaches from its center. */
struct Projectile {
    Collider::Shape shape;
    float reach = 0.f;
};

/** @brief A circle, a box (sides up to 2:1) or a hexagon, of 0.05 to 0.4 m: their center is their Transform's position. */
Projectile projectile(std::mt19937& random) {
    std::uniform_real_distribution<float> size(0.05f, 0.4f), aspect(0.5f, 2.f);
    const float s = size(random);
    switch (random() % 3) {
        case 0: return {Collider::Circle{s}, s};
        case 1: {
            const V half(s, std::clamp(s * aspect(random), 0.05f, 0.4f));
            return {Collider::Box{half}, half.length()};
        }
        default: return {Collider::Polygon{hexagon(s)}, s};
    }
}

/** @brief Whether a point is inside a tile of the map, more than 0.1 mm from its outline. */
bool insideTile(const TileMap& map, V point) {
    const V local = (point - map.origin) / map.cellSize;
    const int x = static_cast<int>(std::floor(local.x));
    const int y = static_cast<int>(std::floor(local.y));
    const Tile tile = map.at(x, y);
    if (tile == Tile::Empty) {
        return false;
    }
    const Shapes::Polygon outline = TileMap::outline(tile);
    const V unit = local - V(static_cast<float>(x), static_cast<float>(y));
    for (std::size_t i = 0; i < outline.count; ++i) {
        if (outline.normal(i).dot(outline.vertex(i) - unit) * map.cellSize <= 1e-4f) {
            return false;
        }
    }
    return true;
}

/** @brief Uniform in [low, high]. */
float between(std::mt19937& random, float low, float high) {
    return std::uniform_real_distribution<float>(low, high)(random);
}

/**
 * @brief Shots at a plank 0.1 to 0.5 m thick and 60 m long, turned up to
 *        34 degrees, static or (moving) kinematic at up to 15 m/s along its
 *        normal; projectiles turned and spinning, at 0 to 100 m/s, within 46
 *        degrees of the plank's normal. Returns how many ended a step with
 *        their center in the plank or past it.
 */
int plankShots(float fraction, int shots, bool moving, unsigned seed) {
    std::mt19937 random(seed);
    int failed = 0;
    for (int shot = 0; shot < shots; ++shot) {
        const float half = between(random, 0.05f, 0.25f);
        const float turn = between(random, -0.6f, 0.6f);
        const V along(std::cos(turn), std::sin(turn));
        const V normal(-std::sin(turn), std::cos(turn));
        const Projectile p = projectile(random);
        const V start = normal * (half + p.reach + between(random, 0.3f, 3.f)) + along * between(random, -5.f, 5.f);
        const V velocity = (-normal).rotated(between(random, -0.8f, 0.8f)) * between(random, 0.f, 100.f);
        const V platform = moving ? normal * between(random, -15.f, 15.f) : V();
        Scene scene(fraction);
        const ECS::Entity plank = moving ? scene.body(V(), Collider::Box{V(30.f, half)}, platform, 0.f, turn)
                                         : scene.spawn(V(), Collider::Box{V(30.f, half)}, turn);
        const ECS::Entity ball = scene.body(start, p.shape, velocity, 1.f, between(random, 0.f, 6.283f));
        scene.motion(ball).angularVelocity = between(random, -20.f, 20.f);
        bool crossed = false;
        for (int i = 0; i < 40 && !crossed; ++i) {
            scene.step();
            const V offset = scene.at(ball).position - scene.at(plank).position;
            crossed = std::fabs(offset.dot(along)) < 26.f && offset.dot(normal) < half - 1e-4f;
        }
        failed += crossed ? 1 : 0;
    }
    return failed;
}

/**
 * @brief Shots from above at a floor one row of tiles thick (0.2 to 0.5 m),
 *        under a row of random solids and slopes of both angles; projectiles
 *        at 0 to 100 m/s within 46 degrees of the vertical. Returns how many
 *        ended a step with their center in a tile or under the floor.
 */
int terrainShots(float fraction, int shots, unsigned seed) {
    std::mt19937 random(seed);
    int failed = 0;
    for (int shot = 0; shot < shots; ++shot) {
        TileMap map;
        map.cellSize = between(random, 0.2f, 0.5f);
        map.resize(400, 2);
        map.origin = V(-200.f * map.cellSize, -map.cellSize);
        map.fill(0, 0, 399, 0, Tile::Solid);
        for (int x = 0; x < 399; ++x) {
            switch (random() % 12) {
                case 6: map.set(x, 1, Tile::Solid); break;
                case 7: map.set(x, 1, Tile::SlopeUp); break;
                case 8: map.set(x, 1, Tile::SlopeDown); break;
                case 9: map.set(x, 1, Tile::GentleUpLow); map.set(++x, 1, Tile::GentleUpHigh); break;
                case 10: map.set(x, 1, Tile::GentleDownHigh); map.set(++x, 1, Tile::GentleDownLow); break;
                default: break;  // empty
            }
        }
        const Projectile p = projectile(random);
        const V start(between(random, -5.f, 5.f), map.cellSize + p.reach + between(random, 0.3f, 3.f));
        const V velocity = V(0.f, -1.f).rotated(between(random, -0.8f, 0.8f)) * between(random, 0.f, 100.f);
        Scene scene(fraction);
        scene.tiles(map);
        const ECS::Entity ball = scene.body(start, p.shape, velocity, 1.f, between(random, 0.f, 6.283f));
        scene.motion(ball).angularVelocity = between(random, -20.f, 20.f);
        const float edge = 200.f * map.cellSize - 2.f;
        bool crossed = false;
        for (int i = 0; i < 40 && !crossed; ++i) {
            scene.step();
            const V at = scene.at(ball).position;
            crossed = std::fabs(at.x) < edge && (at.y < -map.cellSize || insideTile(map, at));
        }
        failed += crossed ? 1 : 0;
    }
    return failed;
}

/**
 * @brief Shots inside a closed room of 10 x 10 m, walls one tile of 0.25 m
 *        thick, in any direction at 40 to 120 m/s, for 2 s: corners, several
 *        walls in a step. Returns how many ended a step with their center in
 *        a wall or out of the room.
 */
int roomShots(float fraction, int shots, unsigned seed) {
    TileMap room;
    room.cellSize = 0.25f;
    room.resize(40, 40);
    room.fill(0, 0, 39, 39, Tile::Solid);
    room.fill(1, 1, 38, 38, Tile::Empty);
    std::mt19937 random(seed);
    int failed = 0;
    for (int shot = 0; shot < shots; ++shot) {
        const Projectile p = projectile(random);
        const V start(between(random, 1.f, 9.f), between(random, 1.f, 9.f));
        const V velocity = V(1.f, 0.f).rotated(between(random, 0.f, 6.283f)) * between(random, 40.f, 120.f);
        Scene scene(fraction);
        scene.tiles(room);
        const ECS::Entity ball = scene.body(start, p.shape, velocity, 1.f, between(random, 0.f, 6.283f));
        bool out = false;
        for (int i = 0; i < 120 && !out; ++i) {
            scene.step();
            const V at = scene.at(ball).position;
            out = at.x < 0.f || at.y < 0.f || at.x > 10.f || at.y > 10.f || insideTile(room, at);
        }
        failed += out ? 1 : 0;
    }
    return failed;
}

/**
 * @brief Balls, and crates turned as the plank, of 0.05 to 0.3 m, set in
 *        exact contact with the top of a plank 0.25 m thick and 200 m long,
 *        turned up to 45 degrees, then shot into it at 5 to 60 m/s, within
 *        30 degrees of its normal. In contact, the sweep of the whole shape
 *        misses the plank, or (before the fix of Collision::sweep) hit its
 *        far face. Returns how many ended a step with their center past its
 *        middle.
 */
int contactShots(int shots, unsigned seed) {
    std::mt19937 random(seed);
    int failed = 0;
    for (int shot = 0; shot < shots; ++shot) {
        const bool crate = shot % 2 == 1;
        const float turn = between(random, -0.785f, 0.785f);
        const float size = between(random, 0.05f, 0.3f);
        const V along(std::cos(turn), std::sin(turn));
        const V normal(-std::sin(turn), std::cos(turn));
        const Collider::Shape shape = crate ? Collider::Shape{Collider::Box{V(size, size)}} : Collider::Shape{Collider::Circle{size}};
        Scene scene;
        scene.spawn(V(), Collider::Box{V(100.f, 0.125f)}, turn);
        const ECS::Entity body = scene.body(normal * (0.125f + size) + along * between(random, -3.f, 3.f), shape,
                                            (-normal).rotated(between(random, -0.52f, 0.52f)) * between(random, 5.f, 60.f), 1.f,
                                            crate ? turn : 0.f);
        scene.motion(body).fixedRotation = true;
        bool past = false;
        for (int i = 0; i < 5 && !past; ++i) {
            scene.step();
            past = scene.at(body).position.dot(normal) < 0.f;
        }
        failed += past ? 1 : 0;
    }
    return failed;
}

/** @brief What a floor is made of: one static box, boxes side by side, or tiles. */
enum class Floor { Box, Boxes, Tiles };

/**
 * @brief The positions and velocities, step by step for 1.5 s, of a crate or
 *        a ball of 0.25 m sliding at 40 m/s along a floor whose top is at
 *        y = 0, standing on it or sunk 0.3 m into it (its middle in it).
 */
std::vector<V> slide(Floor floor, bool sunk, bool round, float fraction) {
    Scene scene(fraction);
    if (floor == Floor::Boxes) {
        // A face of each box is hidden by the one before: sweeping its whole shape, a sliding
        // body would stop on every one of these corners.
        for (int i = 0; i < 200; ++i) {
            scene.spawn(V(-100.f + 1.f * static_cast<float>(i), -0.5f), Collider::Box{V(0.5f, 0.5f)});
        }
    } else if (floor == Floor::Tiles) {
        TileMap tiles;
        tiles.cellSize = 0.5f;
        tiles.resize(400, 2);
        tiles.origin = V(-100.f, -1.f);
        tiles.fill(0, 0, 399, 1, Tile::Solid);
        scene.tiles(tiles);
    } else {
        scene.spawn(V(0.f, -1.f), Collider::Box{V(100.f, 1.f)});
    }
    const Collider::Shape shape = round ? Collider::Shape{Collider::Circle{0.25f}} : Collider::Shape{Collider::Box{V(0.25f, 0.25f)}};
    const ECS::Entity body = scene.body(V(-90.f, sunk ? -0.05f : 0.25f), shape, V(40.f, 0.f), 10.f);
    std::vector<V> trace;
    for (int i = 0; i < 90; ++i) {
        scene.step();
        trace.push_back(scene.at(body).position);
        trace.push_back(scene.motion(body).velocity);
    }
    return trace;
}

void test_shapes() {
    "innerRadius: a circle's radius, a box's smaller half size, a polygon's nearest edge from its vertex average"_test = [] {
        Collider circle;
        circle.shape = Collider::Circle{0.3f};
        Collider box;
        box.shape = Collider::Box{V(0.5f, 0.2f)};
        Collider slope;
        slope.shape = Collider::Polygon::slope(V(0.5f, 0.5f));
        expect(near(circle.innerRadius(), 0.3f, 1e-6f));
        expect(near(box.innerRadius(), 0.2f, 1e-6f));
        // Vertex average (1/6, -1/6): the diagonal y = x is (1/3) / sqrt(2) from it, both legs 1/3.
        expect(near(slope.innerRadius(), (1.f / 3.f) / std::sqrt(2.f), 1e-6f));
        Collider six;
        six.shape = Collider::Polygon{hexagon(0.4f)};
        expect(near(six.innerRadius(), 0.4f * std::sqrt(3.f) / 2.f, 1e-6f));
    };

    "the core (coreCenter, innerRadius) lies inside the shape, however turned and offset"_test = [] {
        std::mt19937 random(31);
        int outside = 0;
        for (int i = 0; i < 2000; ++i) {
            Collider collider;
            const V half(between(random, 0.05f, 1.f), between(random, 0.05f, 1.f));
            switch (i % 4) {
                case 0: collider.shape = Collider::Box{half}; break;
                case 1: collider.shape = Collider::Polygon::slope(half, i % 8 == 1); break;
                case 2: collider.shape = Collider::Polygon{hexagon(half.x)}; break;
                default: collider.shape = Collider::Circle{half.x}; break;
            }
            collider.offset = V(between(random, -1.f, 1.f), between(random, -1.f, 1.f));
            const Transform transform{V(between(random, -50.f, 50.f), between(random, -50.f, 50.f)),
                                      i % 3 == 0 ? 0.f : between(random, -3.2f, 3.2f)};
            const V core = collider.coreCenter(transform);
            const float inner = collider.innerRadius();
            const bool inside = std::visit(
                [&](const auto& placed) {
                    using Placed = std::decay_t<decltype(placed)>;
                    if constexpr (std::is_same_v<Placed, Collision::Rectangle>) {
                        return std::min({core.x - placed.min.x, placed.max.x - core.x, core.y - placed.min.y, placed.max.y - core.y})
                            >= inner - 1e-4f;
                    } else if constexpr (std::is_same_v<Placed, Collision::Circle>) {
                        return (core - placed.center).length() + inner <= placed.radius + 1e-4f;
                    } else {
                        for (std::size_t e = 0; e < placed.count; ++e) {
                            if (placed.normal(e).dot(placed.vertex(e) - core) < inner - 1e-4f) {
                                return false;
                            }
                        }
                        return inner > 0.f;
                    }
                },
                collider.worldShape(transform));
            outside += inside ? 0 : 1;
        }
        expect(outside == 0_i);
    };
}

void test_impact() {
    "a ball at 50 m/s stops where it first touches a platform 0.25 m thick, and bounces there"_test = [] {
        Scene scene;
        constexpr float Top = 0.125f;
        constexpr float Radius = 0.1f;
        scene.spawn(V(0.f, 0.f), Collider::Box{V(10.f, Top)});
        const ECS::Entity ball = scene.body(V(-3.f, Top + Radius + 1.f), Collider::Circle{Radius}, V(30.f, -40.f));
        const double gravity = Resource::GravitySettings{}.gravity.y;
        bool hit = false;
        for (int i = 0; i < 30 && !hit; ++i) {
            const V before = scene.at(ball).position;
            const V velocity = scene.motion(ball).velocity;
            const double dx = velocity.x * Physics::Step;
            const double dy = (velocity.y + gravity * Physics::Step) * Physics::Step;  // the step's motion, gravity included
            scene.step();
            if (before.y + dy < Top + Radius) {
                hit = true;
                const double t = (before.y - (Top + Radius)) / -dy;
                expect(near(scene.at(ball).position.x, static_cast<float>(before.x + dx * t), 1e-4f)) << "where it touched along its path";
                expect(near(scene.at(ball).position.y, Top + Radius, 1e-4f)) << "on the top, not in it";
                expect(scene.motion(ball).velocity.y > 0.f) << "bounced";
            }
        }
        expect(hit);
    };

    "shot straight down at 60 m/s: the platform is crossed without continuous collision, never with it"_test = [] {
        for (const float fraction : {Off, On}) {
            Scene scene(fraction);
            scene.spawn(V(0.f, 0.f), Collider::Box{V(10.f, 0.125f)});
            const ECS::Entity ball = scene.body(V(0.f, 1.f), Collider::Circle{0.1f}, V(0.f, -60.f));
            bool crossed = false;
            for (int i = 0; i < 60; ++i) {
                scene.step();
                crossed = crossed || scene.at(ball).position.y < -0.125f;
            }
            expect(crossed == (fraction == Off)) << "fraction" << fraction;
        }
    };

    "a ball at 80 m/s at a static circle of radius 0.3 bounces off it, never through"_test = [] {
        Scene scene;
        scene.spawn(V(0.f, 0.f), Collider::Circle{0.3f});
        const ECS::Entity ball = scene.body(V(0.05f, 2.f), Collider::Circle{0.05f}, V(0.f, -80.f));
        float closest = 10.f;
        for (int i = 0; i < 30; ++i) {
            scene.step();
            closest = std::min(closest, scene.at(ball).position.length());
        }
        expect(closest >= 0.35f - 1e-4f) << closest;
        expect(scene.at(ball).position.y > 0.f);
    };

    "a ball resting on the platform, then shot into it at 60 m/s, stays on top: its core is swept"_test = [] {
        Scene scene;
        scene.spawn(V(0.f, 0.f), Collider::Box{V(10.f, 0.125f)});
        const ECS::Entity ball = scene.body(V(0.f, 0.225f), Collider::Circle{0.1f}, V(0.f, -60.f));
        float lowest = 1.f;
        for (int i = 0; i < 30; ++i) {
            scene.step();
            lowest = std::min(lowest, scene.at(ball).position.y);
        }
        expect(lowest >= 0.225f - 1e-4f) << lowest;
    };

    "600 balls and crates shot at a turned plank bounce in the very step their motion meets it"_test = [] {
        // Stopped 1 mm into it, the contact is seen whatever the rounding. Stopped exactly at
        // the contact, half of them were a hair short of it: no bounce, and a step spent in the plank.
        std::mt19937 random(43);
        int late = 0;
        for (int shot = 0; shot < 600; ++shot) {
            const bool crate = shot % 2 == 1;
            const float turn = between(random, -0.785f, 0.785f);
            const float size = between(random, 0.05f, 0.3f);
            const V along(std::cos(turn), std::sin(turn));
            const V normal(-std::sin(turn), std::cos(turn));
            const Collider::Shape shape = crate ? Collider::Shape{Collider::Box{V(size, size)}} : Collider::Shape{Collider::Circle{size}};
            Scene scene;
            scene.spawn(V(), Collider::Box{V(100.f, 0.125f)}, turn);
            const ECS::Entity body = scene.body(normal * (0.125f + size + between(random, 0.5f, 3.f)) + along * between(random, -3.f, 3.f),
                                                shape, (-normal).rotated(between(random, -0.52f, 0.52f)) * between(random, 10.f, 60.f),
                                                1.f, crate ? turn : 0.f);
            scene.motion(body).fixedRotation = true;  // the crate's bottom stays on the plank's line
            for (int i = 0; i < 20; ++i) {
                const float gap = scene.at(body).position.dot(normal) - 0.125f - size;  // from its bottom to the plank
                const float approach = scene.motion(body).velocity.dot(normal);
                scene.step();
                if (scene.motion(body).velocity.dot(normal) > 0.f) {
                    break;  // bounced
                }
                if (gap + approach * Physics::Step < -0.01f) {
                    ++late;  // its motion went 1 cm past the surface, and it has not bounced
                    break;
                }
            }
        }
        expect(late == 0_i);
    };

    "2 000 balls and crates in exact contact with a turned plank, shot into it at 5 to 60 m/s: none goes through"_test = [] {
        // Before the fixes, 4.5 % of the balls (sweep() hit the far face) and 11 % of the crates
        // (no hit, no overlap: not touching, and nothing swept) went through.
        expect(contactShots(2000, 41) == 0_i);
    };

    "a ball whose mask leaves out the platform still goes through it"_test = [] {
        Scene scene;
        scene.spawn(V(0.f, 0.f), Collider::Box{V(10.f, 0.125f)});
        const ECS::Entity ball = scene.body(V(0.f, 1.f), Collider::Circle{0.1f}, V(0.f, -60.f));
        scene.world.getComponent<Collider>(ball).mask = ~1u;  // the platform is on layer 1
        for (int i = 0; i < 10; ++i) {
            scene.step();
        }
        expect(scene.at(ball).position.y < -1.f);
    };
}

void test_platforms() {
    "a ball falling at 40 m/s onto a plank 0.1 m thick rising at 5 m/s lands on it; crossed without continuous collision"_test = [] {
        for (const float fraction : {Off, On}) {
            Scene scene(fraction);
            const ECS::Entity plank = scene.body(V(), Collider::Box{V(5.f, 0.05f)}, V(0.f, 5.f), 0.f);
            const ECS::Entity ball = scene.body(V(0.f, 3.5f), Collider::Circle{0.1f}, V(0.f, -40.f));
            float lowest = 10.f;
            for (int i = 0; i < 60; ++i) {
                scene.step();
                lowest = std::min(lowest, scene.at(ball).position.y - scene.at(plank).position.y);
            }
            if (fraction == Off) {
                expect(lowest < 0.f) << "crossed";
            } else {
                expect(lowest >= 0.15f - 1e-4f) << lowest;
            }
        }
    };

    "an elevator rising at 15 m/s into a small crate at rest lifts it: the crate is fast relative to it"_test = [] {
        for (const float fraction : {Off, On}) {
            Scene scene(fraction);
            const ECS::Entity elevator = scene.body(V(), Collider::Box{V(2.f, 0.05f)}, V(0.f, 15.f), 0.f);
            const ECS::Entity crate = scene.body(V(0.f, 0.5f), Collider::Box{V(0.08f, 0.08f)}, V());
            float lowest = 10.f;
            for (int i = 0; i < 30; ++i) {
                scene.step();
                lowest = std::min(lowest, scene.at(crate).position.y - scene.at(elevator).position.y);
            }
            if (fraction == Off) {
                expect(lowest < 0.f) << "the elevator went through it";
            } else {
                expect(lowest >= 0.13f - 1e-4f) << lowest;
            }
        }
    };
}

void test_sliding() {
    "a crate and a ball sliding at 40 m/s along a floor, of one box, of boxes side by side or of tiles, move exactly as without continuous collision"_test = [] {
        for (const Floor floor : {Floor::Box, Floor::Boxes, Floor::Tiles}) {
            for (const bool round : {false, true}) {
                expect(slide(floor, false, round, Off) == slide(floor, false, round, On)) << static_cast<int>(floor) << round;
            }
        }
    };

    "sunk into a floor, its middle in it, a sliding body is not stopped by the joints between tiles inside the floor"_test = [] {
        // Not checked: boxes side by side, where its core, in one box, meets the side of the next (a known limit).
        for (const Floor floor : {Floor::Box, Floor::Tiles}) {
            for (const bool round : {false, true}) {
                expect(slide(floor, true, round, Off) == slide(floor, true, round, On)) << static_cast<int>(floor) << round;
            }
        }
    };

    "bodies too slow to be swept move exactly as without continuous collision"_test = [] {
        std::vector<V> trace[2];
        for (int run = 0; run < 2; ++run) {
            Scene scene(run == 0 ? Off : On);
            scene.spawn(V(0.f, -1.f), Collider::Box{V(20.f, 1.f)});
            std::vector<ECS::Entity> bodies;
            for (int i = 0; i < 8; ++i) {
                const Collider::Shape shape = i % 2 ? Collider::Shape{Collider::Circle{0.3f}} : Collider::Shape{Collider::Box{V(0.3f, 0.3f)}};
                bodies.push_back(scene.body(V(-8.f + 2.f * static_cast<float>(i), 0.3f + 0.2f * static_cast<float>(i)), shape,
                                            V(static_cast<float>(i) - 4.f, 0.f), 5.f));
            }
            for (int step = 0; step < 120; ++step) {
                scene.step();
                for (const ECS::Entity body : bodies) {
                    trace[run].push_back(scene.at(body).position);
                }
            }
        }
        expect(trace[0] == trace[1]);
    };
}

void test_oracle() {
    // Each oracle first runs without continuous collision, to show it catches tunneling. The
    // benchmark (C3) fires many more shots, in Release.
    "oracle: 800 shots at a thin static plank, turned: no center ends in or past it"_test = [] {
        expect(plankShots(Off, 100, false, 1) > 0_i) << "the oracle sees tunneling";
        expect(plankShots(On, 800, false, 2) == 0_i);
    };

    "oracle: 800 shots at a thin moving plank (kinematic, up to 15 m/s): no center ends in or past it"_test = [] {
        expect(plankShots(Off, 100, true, 3) > 0_i) << "the oracle sees tunneling";
        expect(plankShots(On, 800, true, 4) == 0_i);
    };

    "oracle: 800 shots at a floor of tiles one row thick, under solids and slopes: no center ends in a tile or under it"_test = [] {
        expect(terrainShots(Off, 100, 5) > 0_i) << "the oracle sees tunneling";
        expect(terrainShots(On, 800, 6) == 0_i);
    };

    "oracle: 150 shots at 40 to 120 m/s in a closed room of tiles, for 2 s: none ends in a wall or out"_test = [] {
        expect(roomShots(Off, 40, 7) > 0_i) << "the oracle sees tunneling";
        expect(roomShots(On, 150, 8) == 0_i);
    };
}
}

void run_continuous_collision_tests() {
    test_shapes();
    test_impact();
    test_platforms();
    test_sliding();
    test_oracle();
}
