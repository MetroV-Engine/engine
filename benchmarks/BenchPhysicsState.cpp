// State of the physics against the success criteria C1 to C8 of the hard
// point ("point dur"): every scenario runs the engine's own systems, as
// registered by Engine::Physics::install(), on an ECS world. Nothing here is
// a copy of engine code: a FAIL is a limit of the engine, not of the bench.
//
// Usage: bench_physics_state [all|C1|C2|...|C8]...
// The program prints what each criterion measures, then a PASS/FAIL line per
// criterion. C1 and C2 are timings: run them pinned to one core, in a
// Release build (see README.md). C3 to C8 do not depend on the machine.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Component/Physics/CharacterController.hpp"
#include "Engine/Component/Physics/CharacterInput.hpp"
#include "Engine/Component/Physics/Collider.hpp"
#include "Engine/Component/Physics/RigidBody.hpp"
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

        Scene() { Physics::install(world, systems); }

        ECS::Entity scenery(const Collider::Shape& shape, const V& center) {
            const ECS::Entity e = world.spawnEntity();
            world.addComponent(e, Component::Transform{center, 0.f});
            Collider collider;
            collider.shape = shape;
            world.addComponent(e, collider);
            return e;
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
    };

    double millis(std::chrono::steady_clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

    double median(std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return values[values.size() / 2];
    }

    // ------------------------------------------------------------------ C1, C2: cost of a step

    constexpr int RoomColumns = 100, RoomRows = 60;  // 6 000 tiles of 0.5 m: 50 x 30 m of ground
    constexpr float Tile = 0.5f;

    /**
     * The reference room: a block of 100 x 60 static tiles, two walls, and
     * `count` dynamic bodies (boxes and circles of 0.5 to 1 m, 10 to 50 kg)
     * dropped above it on a jittered grid of 25 per row.
     */
    std::unique_ptr<Scene> referenceRoom(int count) {
        auto scene = std::make_unique<Scene>();
        for (int column = 0; column < RoomColumns; ++column) {
            for (int row = 0; row < RoomRows; ++row) {
                scene->scenery(Collider::Box{{Tile / 2.f, Tile / 2.f}}, {Tile * (column + 0.5f), Tile * (row + 0.5f)});
            }
        }
        const float top = Tile * RoomRows, width = Tile * RoomColumns;
        const float rows = static_cast<float>((count + 24) / 25);
        const float wallHalf = 1.5f * rows / 2.f + 5.f;
        scene->scenery(Collider::Box{{0.25f, wallHalf}}, {-0.25f, top + wallHalf});
        scene->scenery(Collider::Box{{0.25f, wallHalf}}, {width + 0.25f, top + wallHalf});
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

    /** Times `steps` full steps (the 10 systems) after `warmup` steps. */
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

    void criterion1(Verdicts& verdicts) {
        std::printf("\n== C1  Cost of a full step, reference room (6 000 tiles + 500 bodies)\n");
        {
            auto tiles = referenceRoom(0);
            const StepTimes t = timeSteps(*tiles, 10, 120);
            std::printf("   tiles alone            median %7.3f ms   worst %7.3f ms\n", t.median, t.worst);
        }
        auto room = referenceRoom(500);
        const StepTimes t = timeSteps(*room, 120, 600);  // from 2 s to 12 s: landing and piling
        std::printf("   tiles + 500 bodies     median %7.3f ms   worst %7.3f ms   (600 steps after 2 s of fall)\n", t.median, t.worst);
        verdicts.add("C1", t.median <= 4.0 && t.worst <= 8.0, "median step %.2f ms (<= 4 ms), worst <= 8 ms", t.median);
        std::printf("   worst step: %.2f ms (threshold 8 ms)\n", t.worst);
    }

    void criterion2(Verdicts& verdicts) {
        std::printf("\n== C2  Capacity: dynamic bodies in the reference room within 4 ms (median step)\n");
        int capacity = 0;
        for (const int count : {250, 500, 1000, 2000, 4000}) {
            auto room = referenceRoom(count);
            const StepTimes t = timeSteps(*room, 120, 300);
            std::printf("   %5d bodies           median %7.3f ms   worst %7.3f ms\n", count, t.median, t.worst);
            if (t.median <= 4.0) capacity = count;
            else break;
        }
        verdicts.add("C2", capacity >= 2000, "%.0f bodies within 4 ms (>= 2 000)", capacity);
    }

    // ------------------------------------------------------------------ C3: tunneling

    void criterion3(Verdicts& verdicts) {
        std::printf("\n== C3  Tunneling: 10 000 seeded shots from 0 to 60 m/s at a platform 0.25 m thick\n");
        std::printf("   projectile: circle of radius 0.1 m, 1 kg, aimed down within 30 deg of the vertical,\n");
        std::printf("   0.5 to 3 m above the platform; through = its center ends below the platform\n");
        constexpr int Shots = 10000, Buckets = 6;
        constexpr float Radius = 0.1f, Half = 0.125f;
        std::array<int, Buckets> shots{}, through{};
        double slowest = 1e9;  // speed, just before the step, of the slowest shot that went through
        Random random(3);
        for (int shot = 0; shot < Shots; ++shot) {
            const double speed = random.uniform(0.0, 60.0);
            const double angle = random.uniform(-0.5236, 0.5236);
            const double height = random.uniform(0.5, 3.0);
            Scene scene;
            scene.scenery(Collider::Box{{10.f, Half}}, {0.f, 0.f});
            const ECS::Entity ball = scene.body(Collider::Circle{Radius}, {0.f, static_cast<float>(Half + Radius + height)}, 1.f);
            scene.world.getComponent<Component::RigidBody>(ball).velocity =
                V{static_cast<float>(speed * std::sin(angle)), static_cast<float>(-speed * std::cos(angle))};
            bool crossed = false;
            for (int i = 0; i < 90 && !crossed; ++i) {
                const double impact = scene.world.getComponent<Component::RigidBody>(ball).velocity.length();
                scene.step();
                crossed = scene.position(ball).y < -Half;
                if (crossed) slowest = std::min(slowest, impact);
            }
            const int bucket = std::min(Buckets - 1, static_cast<int>(speed / 10.0));
            ++shots[static_cast<std::size_t>(bucket)];
            through[static_cast<std::size_t>(bucket)] += crossed ? 1 : 0;
        }
        int total = 0;
        for (int b = 0; b < Buckets; ++b) {
            std::printf("   %2d-%2d m/s   %5d shots   %5d through (%5.1f %%)\n", 10 * b, 10 * b + 10, shots[static_cast<std::size_t>(b)],
                        through[static_cast<std::size_t>(b)], 100.0 * through[static_cast<std::size_t>(b)] / std::max(1, shots[static_cast<std::size_t>(b)]));
            total += through[static_cast<std::size_t>(b)];
        }
        std::printf("   buckets: speed at launch; gravity adds up to 7.7 m/s before the impact\n");
        if (slowest < 1e9) std::printf("   slowest impact that went through: %.2f m/s\n", slowest);
        std::printf("   a step that carries the center past the middle of the platform pushes it out below:\n");
        std::printf("   v * dt > 0.125 + 0.1 m, so v > 13.5 m/s (skipping the platform whole needs v > 27 m/s)\n");
        verdicts.add("C3", total == 0, "%.0f shots went through (0)", total);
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
    }

    // ------------------------------------------------------------------ C6: jump height

    /** Jump height (apex of the center minus its rest height) with the steps `nextDt` returns. */
    template<typename NextDt>
    double jumpHeight(NextDt&& nextDt) {
        Scene scene;
        scene.scenery(Collider::Box{{50.f, 0.5f}}, {0.f, -0.5f});
        const ECS::Entity hero = scene.hero({0.f, 0.91f});
        for (double t = 0.0; t < 0.5;) { const double dt = nextDt(); scene.step(dt); t += dt; }
        const double rest = scene.position(hero).y;
        scene.input(hero).jump = true;  // held: the full jump
        double apex = rest;
        for (double t = 0.0; t < 1.5;) {
            const double dt = nextDt();
            scene.step(dt);
            t += dt;
            apex = std::max(apex, static_cast<double>(scene.position(hero).y));
        }
        return apex - rest;
    }

    void criterion6(Verdicts& verdicts) {
        std::printf("\n== C6  Jump height (jumpHeight 2.5 m) from 30 to 240 Hz, one step per frame (no accumulator yet)\n");
        std::printf("   band: 2.5 m (-0.1 mm for float rounding) to 2.5 m + g dt^2 / 8\n");
        bool all = true;
        double worst = 0.0;
        for (const double hz : {30.0, 60.0, 144.0, 240.0}) {
            const double dt = 1.0 / hz;
            const double h = jumpHeight([dt] { return dt; });
            const double high = 2.5 + G * dt * dt / 8.0;
            const bool ok = h >= 2.5 - 1e-4 && h <= high;
            all = all && ok;
            worst = std::max(worst, std::fabs(h - 2.5));
            std::printf("   %-24s %8.4f m   band [2.5, %.4f]   %s\n", (std::to_string(static_cast<int>(hz)) + " Hz, constant").c_str(), h, high, ok ? "in" : "OUT");
        }
        Random random(6);
        const double h = jumpHeight([&random] { return random.uniform(1.0 / 240.0, 1.0 / 30.0); });
        const double high = 2.5 + G / (30.0 * 30.0) / 8.0;
        const bool ok = h >= 2.5 - 1e-4 && h <= high;
        all = all && ok;
        worst = std::max(worst, std::fabs(h - 2.5));
        std::printf("   %-24s %8.4f m   band [2.5, %.4f]   %s\n", "varying, 30 to 240 Hz", h, high, ok ? "in" : "OUT");
        verdicts.add("C6", all, "worst jump %.1f mm away from 2.5 m", 1000.0 * worst);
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

    /** 400 tiles, 200 bodies and a character running and jumping on a script: hashes every 1 000 steps. */
    std::vector<std::uint64_t> replay(int steps) {
        Scene scene;
        for (int column = 0; column < 40; ++column)
            for (int row = 0; row < 10; ++row)
                scene.scenery(Collider::Box{{Tile / 2.f, Tile / 2.f}}, {Tile * (column + 0.5f), Tile * (row + 0.5f)});
        scene.scenery(Collider::Box{{0.25f, 20.f}}, {-0.25f, 25.f});
        scene.scenery(Collider::Box{{0.25f, 20.f}}, {20.25f, 25.f});
        Random random(7);
        for (int i = 0; i < 200; ++i) {
            const V at{1.f + 1.8f * (i % 10) + static_cast<float>(random.uniform(-0.2, 0.2)), 6.f + 1.2f * (i / 10)};
            const float size = static_cast<float>(random.uniform(0.2, 0.4));
            if (i % 2 == 0) scene.body(Collider::Box{{size, size}}, at, 20.f);
            else scene.body(Collider::Circle{size}, at, 20.f);
        }
        const ECS::Entity hero = scene.hero({10.f, 6.f});
        std::vector<std::uint64_t> hashes;
        for (int i = 1; i <= steps; ++i) {
            auto& input = scene.input(hero);
            input.move = (i / 240) % 2 == 0 ? 1.f : -1.f;  // runs 4 s one way, 4 s the other
            input.jump = i % 90 < 30;                        // jumps every 1.5 s
            scene.step();
            if (i % 1000 == 0) hashes.push_back(hashState(scene));
        }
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
        std::printf("   compare this hash between machines and compilers: same binary inputs must give it\n");
        verdicts.add("C7", diverged < 0, "runs %s (bit-identical)", 0.0);
        verdicts.lines.back().what = diverged < 0 ? "two runs bit-identical over 10 000 steps" : "two runs differ";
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
    return failed == 0 ? 0 : 1;
}
