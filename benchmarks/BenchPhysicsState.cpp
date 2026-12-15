// State of the physics against the success criteria C1 to C8 of the hard
// point ("point dur"): every scenario runs the engine's own systems, as
// registered by Engine::Physics::install(), on an ECS world. Nothing here is
// a copy of engine code: a FAIL is a limit of the engine, not of the bench.
//
// Usage: bench_physics_state [all|C1|C2|...|C8]...
// The program prints what each criterion measures, then a PASS/FAIL line per
// criterion, then two "csv-" lines with every number measured (empty for a
// criterion not run): record_physics_state.sh appends them to the history in
// results/. C1 and C2 are timings: run them pinned to one core, in a
// Release build (see README.md). C3 to C8 do not depend on the machine.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Component/Physics/CharacterController.hpp"
#include "Engine/Component/Physics/CharacterInput.hpp"
#include "Engine/Component/Physics/Collider.hpp"
#include "Engine/Component/Physics/RigidBody.hpp"
#include "Engine/Component/Physics/TileMap.hpp"
#include "Engine/Common/Shapes/Polygon.hpp"
#include "Engine/Component/Transform.hpp"
#include "Engine/Resource/Physics/Contacts.hpp"
#include "Engine/System/Physics/Physics.hpp"

namespace {
    using namespace Engine;
    using Component::Collider;
    using V = Math::Vector2f;

    constexpr double G = 9.80665;  // only for the C6 band; the engine uses its own GravitySettings

    // ------------------------------------------------------------------ helpers

    /** Seeded generator with the same output on every compiler (std distributions differ). */
    struct Random {
        std::uint64_t state;
        explicit Random(std::uint64_t seed) : state(seed) {}
        std::uint64_t next() {
            std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }
        double uniform(double low, double high) { return low + (high - low) * static_cast<double>(next() >> 11) * 0x1.0p-53; }
    };

    /** A world with every physics system, in the engine's order. */
    struct Scene {
        ECS::Registry world;  // declared first: outlives the systems
        ECS::SystemManager systems;
        std::vector<ECS::Entity> bodies;

        /** @param continuousFraction CollisionSettings::continuousFraction: infinity turns continuous collision off. */
        explicit Scene(float continuousFraction = Resource::CollisionSettings{}.continuousFraction) {
            Resource::CollisionSettings settings;
            settings.continuousFraction = continuousFraction;
            world.setResource<Resource::CollisionSettings>(settings);
            Physics::install(world, systems);
        }

        ECS::Entity scenery(const Collider::Shape& shape, const V& center) {
            const ECS::Entity e = world.spawnEntity();
            world.addComponent(e, Component::Transform{center, 0.f});
            Collider collider;
            collider.shape = shape;
            world.addComponent(e, collider);
            return e;
        }

        /** A block of `columns` x `rows` solid tiles of `cell` m, its bottom-left corner at (0, 0). */
        ECS::Entity tiles(int columns, int rows, float cell) {
            Component::TileMap map;
            map.cellSize = cell;
            map.resize(columns, rows);
            map.fill(0, 0, columns - 1, rows - 1, Component::TileMap::Tile::Solid);
            return tiles(map);
        }

        ECS::Entity tiles(const Component::TileMap& map) {
            const ECS::Entity e = world.spawnEntity();
            world.addComponent(e, map);
            return e;
        }

        /** The tiles of `map` as one static entity each (the level before experiment E1). */
        void tileEntities(const Component::TileMap& map) {
            for (int x = 0; x < map.width; ++x) {
                for (int y = 0; y < map.height; ++y) {
                    if (map.at(x, y) == Component::TileMap::Tile::Empty) continue;
                    const ECS::Entity e = world.spawnEntity();
                    world.addComponent(e, map.tileTransform(x, y));
                    world.addComponent(e, map.tileCollider(x, y));
                }
            }
        }

        ECS::Entity body(const Collider::Shape& shape, const V& center, float mass, bool fixedRotation = false) {
            const ECS::Entity e = scenery(shape, center);
            Component::RigidBody rigid;
            rigid.mass = mass;
            rigid.fixedRotation = fixedRotation;
            world.addComponent(e, rigid);
            bodies.push_back(e);
            return e;
        }

        /** The character of the showcase demo: 70 kg, 0.8 x 1.8 m, default controller. */
        ECS::Entity hero(const V& center) {
            const ECS::Entity e = world.spawnEntity();
            world.addComponent(e, Component::Transform{center, 0.f});
            Component::RigidBody rigid;
            rigid.mass = 70.f;
            world.addComponent(e, rigid);
            Collider collider;
            collider.shape = Collider::Box{{0.4f, 0.9f}};
            collider.restitution = 0.f;
            collider.staticFriction = 0.6f;
            collider.kineticFriction = 0.5f;
            collider.response = Collider::Response::Stop;
            world.addComponent(e, collider);
            world.addComponent(e, Component::CharacterController{});
            world.addComponent(e, Component::CharacterInput{});
            bodies.push_back(e);
            return e;
        }

        void step(double dt = Physics::Step) { systems.update(world, dt); }
        void run(double seconds, double dt = Physics::Step) {
            for (int i = 0, n = static_cast<int>(std::lround(seconds / dt)); i < n; ++i) step(dt);
        }

        V position(ECS::Entity e) { return world.getComponent<Component::Transform>(e).position; }
        Component::CharacterInput& input(ECS::Entity e) { return world.getComponent<Component::CharacterInput>(e); }
    };

    /** Results of the criteria run, printed at the end. */
    struct Verdicts {
        struct Line { std::string id, what; bool pass; };
        std::vector<Line> lines;
        void add(const char* id, bool pass, const char* format, double value) {
            char text[160];
            std::snprintf(text, sizeof text, format, value);
            lines.push_back({id, text, pass});
        }

        /** The numbers of the history, in this order: one column each in results/physics_state.csv. */
        static constexpr std::array<const char*, 15> Columns{
            "c1_median_ms", "c1_worst_ms", "c1_tiles_ms", "c1_lost", "c2_bodies", "c3_through", "c3_extra_through", "c4_sink_mm", "c4_rise_mm",
            "c5_moved_mm", "c6_worst_mm", "c7_identical", "c8_worst_um", "passed", "run"};
        std::array<std::string, Columns.size()> values{};

        void measure(const char* column, double value) {
            for (std::size_t i = 0; i < Columns.size(); ++i) {
                if (std::strcmp(Columns[i], column) == 0) {
                    char text[32];
                    std::snprintf(text, sizeof text, "%.6g", value);
                    values[i] = text;
                    return;
                }
            }
        }

        void printCsv() {
            measure("run", static_cast<double>(lines.size()));
            int passed = 0;
            for (const Line& line : lines) passed += line.pass ? 1 : 0;
            measure("passed", passed);
            std::printf("csv-header: ");
            for (std::size_t i = 0; i < Columns.size(); ++i) std::printf("%s%s", i ? "," : "", Columns[i]);
            std::printf("\ncsv-values: ");
            for (std::size_t i = 0; i < values.size(); ++i) std::printf("%s%s", i ? "," : "", values[i].c_str());
            std::printf("\n");
        }
    };

    double millis(std::chrono::steady_clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

    double median(std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return values[values.size() / 2];
    }

    // ------------------------------------------------------------------ C1, C2: cost of a step

    constexpr int RoomColumns = 100, RoomRows = 60;  // the flat block of E0 and E1: 6 000 tiles of 0.5 m, 50 x 30 m
    constexpr int ReliefBase = 59;                    // the relief: 59 full rows, up to 3 more, 2 less in the valleys
    constexpr float Tile = 0.5f;

    /**
     * The ground of the reference room: `base` full rows of solid tiles of
     * 0.5 m under a relief of 25 columns, repeated: flat (4), 45 degrees up 3
     * rows (3), flat (4), 26.6 degrees down 3 rows (6), flat (2), 45 degrees
     * down 2 rows into a valley (2), 26.6 degrees up out of it (4). 15 slopes
     * in 25 columns: crests, feet and a valley, at both angles, both ways.
     */
    Component::TileMap relief(int columns, int base) {
        using T = Component::TileMap::Tile;
        struct Column { int rise; T top; };  // full rows above (below) the base, then the tile on them
        static constexpr Column Pattern[25] = {
            {0, T::Empty}, {0, T::Empty}, {0, T::Empty}, {0, T::Empty},
            {0, T::SlopeUp}, {1, T::SlopeUp}, {2, T::SlopeUp},
            {3, T::Empty}, {3, T::Empty}, {3, T::Empty}, {3, T::Empty},
            {2, T::GentleDownHigh}, {2, T::GentleDownLow}, {1, T::GentleDownHigh}, {1, T::GentleDownLow},
            {0, T::GentleDownHigh}, {0, T::GentleDownLow},
            {0, T::Empty}, {0, T::Empty},
            {-1, T::SlopeDown}, {-2, T::SlopeDown},
            {-2, T::GentleUpLow}, {-2, T::GentleUpHigh}, {-1, T::GentleUpLow}, {-1, T::GentleUpHigh},
        };
        Component::TileMap map;
        map.cellSize = Tile;
        map.resize(columns, base + 3);
        for (int x = 0; x < columns; ++x) {
            const Column& column = Pattern[x % 25];
            const int full = base + column.rise;
            map.fill(x, 0, x, full - 1, T::Solid);
            if (column.top != T::Empty) map.set(x, full, column.top);
        }
        return map;
    }

    struct TileCount { int tiles, slopes; };

    TileCount countTiles(const Component::TileMap& map) {
        TileCount count{0, 0};
        for (const Component::TileMap::Tile tile : map.cells) {
            count.tiles += tile != Component::TileMap::Tile::Empty;
            count.slopes += tile != Component::TileMap::Tile::Empty && tile != Component::TileMap::Tile::Solid;
        }
        return count;
    }

    /** What the reference room's ground is made of. */
    enum class Ground {
        Relief,          // the relief, a TileMap: the reference since the slopes (E1b)
        ReliefEntities,  // the same tiles, one static entity each: the relief before E1
        Flat,            // the 100 x 60 block of E0 and E1, a TileMap
    };

    /**
     * The reference room: about 6 000 static tiles of 0.5 m (Ground), two
     * walls from the bottom of the map, and `count` dynamic bodies (boxes and
     * circles of 0.5 to 1 m, 10 to 50 kg) dropped above the ground's highest
     * point on a jittered grid of 25 per row.
     */
    std::unique_ptr<Scene> referenceRoom(int count, Ground ground = Ground::Relief) {
        auto scene = std::make_unique<Scene>();
        float top = Tile * RoomRows;
        if (ground == Ground::Flat) {
            scene->tiles(RoomColumns, RoomRows, Tile);
        } else {
            const Component::TileMap map = relief(RoomColumns, ReliefBase);
            top = Tile * static_cast<float>(map.height);
            if (ground == Ground::Relief) scene->tiles(map);
            else scene->tileEntities(map);
        }
        const float width = Tile * RoomColumns;
        const float rows = static_cast<float>((count + 24) / 25);
        const float wallHalf = (top + 1.5f * rows + 10.f) / 2.f;
        scene->scenery(Collider::Box{{0.25f, wallHalf}}, {-0.25f, wallHalf});
        scene->scenery(Collider::Box{{0.25f, wallHalf}}, {width + 0.25f, wallHalf});
        Random random(65);
        for (int i = 0; i < count; ++i) {
            const V at{2.f * (i % 25) + 1.f + static_cast<float>(random.uniform(-0.3, 0.3)), top + 1.f + 1.5f * (i / 25)};
            const float size = static_cast<float>(random.uniform(0.25, 0.5));
            const float mass = static_cast<float>(random.uniform(10.0, 50.0));
            if (i % 2 == 0) scene->body(Collider::Box{{size, size}}, at, mass);
            else scene->body(Collider::Circle{size}, at, mass);
        }
        return scene;
    }

    struct StepTimes { double median, worst; };

    /** Times `steps` full steps (every physics system) after `warmup` steps. */
    StepTimes timeSteps(Scene& scene, int warmup, int steps) {
        scene.run(warmup * Physics::Step);
        std::vector<double> samples;
        samples.reserve(static_cast<std::size_t>(steps));
        for (int i = 0; i < steps; ++i) {
            const auto start = std::chrono::steady_clock::now();
            scene.step();
            samples.push_back(millis(std::chrono::steady_clock::now() - start));
        }
        const double worst = *std::max_element(samples.begin(), samples.end());
        return {median(samples), worst};
    }

    /**
     * Bodies no longer in the reference room: under the bottom of the ground
     * or past a wall. Each one went through the ground or a wall: the step
     * then costs less than it would with them all in.
     */
    int lostBodies(Scene& room) {
        int lost = 0;
        for (const ECS::Entity body : room.bodies) {
            const V at = room.position(body);
            lost += at.y < 0.f || at.x < 0.f || at.x > Tile * RoomColumns;
        }
        return lost;
    }

    void criterion1(Verdicts& verdicts) {
        const TileCount count = countTiles(relief(RoomColumns, ReliefBase));
        std::printf("\n== C1  Cost of a full step, reference room (%d tiles, %d of them slopes, + 500 bodies)\n", count.tiles, count.slopes);
        {
            auto tiles = referenceRoom(0);
            const StepTimes t = timeSteps(*tiles, 10, 120);
            std::printf("   tiles alone            median %7.3f ms   worst %7.3f ms\n", t.median, t.worst);
            verdicts.measure("c1_tiles_ms", t.median);
            auto entities = referenceRoom(0, Ground::ReliefEntities);
            const StepTimes e = timeSteps(*entities, 10, 120);
            std::printf("   (the same tiles as entities, the level before E1: median %.3f ms)\n", e.median);
        }
        auto room = referenceRoom(500);
        const StepTimes t = timeSteps(*room, 120, 600);  // from 2 s to 12 s: landing, sliding down the slopes, piling
        const int lost = lostBodies(*room);
        std::printf("   tiles + 500 bodies     median %7.3f ms   worst %7.3f ms   (600 steps after 2 s of fall)\n", t.median, t.worst);
        std::printf("   bodies lost by 12 s: %d of 500 (through the ground or a wall: a cheaper step)\n", lost);
        verdicts.add("C1", t.median <= 4.0 && t.worst <= 8.0, "median step %.2f ms (<= 4 ms), worst <= 8 ms", t.median);
        if (lost > 0) verdicts.lines.back().what += ", " + std::to_string(lost) + " of 500 bodies lost";
        verdicts.measure("c1_median_ms", t.median);
        verdicts.measure("c1_worst_ms", t.worst);
        verdicts.measure("c1_lost", lost);
        std::printf("   worst step: %.2f ms (threshold 8 ms)\n", t.worst);
        {
            auto entities = referenceRoom(500, Ground::ReliefEntities);
            const StepTimes e = timeSteps(*entities, 120, 600);
            std::printf("   (same room, tiles as entities: median %.3f ms, worst %.3f ms, %d bodies lost)\n", e.median, e.worst,
                        lostBodies(*entities));
            auto flat = referenceRoom(500, Ground::Flat);
            const StepTimes f = timeSteps(*flat, 120, 600);
            std::printf("   (flat block of E0 and E1, 6 000 tiles: median %.3f ms, worst %.3f ms, %d bodies lost)\n", f.median, f.worst,
                        lostBodies(*flat));
        }
    }

    void criterion2(Verdicts& verdicts) {
        std::printf("\n== C2  Capacity: dynamic bodies in the reference room within 4 ms (median step)\n");
        int capacity = 0;
        for (const int count : {100, 250, 500, 1000, 2000, 4000}) {
            auto room = referenceRoom(count);
            const StepTimes t = timeSteps(*room, 120, 300);
            std::printf("   %5d bodies           median %7.3f ms   worst %7.3f ms   %d lost\n", count, t.median, t.worst, lostBodies(*room));
            if (t.median <= 4.0) capacity = count;
            else break;
        }
        verdicts.add("C2", capacity >= 2000, "%.0f bodies within 4 ms (>= 2 000)", capacity);
        verdicts.measure("c2_bodies", capacity);
    }

    // ------------------------------------------------------------------ C3: tunneling

    constexpr float Off = std::numeric_limits<float>::infinity();  // continuousFraction: continuous collision off
    constexpr float On = Resource::CollisionSettings{}.continuousFraction;
    constexpr float Half = 0.125f;  // half the thickness of every obstacle of C3
    constexpr float Wide = 100.f;   // half the width of a platform: a shot bouncing off cannot go round it in 1.5 s

    /** A regular hexagon of circumradius `radius`, centered on its vertex average. */
    Shapes::Polygon hexagon(float radius) {
        const float h = radius * std::sqrt(3.f) / 2.f;
        return {V(radius, 0.f), V(radius / 2.f, h), V(-radius / 2.f, h), V(-radius, 0.f), V(-radius / 2.f, -h), V(radius / 2.f, -h)};
    }

    /** A projectile of C3's series: its shape, how far it reaches from its center, its rotation and spin. */
    struct Projectile {
        Collider::Shape shape;
        float reach;
        float rotation;
        float spin;
    };

    /**
     * A ball (unless `balls` is false), a crate (sides up to 2:1) or a
     * hexagon, 0.05 to 0.3 m, turned, spinning up to 20 rad/s. Its center is
     * its Transform's position.
     */
    Projectile projectile(Random& random, bool balls) {
        const float size = static_cast<float>(random.uniform(0.05, 0.3));
        Projectile p{Collider::Circle{size}, size, static_cast<float>(random.uniform(0.0, 6.2832)), static_cast<float>(random.uniform(-20.0, 20.0))};
        switch (balls ? random.next() % 3 : 1 + random.next() % 2) {
            case 1: {
                const V half(size, std::clamp(size * static_cast<float>(random.uniform(0.5, 2.0)), 0.05f, 0.3f));
                p.shape = Collider::Box{half};
                p.reach = half.length();
                break;
            }
            case 2: p.shape = Collider::Polygon{hexagon(size)}; break;
            default: break;
        }
        return p;
    }

    /** Puts a projectile in the scene, at `center` with `velocity`. */
    ECS::Entity launch(Scene& scene, const Projectile& p, const V& center, const V& velocity) {
        const ECS::Entity e = scene.body(p.shape, center, 1.f);
        scene.world.getComponent<Component::Transform>(e).rotation = p.rotation;
        Component::RigidBody& body = scene.world.getComponent<Component::RigidBody>(e);
        body.velocity = velocity;
        body.angularVelocity = p.spin;
        return e;
    }

    /** Steps a shot for 1.5 s: whether `past` says its center ended a step past the obstacle. */
    template <typename Past>
    bool wentThrough(Scene& scene, ECS::Entity projectile, const Past& past) {
        for (int i = 0; i < 90; ++i) {
            scene.step();
            if (past(scene.position(projectile))) return true;
        }
        return false;
    }

    struct SeriesResult { int through = 0; double slowest = 1e9; };

    /** `shots` shots of a series, seeded: fire(random, fraction, speed) sets the launch speed and says if it went through. */
    template <typename Fire>
    SeriesResult series(int shots, std::uint64_t seed, float fraction, const Fire& fire) {
        Random random(seed);
        SeriesResult result;
        for (int i = 0; i < shots; ++i) {
            double speed = 0.0;
            if (fire(random, fraction, speed)) {
                ++result.through;
                result.slowest = std::min(result.slowest, speed);
            }
        }
        return result;
    }

    /** The series of E0: balls of radius 0.1 m at the platform, by speed at launch; and the slowest impact that went through. */
    struct BallSeries { std::array<int, 6> shots{}, through{}; double slowest = 1e9; };

    BallSeries ballSeries(float fraction) {
        constexpr int Shots = 10000, Buckets = 6;
        constexpr float Radius = 0.1f;
        BallSeries result;
        Random random(3);
        for (int shot = 0; shot < Shots; ++shot) {
            const double speed = random.uniform(0.0, 60.0);
            const double angle = random.uniform(-0.5236, 0.5236);
            const double height = random.uniform(0.5, 3.0);
            Scene scene(fraction);
            scene.scenery(Collider::Box{{Wide, Half}}, {0.f, 0.f});
            const ECS::Entity ball = scene.body(Collider::Circle{Radius}, {0.f, static_cast<float>(Half + Radius + height)}, 1.f);
            scene.world.getComponent<Component::RigidBody>(ball).velocity =
                V{static_cast<float>(speed * std::sin(angle)), static_cast<float>(-speed * std::cos(angle))};
            bool crossed = false;
            for (int i = 0; i < 90 && !crossed; ++i) {
                const double impact = scene.world.getComponent<Component::RigidBody>(ball).velocity.length();
                scene.step();
                crossed = scene.position(ball).y < -Half;
                if (crossed) result.slowest = std::min(result.slowest, impact);
            }
            const std::size_t bucket = static_cast<std::size_t>(std::min(Buckets - 1, static_cast<int>(speed / 10.0)));
            ++result.shots[bucket];
            result.through[bucket] += crossed ? 1 : 0;
        }
        return result;
    }

    void criterion3(Verdicts& verdicts) {
        std::printf("\n== C3  Tunneling: shots from 0 to 60 m/s at obstacles 0.25 m thick, whole engine\n");
        std::printf("   (in parentheses: the same shots without continuous collision, the engine before E3)\n");
        std::printf("   series of E0: 10 000 balls of radius 0.1 m, 1 kg, aimed down within 30 deg of the vertical,\n");
        std::printf("   0.5 to 3 m above a platform; through = its center ends below the platform\n");
        std::printf("   (platforms 200 m wide since E3: on the 20 m one of E0 to E2, 2 balls bounced round its end)\n");
        const BallSeries balls = ballSeries(On);
        const BallSeries before = ballSeries(Off);
        int ballsThrough = 0, ballsBefore = 0;
        for (std::size_t b = 0; b < balls.shots.size(); ++b) {
            std::printf("   %2d-%2d m/s   %5d shots   %5d through (%5.1f %%)   (%5d)\n", 10 * static_cast<int>(b), 10 * static_cast<int>(b) + 10,
                        balls.shots[b], balls.through[b], 100.0 * balls.through[b] / std::max(1, balls.shots[b]), before.through[b]);
            ballsThrough += balls.through[b];
            ballsBefore += before.through[b];
        }
        std::printf("   buckets: speed at launch; gravity adds up to 7.7 m/s before the impact\n");
        if (balls.slowest < 1e9) std::printf("   slowest impact that went through: %.2f m/s\n", balls.slowest);
        if (before.slowest < 1e9) std::printf("   (slowest that went through before: %.2f m/s)\n", before.slowest);

        std::printf("   series of 2 000 shots: balls, crates (sides up to 2:1) and hexagons of 0.05 to 0.3 m,\n");
        std::printf("   turned and spinning up to 20 rad/s, 0.5 to 3 m away, within 30 deg of the obstacle's normal\n");
        // Each returns whether the shot went through, and sets the speed it was launched at.
        const auto platform = [](bool tiles) {
            return [tiles](Random& random, float fraction, double& speed) {
                speed = random.uniform(0.0, 60.0);
                const double angle = random.uniform(-0.5236, 0.5236);
                const float height = static_cast<float>(random.uniform(0.5, 3.0));
                const Projectile p = projectile(random, tiles);
                const float x = static_cast<float>(random.uniform(-3.0, 3.0));  // tiles: anywhere on a cell, joints included
                Scene scene(fraction);
                if (tiles) {
                    Component::TileMap map;
                    map.cellSize = 2.f * Half;
                    map.origin = {-Wide, -Half};
                    map.resize(800, 1);
                    map.fill(0, 0, 799, 0, Component::TileMap::Tile::Solid);
                    scene.tiles(map);
                } else {
                    scene.scenery(Collider::Box{{Wide, Half}}, {0.f, 0.f});
                }
                const ECS::Entity e = launch(scene, p, {x, Half + p.reach + height},
                                             V{static_cast<float>(speed * std::sin(angle)), static_cast<float>(-speed * std::cos(angle))});
                return wentThrough(scene, e, [](const V& at) { return at.y < -Half; });
            };
        };
        const auto wall = [](Random& random, float fraction, double& speed) {
            speed = random.uniform(0.0, 60.0);
            const double angle = random.uniform(-0.5236, 0.5236);
            const Projectile p = projectile(random, true);
            const V start{-(Half + p.reach + static_cast<float>(random.uniform(0.5, 3.0))), static_cast<float>(random.uniform(-2.0, 2.0))};
            Scene scene(fraction);
            scene.scenery(Collider::Box{{Half, 100.f}}, {0.f, 0.f});  // high enough that no shot goes over it
            const ECS::Entity e = launch(scene, p, start, V{static_cast<float>(speed * std::cos(angle)), static_cast<float>(speed * std::sin(angle))});
            return wentThrough(scene, e, [](const V& at) { return at.x > Half; });
        };
        const auto plank = [](Random& random, float fraction, double& speed) {
            speed = random.uniform(0.0, 60.0);
            const float aim = static_cast<float>(random.uniform(-0.5236, 0.5236));
            const float turn = static_cast<float>(random.uniform(-0.7854, 0.7854));
            const V along{std::cos(turn), std::sin(turn)};
            const V normal{-std::sin(turn), std::cos(turn)};
            const Projectile p = projectile(random, true);
            const V start = normal * (Half + p.reach + static_cast<float>(random.uniform(0.5, 3.0))) + along * static_cast<float>(random.uniform(-3.0, 3.0));
            Scene scene(fraction);
            const ECS::Entity e0 = scene.scenery(Collider::Box{{Wide, Half}}, {0.f, 0.f});
            scene.world.getComponent<Component::Transform>(e0).rotation = turn;
            const ECS::Entity e = launch(scene, p, start, (-normal).rotated(aim) * static_cast<float>(speed));
            return wentThrough(scene, e, [&](const V& at) { return at.dot(normal) < -Half; });
        };
        const auto moving = [](Random& random, float fraction, double& speed) {
            speed = random.uniform(0.0, 60.0);
            const double angle = random.uniform(-0.5236, 0.5236);
            const float height = static_cast<float>(random.uniform(0.5, 3.0));
            const float rise = static_cast<float>(random.uniform(-10.0, 10.0));
            const Projectile p = projectile(random, true);
            Scene scene(fraction);
            const ECS::Entity lift = scene.body(Collider::Box{{Wide, Half}}, {0.f, 0.f}, 0.f);  // kinematic
            scene.world.getComponent<Component::RigidBody>(lift).velocity = {0.f, rise};
            const ECS::Entity e = launch(scene, p, {0.f, Half + p.reach + height},
                                         V{static_cast<float>(speed * std::sin(angle)), static_cast<float>(-speed * std::cos(angle))});
            return wentThrough(scene, e, [&](const V& at) { return at.y - scene.position(lift).y < -Half; });
        };

        int extraThrough = 0, extraBefore = 0;
        const auto report = [&](const char* name, std::uint64_t seed, const auto& fire) {
            const SeriesResult now = series(2000, seed, On, fire);
            const SeriesResult then = series(2000, seed, Off, fire);
            std::printf("   %-40s %5d through (%5d)", name, now.through, then.through);
            if (now.through > 0) std::printf("   slowest launch through: %.2f m/s", now.slowest);
            std::printf("\n");
            extraThrough += now.through;
            extraBefore += then.through;
        };
        report("crates and hexagons, same platform", 31, platform(false));
        report("platform of tiles, one row of 0.25 m", 32, platform(true));
        report("wall, shot from the side", 33, wall);
        report("plank turned up to 45 deg", 34, plank);
        report("platform moving up or down at 0-10 m/s", 35, moving);
        std::printf("   all: %d of 20 000 through (%d before: %d balls, %d in the new series)\n", ballsThrough + extraThrough,
                    ballsBefore + extraBefore, ballsBefore, extraBefore);
        std::printf("   before E3, a step that carried the center past the middle of an obstacle pushed it out on the far\n");
        std::printf("   side: for the balls, v * dt > 0.125 + 0.1 m, so v > 13.5 m/s (skipping it whole: v > 27 m/s)\n");
        verdicts.add("C3", ballsThrough + extraThrough == 0, "%.0f of 20 000 shots went through (0)", ballsThrough + extraThrough);
        verdicts.measure("c3_through", ballsThrough);
        verdicts.measure("c3_extra_through", extraThrough);
    }

    // ------------------------------------------------------------------ C4: stack

    void criterion4(Verdicts& verdicts) {
        std::printf("\n== C4  Stack of 10 crates of 1 m (20 kg each) on the ground for 10 s\n");
        Scene scene;
        scene.scenery(Collider::Box{{5.f, 0.5f}}, {0.f, -0.5f});
        std::vector<ECS::Entity> crates;
        for (int i = 0; i < 10; ++i) crates.push_back(scene.body(Collider::Box{{0.5f, 0.5f}}, {0.f, 0.5f + i}, 20.f));
        const float before = scene.position(crates.back()).y;
        // Measured on every step from 1 s (time to land) to 10 s: one sample at 10 s can fall
        // between two oscillations of a stack that never settles.
        scene.run(1.0);
        double sink = 0.0, rise = 0.0;
        float drift = 0.f;
        for (int i = 0; i < 540; ++i) {
            scene.step();
            const double loss = before - scene.position(crates.back()).y;
            sink = std::max(sink, loss);
            rise = std::max(rise, -loss);
            for (const ECS::Entity c : crates) drift = std::max(drift, std::fabs(scene.position(c).x));
        }
        std::printf("   top crate at 10 s:            %8.1f mm lower\n", 1000.0 * (before - scene.position(crates.back()).y));
        std::printf("   from 1 to 10 s, top crate up to %8.1f mm lower and up to %8.1f mm higher\n", 1000.0 * sink, 1000.0 * rise);
        std::printf("   largest sideways drift of a crate: %.3f mm\n", 1000.0 * drift);
        verdicts.add("C4", sink <= 0.01 && rise <= 0.01 && drift <= 0.01,
                     "top of the stack up to %.0f mm lower from 1 to 10 s (<= 10 mm, no rise)", 1000.0 * sink);
        verdicts.measure("c4_sink_mm", 1000.0 * sink);
        verdicts.measure("c4_rise_mm", 1000.0 * rise);
    }

    // ------------------------------------------------------------------ C5: heavy crate

    void criterion5(Verdicts& verdicts) {
        std::printf("\n== C5  400 kg crate pushed by the character for 1.5 s (static friction 1 962 N > push 1 000 N)\n");
        Scene scene;
        scene.scenery(Collider::Box{{50.f, 0.5f}}, {0.f, -0.5f});
        const ECS::Entity crate = scene.body(Collider::Box{{0.7f, 0.7f}}, {18.f, 0.7f}, 400.f);
        const ECS::Entity hero = scene.hero({18.f - 0.7f - 0.4f - 0.01f, 0.91f});  // against it, as in the demo's self-test
        scene.run(0.5);
        const float before = scene.position(crate).x;
        scene.input(hero).move = 1.f;
        scene.run(1.5);
        const double moved = scene.position(crate).x - before;
        std::printf("   the crate moved %.2f mm\n", 1000.0 * moved);
        verdicts.add("C5", std::fabs(moved) <= 0.001, "crate moved %.2f mm (<= 1 mm)", 1000.0 * moved);
        verdicts.measure("c5_moved_mm", 1000.0 * moved);
    }

    // ------------------------------------------------------------------ C6: jump height

    struct Jump { double height, drawn; };

    /**
     * Jump height (apex of the center minus its rest height) of the showcase
     * character: 0.5 s at rest, then the button held for 1.5 s (the full
     * jump), with displayed frames of the durations `nextFrame` returns.
     * Through the engine's game loop (Physics::FixedStep: steps of
     * Physics::Step, bodies drawn between two steps) or, `fixedStep` false,
     * the loop before E2 (and E0's measure): one step per frame, of the
     * frame's duration. `height` is the highest step, `drawn` the highest
     * position drawn on a frame.
     */
    template<typename NextFrame>
    Jump jump(NextFrame&& nextFrame, bool fixedStep) {
        Scene scene;
        scene.scenery(Collider::Box{{50.f, 0.5f}}, {0.f, -0.5f});
        const ECS::Entity hero = scene.hero({0.f, 0.91f});
        Physics::FixedStep clock;
        double apex = 0.0, drawn = 0.0;
        // One frame: its steps; the highest of them. Then where the frame draws the hero.
        const auto frame = [&](double seconds) {
            const int steps = fixedStep ? clock.advance(seconds) : 1;
            for (int i = 0; i < steps; ++i) {
                scene.step(fixedStep ? Physics::Step : seconds);
                apex = std::max(apex, static_cast<double>(scene.position(hero).y));
            }
            if (fixedStep) {
                scene.world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{static_cast<float>(clock.alpha())});
            }
            drawn = std::max(drawn, static_cast<double>(Physics::interpolated(scene.world, hero).position.y));
        };
        for (double t = 0.0; t < 0.5;) { const double seconds = nextFrame(); frame(seconds); t += seconds; }
        const double rest = scene.position(hero).y;
        apex = drawn = rest;
        scene.input(hero).jump = true;
        for (double t = 0.0; t < 1.5;) { const double seconds = nextFrame(); frame(seconds); t += seconds; }
        return {apex - rest, drawn - rest};
    }

    void criterion6(Verdicts& verdicts) {
        std::printf("\n== C6  Jump height (jumpHeight 2.5 m) displayed at 30 to 240 Hz, through Physics::FixedStep\n");
        const double high = 2.5 + G * Physics::Step * Physics::Step / 8.0;
        std::printf("   band: 2.5 m (-0.1 mm for float rounding) to 2.5 m + g Step^2 / 8 = %.4f m: the physics always steps 1/60 s\n", high);
        bool all = true, same = true;
        double worst = 0.0, first = -1.0;
        const auto show = [&](const char* name, const Jump& j) {
            const bool ok = j.height >= 2.5 - 1e-4 && j.height <= high;
            all = all && ok;
            worst = std::max(worst, std::fabs(j.height - 2.5));
            if (first < 0.0) first = j.height;
            same = same && j.height == first;
            std::printf("   %-24s %8.4f m   drawn %7.4f m   %s\n", name, j.height, j.drawn, ok ? "in" : "OUT");
        };
        for (const double hz : {30.0, 60.0, 144.0, 240.0}) {
            const double frame = 1.0 / hz;
            show((std::to_string(static_cast<int>(hz)) + " Hz, constant").c_str(), jump([frame] { return frame; }, true));
        }
        Random random(6);
        show("varying, 30 to 240 Hz", jump([&random] { return random.uniform(1.0 / 240.0, 1.0 / 30.0); }, true));
        std::printf("   the five heights are %s; drawn: the highest frame, up to a step behind\n", same ? "bit-identical" : "NOT identical");
        Random before(6);
        const Jump old = jump([&before] { return before.uniform(1.0 / 240.0, 1.0 / 30.0); }, false);
        std::printf("   (the loop before E2, one step of the frame's duration, varying 30 to 240 Hz: %.4f m, %.1f mm off)\n", old.height,
                    1000.0 * std::fabs(old.height - 2.5));
        verdicts.add("C6", all && same, "worst jump %.1f mm away from 2.5 m", 1000.0 * worst);
        verdicts.measure("c6_worst_mm", 1000.0 * worst);
    }

    // ------------------------------------------------------------------ C7: determinism

    /** FNV-1a over the bits of every body's position, rotation and velocities. */
    std::uint64_t hashState(Scene& scene) {
        std::uint64_t hash = 0xCBF29CE484222325ull;
        const auto mix = [&hash](float value) {
            std::uint32_t bits;
            std::memcpy(&bits, &value, sizeof bits);
            for (int i = 0; i < 4; ++i) { hash ^= (bits >> (8 * i)) & 0xFFu; hash *= 0x100000001B3ull; }
        };
        for (const ECS::Entity e : scene.bodies) {
            const auto& transform = scene.world.getComponent<Component::Transform>(e);
            const auto& rigid = scene.world.getComponent<Component::RigidBody>(e);
            mix(transform.position.x); mix(transform.position.y); mix(transform.rotation);
            mix(rigid.velocity.x); mix(rigid.velocity.y); mix(rigid.angularVelocity);
        }
        return hash;
    }

    /**
     * The relief of the reference room over 40 columns (7 full rows: 335
     * tiles, 22 of them slopes), 200 bodies and a character running and
     * jumping on a script, over the slopes: hashes every 1 000 steps.
     */
    std::vector<std::uint64_t> replay(int steps, bool displayed = false) {
        Scene scene;
        scene.tiles(relief(40, 7));
        scene.scenery(Collider::Box{{0.25f, 22.5f}}, {-0.25f, 22.5f});
        scene.scenery(Collider::Box{{0.25f, 22.5f}}, {20.25f, 22.5f});
        Random random(7);
        for (int i = 0; i < 200; ++i) {
            const V at{1.f + 1.8f * (i % 10) + static_cast<float>(random.uniform(-0.2, 0.2)), 6.f + 1.2f * (i / 10)};
            const float size = static_cast<float>(random.uniform(0.2, 0.4));
            if (i % 2 == 0) scene.body(Collider::Box{{size, size}}, at, 20.f);
            else scene.body(Collider::Circle{size}, at, 20.f);
        }
        const ECS::Entity hero = scene.hero({10.f, 6.f});
        std::vector<std::uint64_t> hashes;
        const auto step = [&](int i) {
            auto& input = scene.input(hero);
            input.move = (i / 240) % 2 == 0 ? 1.f : -1.f;  // runs 4 s one way, 4 s the other
            input.jump = i % 90 < 30;                        // jumps every 1.5 s
            scene.step();
            if (i % 1000 == 0) hashes.push_back(hashState(scene));
        };
        if (!displayed) {
            for (int i = 1; i <= steps; ++i) step(i);
            return hashes;
        }
        // As a game loop shows it: frames of 1/240 to 1/30 s through Physics::FixedStep, bodies drawn between steps.
        Physics::FixedStep clock;
        Random frames(11);
        double drawnSum = 0.0;  // what a renderer reads: must not change the physics
        for (int i = 0; i < steps;) {
            for (int due = clock.advance(frames.uniform(1.0 / 240.0, 1.0 / 30.0)); due > 0 && i < steps; --due) {
                step(++i);
            }
            scene.world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{static_cast<float>(clock.alpha())});
            for (const ECS::Entity e : scene.bodies) drawnSum += Physics::interpolated(scene.world, e).position.y;
        }
        if (drawnSum == 0.0) std::printf("   (nothing drawn)\n");
        return hashes;
    }

    void criterion7(Verdicts& verdicts) {
        std::printf("\n== C7  Determinism: two runs of 10 000 steps with the same inputs (200 bodies + a character)\n");
        const auto first = replay(10000), second = replay(10000);
        int diverged = -1;
        for (std::size_t i = 0; i < first.size(); ++i)
            if (first[i] != second[i]) { diverged = static_cast<int>(1000 * (i + 1)); break; }
        std::printf("   state hash after 10 000 steps: %016llx and %016llx\n", static_cast<unsigned long long>(first.back()),
                    static_cast<unsigned long long>(second.back()));
        if (diverged > 0) std::printf("   first difference by step %d\n", diverged);
        // The same inputs per step, the steps run by Physics::FixedStep from frames of 1/240 to 1/30 s.
        const auto displayed = replay(10000, true);
        const bool sameShown = displayed == first;
        std::printf("   displayed at a varying 30 to 240 Hz through FixedStep: %016llx, %s\n",
                    static_cast<unsigned long long>(displayed.back()), sameShown ? "the same" : "DIFFERENT");
        std::printf("   compare this hash between machines and compilers: same binary inputs must give it\n");
        const bool identical = diverged < 0 && sameShown;
        verdicts.add("C7", identical, "runs %s (bit-identical)", 0.0);
        verdicts.lines.back().what = identical ? "two runs bit-identical over 10 000 steps, and at any frame rate" : "runs differ";
        verdicts.measure("c7_identical", identical ? 1.0 : 0.0);
    }

    // ------------------------------------------------------------------ C8: far from the origin

    struct Resting { double gap; bool touching; };

    /** A crate dropped from 1 cm onto a ground, 2 s, `offset` m from the origin along the diagonal. */
    Resting restingCrate(double offset, double half, double mass, double x) {
        const double o = offset / std::sqrt(2.0);
        Scene scene;
        const ECS::Entity ground = scene.scenery(Collider::Box{{20.f, 0.5f}}, {static_cast<float>(o), static_cast<float>(o - 0.5)});
        const ECS::Entity crate = scene.body(Collider::Box{{static_cast<float>(half), static_cast<float>(half)}},
                                             {static_cast<float>(o + x), static_cast<float>(o + half + 0.01)}, static_cast<float>(mass), true);
        scene.run(2.0);
        const double groundTop = static_cast<double>(scene.position(ground).y) + 0.5;
        const double gap = static_cast<double>(scene.position(crate).y) - half - groundTop;
        bool touching = false;
        for (const auto& pair : scene.world.getResource<Resource::Contacts>().pairs)
            touching = touching || pair.first == crate || pair.second == crate;
        return {gap, touching};
    }

    void criterion8(Verdicts& verdicts) {
        std::printf("\n== C8  Contact precision far from the origin: 1 000 crates resting on a ground, whole engine\n");
        std::printf("   (benchmark #65 measures sweep() alone; here positions are the engine's float Transforms)\n");
        constexpr int Cases = 1000;
        struct Case { double half, mass, x; };
        std::vector<Case> cases;
        Random random(8);
        for (int i = 0; i < Cases; ++i) cases.push_back({random.uniform(0.1, 1.0), random.uniform(1.0, 100.0), random.uniform(-15.0, 15.0)});
        std::vector<Resting> origin;
        for (const Case& c : cases) origin.push_back(restingCrate(0.0, c.half, c.mass, c.x));
        double worstFar = 0.0;
        int wrongFar = 0;
        for (const double offset : {100.0, 1e3, 1e4, 1e5}) {
            double worst = 0.0;
            int wrong = 0;
            for (int i = 0; i < Cases; ++i) {
                const Case& c = cases[static_cast<std::size_t>(i)];
                const Resting far = restingCrate(offset, c.half, c.mass, c.x);
                worst = std::max(worst, std::fabs(far.gap - origin[static_cast<std::size_t>(i)].gap));
                wrong += far.touching != origin[static_cast<std::size_t>(i)].touching ? 1 : 0;
            }
            std::printf("   %8.0f m   worst gap error %10.3f um   %4d wrong contact decisions\n", offset, 1e6 * worst, wrong);
            worstFar = std::max(worstFar, worst);
            wrongFar += wrong;
        }
        std::printf("   float spacing of a position at 100 km: %.3f mm\n",
                    1000.0 * static_cast<double>(std::nextafter(70711.f, 1e9f) - 70711.f));
        verdicts.add("C8", worstFar <= 1e-5 && wrongFar == 0, "worst contact error %.1f um up to 100 km (<= 10 um, 0 wrong)", 1e6 * worstFar);
        verdicts.measure("c8_worst_um", 1e6 * worstFar);
    }
}

int main(int argc, char** argv) {
    std::vector<std::string> wanted(argv + 1, argv + argc);
    const auto run = [&wanted](const char* id) {
        return wanted.empty() || std::find(wanted.begin(), wanted.end(), "all") != wanted.end()
            || std::find(wanted.begin(), wanted.end(), id) != wanted.end();
    };
    std::printf("State of the physics against criteria C1-C8 of the hard point (step %.4f s)\n", Physics::Step);
    Verdicts verdicts;
    if (run("C1")) criterion1(verdicts);
    if (run("C2")) criterion2(verdicts);
    if (run("C3")) criterion3(verdicts);
    if (run("C4")) criterion4(verdicts);
    if (run("C5")) criterion5(verdicts);
    if (run("C6")) criterion6(verdicts);
    if (run("C7")) criterion7(verdicts);
    if (run("C8")) criterion8(verdicts);
    std::printf("\n");
    int failed = 0;
    for (const auto& line : verdicts.lines) {
        std::printf("%s  %s  %s\n", line.pass ? "PASS" : "FAIL", line.id.c_str(), line.what.c_str());
        failed += line.pass ? 0 : 1;
    }
    std::printf("\n");
    verdicts.printCsv();
    return failed == 0 ? 0 : 1;
}
