#include <boost/ut.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <random>
#include <variant>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Common/Shapes/Polygon.hpp"
#include "Engine/Component/Physics/TileMap.hpp"
#include "Engine/System/Physics/Physics.hpp"
#include "../../Support/Approx.hpp"

using namespace boost::ut;
using namespace Engine;
using Component::CharacterController;
using Component::CharacterInput;
using Component::Collider;
using Component::RigidBody;
using Component::TileMap;
using Component::Transform;
using Resource::CollisionPair;
using Resource::Contacts;
using TestSupport::near;
using Tile = Component::TileMap::Tile;
using V = Math::Vector2f;

namespace {
constexpr double Step = 1.0 / 60.0;

/** @brief A floor of `columns` x `rows` solid tiles of `cell` m, its top at y = 0, its left at x = 0. */
TileMap floorMap(int columns, int rows, float cell) {
    TileMap map;
    map.cellSize = cell;
    map.origin = V(0.f, -cell * static_cast<float>(rows));
    map.resize(columns, rows);
    map.fill(0, 0, columns - 1, rows - 1, Tile::Solid);
    return map;
}

Collider boxCollider(V halfSize) {
    Collider collider;
    collider.shape = Collider::Box{halfSize};
    return collider;
}

ECS::Entity spawnMap(ECS::Registry& world, const TileMap& map) {
    const ECS::Entity entity = world.spawnEntity();
    world.addComponent(entity, TileMap{map});
    return entity;
}

ECS::Entity spawnBody(ECS::Registry& world, V position, Collider::Shape shape, float mass) {
    const ECS::Entity entity = world.spawnEntity();
    world.addComponent(entity, Transform{position});
    Collider collider;
    collider.shape = shape;
    world.addComponent(entity, Collider{collider});
    world.addComponent(entity, RigidBody{mass});
    return entity;
}

/**
 * @brief A ramp of `steps` slopes over a floor 2 rows thick (top at y = 2
 *        cells), flat for `before` cells before it and `after` cells after
 *        it, at the ramp's top. 45 degrees, or 26.6 (two cells a step) when
 *        gentle. Cells of 0.5 m from (0, 0).
 */
TileMap rampMap(int steps, bool gentle, int before, int after) {
    const int run = gentle ? 2 * steps : steps;
    TileMap map;
    map.cellSize = 0.5f;
    map.resize(before + run + after, 2 + steps + 1);
    map.fill(0, 0, map.width - 1, 1, Tile::Solid);
    for (int i = 0; i < steps; ++i) {
        if (gentle) {
            const int x = before + 2 * i;
            map.fill(x, 2, x + 1, 1 + i, Tile::Solid);
            map.set(x, 2 + i, Tile::GentleUpLow);
            map.set(x + 1, 2 + i, Tile::GentleUpHigh);
        } else {
            const int x = before + i;
            map.fill(x, 2, x, 1 + i, Tile::Solid);
            map.set(x, 2 + i, Tile::SlopeUp);
        }
    }
    map.fill(before + run, 2, map.width - 1, 1 + steps, Tile::Solid);
    return map;
}

/** @brief Where a ramp of rampMap() starts and ends, in the world, and its normal. */
struct Ramp {
    V foot;
    V top;
    V normal;
};

Ramp rampOf(int steps, bool gentle, int before) {
    const float cell = 0.5f;
    const float run = static_cast<float>(gentle ? 2 * steps : steps) * cell;
    const V foot(static_cast<float>(before) * cell, 2.f * cell);
    const V top = foot + V(run, static_cast<float>(steps) * cell);
    const V along = (top - foot).normalized();
    return {foot, top, V(-along.y, along.x)};
}

/** @brief How far a collider's shape reaches from its Transform's position towards `direction`. */
float reach(const Collider& collider, float rotation, V direction) {
    const Collider::WorldShape shape = collider.worldShape(Transform{V(), rotation});
    if (const auto* circle = std::get_if<Collision::Circle>(&shape)) {
        return circle->radius;
    }
    const Shapes::Polygon polygon = std::holds_alternative<Collision::Rectangle>(shape)
        ? Shapes::Polygon::fromRectangle(std::get<Collision::Rectangle>(shape))
        : std::get<Collision::Polygon>(shape);
    float most = polygon.vertices[0].dot(direction);
    for (std::size_t i = 1; i < polygon.count; ++i) {
        most = std::max(most, polygon.vertices[i].dot(direction));
    }
    return most;
}

void test_grid() {
    "resize empties every cell; set, at and fill stay inside the map"_test = [] {
        TileMap map;
        map.resize(4, 3);
        expect(map.cells.size() == 12_u);
        expect(std::all_of(map.cells.begin(), map.cells.end(), [](Tile t) { return t == Tile::Empty; }));

        map.set(1, 2, Tile::Solid);
        expect(map.solid(1, 2));
        expect(map.cells[2 * 4 + 1] == Tile::Solid) << "row by row from the bottom";
        map.set(4, 0, Tile::Solid);   // outside: ignored
        map.set(-1, 0, Tile::Solid);
        expect(std::count(map.cells.begin(), map.cells.end(), Tile::Solid) == 1);
        expect(map.at(-1, 0) == Tile::Empty && map.at(0, 3) == Tile::Empty && map.at(9, 9) == Tile::Empty);

        map.fill(-5, -5, 1, 0, Tile::Solid);  // clipped to (0, 0)..(1, 0)
        expect(map.solid(0, 0) && map.solid(1, 0) && !map.solid(2, 0));
    };

    "a map whose size was edited without resize answers Empty past its cells"_test = [] {
        TileMap map;
        map.resize(2, 2);
        map.width = 10;  // as an editor could leave it
        expect(map.at(5, 1) == Tile::Empty);
        map.set(5, 1, Tile::Solid);
        expect(map.cells.size() == 4_u);
    };

    "cell centers follow origin and cellSize"_test = [] {
        TileMap map;
        map.origin = V(10.f, -2.f);
        map.cellSize = 0.5f;
        map.resize(3, 3);
        expect(map.center(0, 0) == V(10.25f, -1.75f));
        expect(map.center(2, 1) == V(11.25f, -1.25f));
        expect(map.tileTransform(2, 1).position == map.center(2, 1));
    };

    "cellsUnder: the cells a box overlaps or touches, clipped to the map"_test = [] {
        TileMap map;
        map.resize(10, 10);  // cells of 1 m from (0, 0)

        TileMap::CellRange inside = map.cellsUnder(Collision::Rectangle{V(2.2f, 3.2f), V(2.8f, 3.8f)});
        expect(inside.x0 == 2_i && inside.x1 == 2_i && inside.y0 == 3_i && inside.y1 == 3_i);

        // Resting exactly on row 2 (its top at y = 3): row 2 is included, the box only touches it.
        TileMap::CellRange resting = map.cellsUnder(Collision::Rectangle{V(2.5f, 3.f), V(4.f, 4.f)});
        expect(resting.y0 == 2_i && resting.y1 == 4_i) << "touching sides count on both ends";
        expect(resting.x0 == 2_i && resting.x1 == 4_i);

        TileMap::CellRange clipped = map.cellsUnder(Collision::Rectangle{V(-5.f, -5.f), V(0.5f, 20.f)});
        expect(clipped.x0 == 0_i && clipped.x1 == 0_i && clipped.y0 == 0_i && clipped.y1 == 9_i);

        expect(map.cellsUnder(Collision::Rectangle{V(20.f, 20.f), V(21.f, 21.f)}).empty());
        expect(map.cellsUnder(Collision::Rectangle{V(-3.f, 2.f), V(-2.f, 3.f)}).empty());
        expect(TileMap{}.cellsUnder(Collision::Rectangle{V(0.f, 0.f), V(1.f, 1.f)}).empty()) << "an empty map";
    };

    "tileCollider is a box of the cell with the map's material and layers"_test = [] {
        TileMap map;
        map.cellSize = 0.5f;
        map.restitution = 0.1f;
        map.staticFriction = 0.9f;
        map.kineticFriction = 0.7f;
        map.layer = 4u;
        map.mask = 6u;
        const Collider tile = map.tileCollider();
        expect(std::get<Collider::Box>(tile.shape).halfSize == V(0.25f, 0.25f));
        expect(tile.restitution == 0.1f && tile.staticFriction == 0.9f && tile.kineticFriction == 0.7f);
        expect(tile.layer == 4u && tile.mask == 6u);
    };
}

void test_seams() {
    "exposedTowards: only the sides no solid neighbor covers"_test = [] {
        const TileMap map = floorMap(3, 1, 1.f);  // three tiles in a row
        expect(map.exposedTowards(1, 0, V(0.f, 1.f)) && map.exposedTowards(1, 0, V(0.f, -1.f)));
        expect(!map.exposedTowards(1, 0, V(1.f, 0.f)) && !map.exposedTowards(1, 0, V(-1.f, 0.f)));
        expect(map.exposedTowards(0, 0, V(-1.f, 0.f)) && map.exposedTowards(2, 0, V(1.f, 0.f))) << "the ends";
        // Any part towards a covered side is refused, even a slight tilt; float noise is not.
        expect(!map.exposedTowards(1, 0, V(-0.8f, 0.6f)));
        expect(!map.exposedTowards(1, 0, V(-0.1f, 0.995f)));
        expect(map.exposedTowards(1, 0, V(-5e-5f, 1.f)));
        expect(map.exposedTowards(0, 0, V(-0.6f, 0.8f))) << "a real corner: the left end's top-left";
    };

    "a box sliding onto the next tile is pushed up by both, never back by the joint"_test = [] {
        const TileMap map = floorMap(3, 1, 1.f);
        const Collider tile = map.tileCollider();
        // Sunk 1 mm into the floor (top at y = 0), its right edge 0.5 mm into tile 2.
        const Collider crate = boxCollider(V(0.5f, 0.5f));
        const Transform at{V(1.5f + 0.0005f, 0.5f - 0.001f)};
        const std::optional<Collision::Contact> middle = map.collide(1, 0, tile, crate, at);
        const std::optional<Collision::Contact> next = map.collide(2, 0, tile, crate, at);
        expect(middle.has_value() && middle->normal == V(0.f, 1.f) && near(middle->depth, 0.001f, 1e-5f));
        // The exact test alone pushes it back along -x by 0.5 mm, through the side tile 1 covers.
        const std::optional<Collision::Contact> exact = Component::collide(tile, map.tileTransform(2, 0), crate, at);
        expect(exact.has_value() && exact->normal == V(-1.f, 0.f));
        expect(next.has_value() && next->normal == V(0.f, 1.f) && near(next->depth, 0.001f, 1e-5f)) << "as one floor";
        expect(!map.collide(0, 0, tile, crate, at).has_value()) << "no overlap";
    };

    "a ball on one tile is not bumped by the corner of the previous one"_test = [] {
        const TileMap map = floorMap(3, 1, 1.f);
        const Collider tile = map.tileCollider();
        Collider ball;
        ball.shape = Collider::Circle{0.5f};
        const Transform at{V(2.15f, 0.5f - 0.05f)};  // over tile 2, 5 cm deep, 0.15 m past the joint
        const std::optional<Collision::Contact> exact = Component::collide(tile, map.tileTransform(1, 0), ball, at);
        expect(exact.has_value() && exact->normal.x > 0.3f) << "the corner of tile 1 would push it along +x";
        // Straight up instead, by how deep the part of the ball over tile 1 is: its lowest point there
        // is on the joint, 0.15 m from its center (the merged floor pushes it by the full 5 cm).
        const std::optional<Collision::Contact> corner = map.collide(1, 0, tile, ball, at);
        const float overTile1 = 0.45f - std::sqrt(0.25f - 0.15f * 0.15f);
        expect(corner.has_value() && corner->normal == V(0.f, 1.f) && near(corner->depth, -overTile1, 1e-5f));
    };

    "a real corner, at the end of a ledge, keeps its exact contact"_test = [] {
        const TileMap map = floorMap(3, 1, 1.f);
        Collider ball;
        ball.shape = Collider::Circle{0.5f};
        const Transform at{V(3.3f, 0.3f)};  // past the right end of the floor, against its top corner
        const std::optional<Collision::Contact> exact = Component::collide(map.tileCollider(), map.tileTransform(2, 0), ball, at);
        const std::optional<Collision::Contact> ledge = map.collide(2, 0, map.tileCollider(), ball, at);
        expect(exact.has_value() && ledge.has_value());
        expect(ledge->normal == exact->normal && ledge->depth == exact->depth);
    };

    "a box only touching a tile's corner is not pushed up by it"_test = [] {
        const TileMap map = floorMap(3, 1, 1.f);
        // Sunk 1 cm, its left edge exactly on the joint of tiles 0 and 1.
        const std::optional<Collision::Contact> touch =
            map.collide(0, 0, map.tileCollider(), boxCollider(V(0.5f, 0.5f)), Transform{V(1.5f, 0.49f)});
        expect(!touch.has_value());
    };

    "a tile with every side covered never pushes"_test = [] {
        const TileMap map = floorMap(3, 3, 1.f);
        Collider buried;
        buried.shape = Collider::Box{V(0.2f, 0.2f)};
        expect(!map.collide(1, 1, map.tileCollider(), buried, Transform{V(1.6f, -1.4f)}).has_value());
    };

    "an empty cell never collides"_test = [] {
        TileMap map;
        map.resize(2, 1);
        const Collider crate = boxCollider(V(0.5f, 0.5f));
        expect(!map.collide(0, 0, map.tileCollider(), crate, Transform{V(0.5f, 0.5f)}).has_value());
    };

    "random oracle: on a flat floor, every contact a tile gives points straight up"_test = [] {
        // Boxes, turned boxes and circles sunk at most a quarter of a cell into a floor
        // of 40 tiles, anywhere along it: the floor is flat, so nothing may push sideways.
        const TileMap map = floorMap(40, 2, 0.5f);
        const Collider tile = map.tileCollider();
        std::mt19937 random(75);
        std::uniform_real_distribution<float> along(1.f, 19.f), size(0.1f, 1.2f), sink(0.f, 0.125f), turn(-0.2f, 0.2f);
        int contacts = 0, sideways = 0;
        for (int i = 0; i < 20000; ++i) {
            Collider body;
            float bottom = 0.f;  // distance from the center down to the lowest point
            const float s = size(random);
            Transform at{V(along(random), 0.f)};
            if (i % 3 == 0) {
                body.shape = Collider::Circle{s};
                bottom = s;
            } else {
                body.shape = Collider::Box{V(s, s * 0.7f)};
                at.rotation = i % 3 == 1 ? 0.f : turn(random);
                bottom = std::fabs(s * std::sin(at.rotation)) + s * 0.7f * std::cos(at.rotation);
            }
            at.position.y = bottom - sink(random);
            const TileMap::CellRange cells = map.cellsUnder(body.boundingBox(at));
            for (int y = cells.y0; y <= cells.y1; ++y) {
                for (int x = cells.x0; x <= cells.x1; ++x) {
                    if (const std::optional<Collision::Contact> c = map.collide(x, y, tile, body, at)) {
                        ++contacts;
                        // Between two tiles, straight up (to float noise). At the two ends of the floor, a real
                        // corner and a real side: the exact contact, a turned box's own face included.
                        const bool end = x == 0 || x == map.width - 1;
                        sideways += (end ? c->normal.y < std::cos(0.21f) : !near(c->normal, V(0.f, 1.f), 1e-4f)) ? 1 : 0;
                    }
                }
            }
        }
        expect(contacts > 20000_i) << "most bodies touch two tiles or more";
        expect(sideways == 0_i) << sideways << " contacts out of " << contacts << " pushed sideways";
    };
}

void test_detection() {
    "only dynamic bodies meet the tiles, one pair per tile, the map first"_test = [] {
        ECS::Registry world;
        ECS::SystemManager systems;
        systems.addSystem<System::CollisionSystem>(world);
        const ECS::Entity map = spawnMap(world, floorMap(10, 2, 1.f));
        const ECS::Entity crate = spawnBody(world, V(4.f, 0.4f), Collider::Box{V(1.f, 0.5f)}, 10.f);  // over tiles 3 to 5
        const ECS::Entity platform = spawnBody(world, V(8.f, 0.4f), Collider::Box{V(0.5f, 0.5f)}, 0.f);  // kinematic
        const ECS::Entity wall = world.spawnEntity();  // static
        world.addComponent(wall, Transform{V(1.f, 0.4f)});
        world.addComponent(wall, boxCollider(V(0.5f, 0.5f)));

        systems.update(world, Step);
        const std::vector<CollisionPair>& pairs = world.getResource<Contacts>().pairs;
        // Its box spans x in [3, 5]: tiles 2 and 5 only touch its sides at a joint. Tiles 3 and
        // 4 hold it through their tops: one pair, one face.
        expect(pairs.size() == 1_u);
        if (pairs.size() == 1) {
            const CollisionPair& pair = pairs.front();
            expect(pair.first == map && pair.second == crate);
            expect(pair.tiles.has_value() && *pair.tiles == CollisionPair::Tiles{3, 1, 4, 1});
            expect(pair.contact.normal == V(0.f, 1.f) && near(pair.contact.depth, 0.1f, 1e-5f));
            expect(near(pair.contact.point, V(4.f, -0.05f), 1e-5f)) << "the middle of the overlap";
        }
        (void)platform;
    };

    "a body against a wall of tiles gets one pair for the column, one for the floor"_test = [] {
        ECS::Registry world;
        ECS::SystemManager systems;
        systems.addSystem<System::CollisionSystem>(world);
        TileMap map = floorMap(10, 1, 1.f);  // floor, top at y = 0
        map.resize(10, 5);
        map.origin = V(0.f, -1.f);
        map.fill(0, 0, 9, 0, Tile::Solid);
        map.fill(6, 1, 6, 4, Tile::Solid);   // a wall from x = 6 to 7, up to y = 4
        spawnMap(world, map);
        const ECS::Entity crate = spawnBody(world, V(5.45f, 1.49f), Collider::Box{V(0.6f, 1.5f)}, 10.f);  // 5 cm into the wall, 1 cm into the floor
        systems.update(world, Step);
        std::vector<CollisionPair::Tiles> blocks;
        for (const CollisionPair& pair : world.getResource<Contacts>().pairs) {
            expect(pair.second == crate);
            blocks.push_back(*pair.tiles);
        }
        expect(blocks.size() == 2_u);
        // Floor tile 6 is under the wall: its top is covered, the wall pushes instead.
        expect(std::find(blocks.begin(), blocks.end(), CollisionPair::Tiles{4, 0, 5, 0}) != blocks.end()) << "the floor";
        expect(std::find(blocks.begin(), blocks.end(), CollisionPair::Tiles{6, 1, 6, 3}) != blocks.end()) << "the wall";
    };

    "contacts that are not along a face stay one pair per tile"_test = [] {
        ECS::Registry world;
        ECS::SystemManager systems;
        systems.addSystem<System::CollisionSystem>(world);
        spawnMap(world, floorMap(3, 1, 1.f));
        const ECS::Entity ball = spawnBody(world, V(3.3f, 0.3f), Collider::Circle{0.5f}, 1.f);  // on the right end's corner
        systems.update(world, Step);
        const std::vector<CollisionPair>& pairs = world.getResource<Contacts>().pairs;
        expect(pairs.size() == 1_u);
        if (!pairs.empty()) {
            expect(pairs.front().second == ball && *pairs.front().tiles == CollisionPair::Tiles{2, 0, 2, 0});
            expect(pairs.front().contact.normal.x > 0.5f && pairs.front().contact.normal.y > 0.5f);
        }
    };

    "layers apply to tiles as to colliders"_test = [] {
        ECS::Registry world;
        ECS::SystemManager systems;
        systems.addSystem<System::CollisionSystem>(world);
        TileMap map = floorMap(10, 1, 1.f);
        map.layer = 2u;
        spawnMap(world, map);
        const ECS::Entity ghost = spawnBody(world, V(4.f, 0.4f), Collider::Box{V(0.5f, 0.5f)}, 10.f);
        world.getComponent<Collider>(ghost).mask = ~2u;  // goes through layer 2
        systems.update(world, Step);
        expect(world.getResource<Contacts>().pairs.empty());
    };
}

/** @brief What a body does on a floor, under the whole physics: on tiles, or on one box of the same top. */
struct Run {
    ECS::Registry world;
    ECS::SystemManager systems;

    explicit Run(bool tiles) {
        Physics::install(world, systems);
        if (tiles) {
            spawnMap(world, floorMap(80, 4, 0.5f));  // 40 m wide, top at y = 0
        } else {
            const ECS::Entity ground = world.spawnEntity();
            world.addComponent(ground, Transform{V(20.f, -1.f)});
            world.addComponent(ground, boxCollider(V(20.f, 1.f)));
        }
    }

    void run(double seconds) {
        for (int i = 0, n = static_cast<int>(std::lround(seconds / Step)); i < n; ++i) {
            systems.update(world, Step);
        }
    }

    V position(ECS::Entity e) { return world.getComponent<Transform>(e).position; }
};

void test_physics() {
    "a crate dropped on tiles rests where it rests on one box"_test = [] {
        float rest[2] = {};
        for (const bool tiles : {false, true}) {
            Run scene(tiles);
            const ECS::Entity crate = spawnBody(scene.world, V(10.1f, 2.f), Collider::Box{V(0.5f, 0.5f)}, 20.f);
            scene.run(3.0);
            rest[tiles ? 1 : 0] = scene.position(crate).y;
        }
        expect(near(rest[1], rest[0], 1e-4f)) << "tiles " << rest[1] << " m, box " << rest[0] << " m";
        expect(near(rest[1], 0.5f, 0.01f));
    };

    "a crate sliding across 40 joints keeps the speed it has on one box"_test = [] {
        float x[2] = {};
        float vy[2] = {};
        for (const bool tiles : {false, true}) {
            Run scene(tiles);
            const ECS::Entity crate = spawnBody(scene.world, V(2.f, 0.5f), Collider::Box{V(0.5f, 0.5f)}, 20.f);
            scene.world.getComponent<RigidBody>(crate).fixedRotation = true;
            scene.run(0.5);  // settle
            scene.world.getComponent<RigidBody>(crate).velocity = V(8.f, 0.f);
            scene.run(2.0);
            x[tiles ? 1 : 0] = scene.position(crate).x;
            vy[tiles ? 1 : 0] = std::fabs(scene.world.getComponent<RigidBody>(crate).velocity.y);
        }
        expect(near(x[1], x[0], 1e-3f)) << "tiles " << x[1] << " m, box " << x[0] << " m";
        expect(vy[1] < 0.2f) << "no hop at the joints";
    };

    "a character runs and jumps on tiles as on one box"_test = [] {
        float apex[2] = {};
        float speed[2] = {};
        for (const bool tiles : {false, true}) {
            Run scene(tiles);
            const ECS::Entity hero = scene.world.spawnEntity();
            scene.world.addComponent(hero, Transform{V(5.f, 0.91f)});
            Collider collider = boxCollider(V(0.4f, 0.9f));
            collider.response = Collider::Response::Stop;
            scene.world.addComponent(hero, Collider{collider});
            scene.world.addComponent(hero, RigidBody{70.f});
            scene.world.addComponent(hero, CharacterController{});
            scene.world.addComponent(hero, CharacterInput{});
            scene.run(0.5);
            scene.world.getComponent<CharacterInput>(hero).move = 1.f;
            scene.run(1.0);
            speed[tiles ? 1 : 0] = scene.world.getComponent<RigidBody>(hero).velocity.x;
            expect(scene.world.getComponent<CharacterController>(hero).state.grounded);
            const float rest = scene.position(hero).y;
            scene.world.getComponent<CharacterInput>(hero).jump = true;
            float top = rest;
            for (int i = 0; i < 90; ++i) {
                scene.run(Step);
                top = std::max(top, scene.position(hero).y);
            }
            apex[tiles ? 1 : 0] = top - rest;
        }
        expect(near(speed[1], speed[0], 1e-4f)) << "tiles " << speed[1] << " m/s, box " << speed[0] << " m/s";
        expect(near(apex[1], apex[0], 1e-4f)) << "tiles " << apex[1] << " m, box " << apex[0] << " m";
    };
}

void test_slopes() {
    "fromRows draws the map top row first, with the legend"_test = [] {
        const TileMap map = TileMap::fromRows({"  /#", " /##", "/###"});
        expect(map.width == 4_i && map.height == 3_i);
        expect(map.at(0, 0) == Tile::SlopeUp && map.at(1, 0) == Tile::Solid && map.at(1, 1) == Tile::SlopeUp);
        expect(map.at(0, 2) == Tile::Empty && map.at(2, 2) == Tile::SlopeUp && map.at(3, 2) == Tile::Solid);
        const TileMap gentle = TileMap::fromRows({"ab\\dc"});
        expect(gentle.at(0, 0) == Tile::GentleUpLow && gentle.at(1, 0) == Tile::GentleUpHigh && gentle.at(2, 0) == Tile::SlopeDown);
        expect(gentle.width == 5_i && gentle.at(3, 0) == Tile::GentleDownHigh && gentle.at(4, 0) == Tile::GentleDownLow);
    };

    "a slope's collider is its outline in the cell, around the cell's center"_test = [] {
        TileMap map = TileMap::fromRows({"/a"});
        map.cellSize = 2.f;
        const Collider up = map.tileCollider(0, 0);
        const Shapes::Polygon& points = std::get<Collider::Polygon>(up.shape).points;
        expect(points.count == 3_u && points.vertices[0] == V(-1.f, -1.f) && points.vertices[2] == V(1.f, 1.f));
        expect(points.isConvex());
        const Shapes::Polygon& low = std::get<Collider::Polygon>(map.tileCollider(1, 0).shape).points;
        expect(low.vertices[2] == V(1.f, 0.f)) << "a gentle low cell rises to half height";
        expect(std::holds_alternative<Collider::Box>(TileMap::fromRows({"#"}).tileCollider(0, 0).shape));
        for (int t = 1; t <= 7; ++t) {
            expect(TileMap::outline(static_cast<Tile>(t)).isConvex()) << "tile " << t;
        }
    };

    "edges: a diagonal is always a surface, a side only where no neighbor covers it"_test = [] {
        const TileMap map = TileMap::fromRows({"  /#", " /##", "/###"});
        // SlopeUp (0, 0): bottom, right side, diagonal.
        expect(map.exposedEdge(0, 0, 0)) << "the bottom of the map";
        expect(!map.exposedEdge(0, 0, 1)) << "its right side, against the square (1, 0)";
        expect(map.exposedEdge(0, 0, 2)) << "the diagonal";
        // Square (1, 0): bottom, right, top, left.
        expect(!map.exposedEdge(1, 0, 2)) << "its top, under the slope (1, 1)";
        expect(!map.exposedEdge(1, 0, 3)) << "its left, against the slope's full right side";
        expect(map.exposedEdge(3, 0, 1)) << "the right end of the map";
        // A gentle pair: the low cell's half side and the high cell's half side cover each other.
        const TileMap gentle = TileMap::fromRows({"ab#"});
        expect(!gentle.exposedEdge(0, 0, 1) && !gentle.exposedEdge(1, 0, 3));
        expect(!gentle.exposedEdge(1, 0, 1) && !gentle.exposedEdge(2, 0, 3)) << "the high cell's full right side and the square's left";
        const TileMap step = TileMap::fromRows({"#b"});
        expect(step.exposedEdge(0, 0, 1)) << "a square's right side, only half covered by a high cell's left: a step";
        expect(!step.exposedEdge(1, 0, 3)) << "the high cell's half side, against the square";
    };

    "exposedTowards: out of a slope's diagonal, never out of a buried corner"_test = [] {
        const TileMap map = TileMap::fromRows({"  /#", " /##", "/###"});
        const V diagonal = V(-1.f, 1.f).normalized();
        expect(map.exposedTowards(0, 0, diagonal) && map.exposedTowards(1, 1, diagonal));
        expect(!map.exposedTowards(1, 0, V(-0.6f, 0.8f))) << "the square under the ramp";
        expect(!map.exposedTowards(0, 0, V(0.6f, 0.8f))) << "out of the slope's top corner, its right side covered";
        expect(map.exposedTowards(2, 2, V(0.6f, 0.8f)) == false) << "the top slope's right side is covered by the square (3, 2)";
        expect(map.exposedTowards(3, 2, V(0.6f, 0.8f))) << "the top right corner of the map";
        // The crest, where the ramp meets the plateau: straight up out of the slope's top corner is a way
        // out (the plateau's top goes on from it), tilted right is not (the plateau is there).
        expect(map.exposedTowards(2, 2, V(0.f, 1.f))) << "up out of the crest";
        expect(map.exposedTowards(2, 2, V(-0.3f, 0.954f))) << "between the slope and up";
        expect(!map.exposedTowards(2, 2, V(0.1f, 0.995f))) << "tilted towards the plateau";
        expect(!map.exposedTowards(1, 1, V(0.f, 1.f))) << "up out of a slope's top corner in the ramp: the next slope is there";
        const TileMap pinch = TileMap::fromRows({" #", "# "});
        expect(!pinch.exposedTowards(0, 0, V(0.6f, 0.8f).normalized())) << "towards a tile touching the corner diagonally";
        expect(pinch.exposedTowards(0, 0, V(-0.6f, 0.8f).normalized()));
    };

    "faces of one ramp share a line, each starting where the last ends"_test = [] {
        const TileMap map = rampMap(4, true, 2, 2);
        const V normal = V(-1.f, 2.f).normalized();
        std::vector<TileMap::Face> faces;
        for (int x = 2; x < 10; ++x) {
            const std::optional<TileMap::Face> face = map.faceAlong(x, 2 + (x - 2) / 2, normal);
            expect(face.has_value()) << "cell " << x;
            if (face) {
                faces.push_back(*face);
            }
        }
        for (std::size_t i = 1; i < faces.size(); ++i) {
            expect(faces[i].line == faces[0].line);
            expect(faces[i].to == faces[i - 1].from) << "the faces run down the ramp, right to left";
        }
        expect(!map.faceAlong(0, 1, normal).has_value()) << "a square of the floor has no such face";
        // The square under the second pair of gentle slopes: its top left corner is on the ramp, where
        // the first pair's face ends and the second's starts. A face of no length there, on their line.
        const std::optional<TileMap::Face> corner = map.faceAlong(4, 2, normal);
        expect(corner.has_value() && faces.size() == 8u);
        if (corner && faces.size() == 8u) {
            expect(corner->line == faces[0].line && corner->from == corner->to && corner->from == faces[1].from);
            expect(corner->start == corner->end && near(corner->start, V(2.f, 1.5f), 1e-6f));
        }
    };

    "random oracle: on a ramp of slopes, every contact pushes along the ramp's normal"_test = [] {
        for (const bool gentle : {false, true}) {
            const int steps = gentle ? 15 : 30;
            const TileMap map = rampMap(steps, gentle, 4, 4);
            const Ramp ramp = rampOf(steps, gentle, 4);
            std::mt19937 random(gentle ? 266 : 45);
            std::uniform_real_distribution<float> along(0.35f, 0.65f), size(0.1f, 1.f), sink(0.f, 0.1f), turn(-0.3f, 0.3f);
            int contacts = 0, wrong = 0;
            for (int i = 0; i < 10000; ++i) {
                Collider body;
                const float s = size(random);
                float rotation = 0.f;
                if (i % 3 == 0) {
                    body.shape = Collider::Circle{s};
                } else {
                    body.shape = Collider::Box{V(s, s * 0.6f)};
                    rotation = i % 3 == 1 ? 0.f : turn(random);
                }
                const V surface = ramp.foot + (ramp.top - ramp.foot) * along(random);
                const Transform at{surface + ramp.normal * (reach(body, rotation, -ramp.normal) - sink(random)), rotation};
                const TileMap::CellRange cells = map.cellsUnder(body.boundingBox(at));
                for (int y = cells.y0; y <= cells.y1; ++y) {
                    for (int x = cells.x0; x <= cells.x1; ++x) {
                        if (const std::optional<Collision::Contact> c = map.collide(x, y, map.tileCollider(x, y), body, at)) {
                            ++contacts;
                            wrong += near(c->normal, ramp.normal, 1e-4f) ? 0 : 1;
                        }
                    }
                }
            }
            expect(contacts > 10000_i);
            expect(wrong == 0_i) << (gentle ? "26.6" : "45") << " degrees: " << wrong << " of " << contacts << " contacts off the ramp's normal";
        }
    };

    "a body across the top of a ramp is not pushed back by the slope for its foot on the flat"_test = [] {
        const TileMap map = rampMap(4, false, 2, 6);
        // The top of the ramp: (3 m, 3 m). A box 1 m wide, its bottom 1 cm into the plateau, its left
        // corner over the slope.
        const Collider crate = boxCollider(V(0.5f, 0.5f));
        const Transform at{V(3.3f, 3.f + 0.5f - 0.01f)};
        for (int y = 0; y < map.height; ++y) {
            for (int x = 0; x < map.width; ++x) {
                if (const std::optional<Collision::Contact> c = map.collide(x, y, map.tileCollider(x, y), crate, at)) {
                    expect(c->depth < 0.02f) << "cell (" << x << ", " << y << ") pushes " << c->depth << " m";
                }
            }
        }
    };

    "a body on a ramp gets one pair for the whole ramp"_test = [] {
        ECS::Registry world;
        ECS::SystemManager systems;
        systems.addSystem<System::CollisionSystem>(world);
        const TileMap map = rampMap(10, false, 2, 2);
        const Ramp ramp = rampOf(10, false, 2);
        spawnMap(world, map);
        // A box 1.6 m long, turned to lie on the 45 degree ramp: across more than 3 slopes, 2 cm deep.
        const Collider crate = boxCollider(V(0.8f, 0.4f));
        const float rotation = Math::Pi<float> / 4.f;
        const V surface = ramp.foot + (ramp.top - ramp.foot) * 0.5f;
        const ECS::Entity body = spawnBody(world, surface + ramp.normal * (reach(crate, rotation, -ramp.normal) - 0.02f),
                                           crate.shape, 10.f);
        world.getComponent<Transform>(body).rotation = rotation;
        systems.update(world, Step);
        const std::vector<CollisionPair>& pairs = world.getResource<Contacts>().pairs;
        expect(pairs.size() == 1_u);
        if (pairs.size() == 1) {
            expect(pairs.front().second == body && !pairs.front().tiles->single());
            expect(pairs.front().contact.normal == ramp.normal || near(pairs.front().contact.normal, ramp.normal, 1e-6f));
            expect(near(pairs.front().contact.depth, 0.02f, 1e-4f));
            const CollisionPair::Tiles run = *pairs.front().tiles;
            expect(run.x1 - run.x0 >= 3_i && run.x1 - run.x0 == run.y1 - run.y0) << "from (" << run.x0 << ", " << run.y0 << ") to (" << run.x1 << ", " << run.y1 << ")";
        }
    };
}

/** @brief The same ramp as rampMap(steps, gentle, before, after), from three colliders: floor, one triangle, plateau. */
void spawnPolygonRamp(ECS::Registry& world, int steps, bool gentle, int before, int after, float friction) {
    const float cell = 0.5f;
    const int cells = gentle ? 2 * steps : steps;
    const float width = static_cast<float>(before + cells + after) * cell;
    const float foot = static_cast<float>(before) * cell;
    const float run = static_cast<float>(cells) * cell;
    const float rise = static_cast<float>(steps) * cell;
    const auto add = [&world, friction](V position, Collider::Shape shape) {
        const ECS::Entity e = world.spawnEntity();
        world.addComponent(e, Transform{position});
        Collider collider;
        collider.shape = shape;
        collider.staticFriction = friction;
        collider.kineticFriction = friction;
        world.addComponent(e, collider);
    };
    add(V(width * 0.5f, 0.5f), Collider::Box{V(width * 0.5f, 0.5f)});
    add(V(foot + run * 0.5f, 1.f + rise * 0.5f), Collider::Polygon::slope(V(run * 0.5f, rise * 0.5f)));
    add(V((foot + run + width) * 0.5f, 1.f + rise * 0.5f), Collider::Box{V((width - foot - run) * 0.5f, rise * 0.5f)});
}

void test_slope_physics() {
    "a crate slides down a ramp of slopes as down one triangle"_test = [] {
        const Ramp ramp = rampOf(20, false, 6);
        V end[2];
        float lift[2] = {};
        for (const bool tiles : {false, true}) {
            ECS::Registry world;
            ECS::SystemManager systems;
            Physics::install(world, systems);
            if (tiles) {
                TileMap map = rampMap(20, false, 6, 6);
                map.staticFriction = 0.f;
                map.kineticFriction = 0.f;
                spawnMap(world, map);
            } else {
                spawnPolygonRamp(world, 20, false, 6, 6, 0.f);
            }
            Collider crate = boxCollider(V(0.4f, 0.4f));
            crate.staticFriction = 0.f;
            crate.kineticFriction = 0.f;
            const V start = ramp.foot + (ramp.top - ramp.foot) * 0.8f;
            const ECS::Entity e = spawnBody(world, start + ramp.normal * reach(crate, 0.f, -ramp.normal), crate.shape, 10.f);
            world.getComponent<Collider>(e) = crate;
            world.getComponent<RigidBody>(e).fixedRotation = true;
            for (int i = 0; i < 30; ++i) {
                systems.update(world, Step);
                lift[tiles ? 1 : 0] = std::max(lift[tiles ? 1 : 0], world.getComponent<RigidBody>(e).velocity.dot(ramp.normal));
            }
            end[tiles ? 1 : 0] = world.getComponent<Transform>(e).position;
        }
        expect(near(end[1], end[0], 1e-3f)) << "tiles (" << end[1].x << ", " << end[1].y << "), triangle (" << end[0].x << ", " << end[0].y << ")";
        expect(lift[1] < 0.05f) << "no hop at the joints: " << lift[1] << " m/s off the ramp";
    };

    "a character runs up and over ramps of slopes as over one triangle"_test = [] {
        for (const bool gentle : {false, true}) {
            const int steps = gentle ? 10 : 20;
            const Ramp ramp = rampOf(steps, gentle, 6);
            int airborne[2] = {};
            float highest[2] = {};
            V end[2];
            for (const bool tiles : {false, true}) {
                ECS::Registry world;
                ECS::SystemManager systems;
                Physics::install(world, systems);
                if (tiles) {
                    spawnMap(world, rampMap(steps, gentle, 6, 30));
                } else {
                    spawnPolygonRamp(world, steps, gentle, 6, 30, 0.5f);
                }
                Collider collider = boxCollider(V(0.4f, 0.9f));
                collider.response = Collider::Response::Stop;
                const ECS::Entity hero = spawnBody(world, ramp.foot - V(1.5f, -0.91f), collider.shape, 70.f);
                world.getComponent<Collider>(hero) = collider;
                world.addComponent(hero, CharacterController{});
                world.addComponent(hero, CharacterInput{});
                for (int i = 0; i < 30; ++i) {
                    systems.update(world, Step);
                }
                world.getComponent<CharacterInput>(hero).move = 1.f;
                for (int i = 0; i < 240; ++i) {
                    systems.update(world, Step);
                    airborne[tiles] += world.getComponent<CharacterController>(hero).state.grounded ? 0 : 1;
                    highest[tiles] = std::max(highest[tiles], world.getComponent<Transform>(hero).position.y);
                }
                end[tiles] = world.getComponent<Transform>(hero).position;
            }
            const char* const angle = gentle ? "26.6 degrees: " : "45 degrees: ";
            expect(airborne[1] == airborne[0]) << angle << airborne[1] << " steps off the ground on tiles, " << airborne[0] << " on a triangle";
            expect(end[1].x > ramp.top.x + 1.f && near(end[1].y, ramp.top.y + 0.9f, 1e-3f)) << angle << "it ends on the plateau";
            expect(near(highest[1], highest[0], 1e-4f)) << angle << "it goes as high over the crest: " << highest[1] << " on tiles, " << highest[0];
            expect(near(end[1], end[0], 1e-4f)) << angle << "and as far: " << end[1].x << " on tiles, " << end[0].x;
        }
    };
}
}

void run_tile_map_tests() {
    test_grid();
    test_seams();
    test_detection();
    test_physics();
    test_slopes();
    test_slope_physics();
}
