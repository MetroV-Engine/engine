#include <boost/ut.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/System/Physics/Physics.hpp"
#include "../../Support/Approx.hpp"

using namespace boost::ut;
using namespace Engine;
using Component::CharacterController;
using Component::CharacterInput;
using Component::Collider;
using Component::PreviousTransform;
using Component::RigidBody;
using Component::Transform;
using TestSupport::near;
using V = Math::Vector2f;

namespace {
ECS::Entity spawn(ECS::Registry& world, V position, Collider::Shape shape, float mass = -1.f) {
    const ECS::Entity entity = world.spawnEntity();
    world.addComponent(entity, Transform{position});
    Collider collider;
    collider.shape = shape;
    world.addComponent(entity, Collider{collider});
    if (mass >= 0.f) {
        world.addComponent(entity, RigidBody{mass});
    }
    return entity;
}

/** A ground (top at y = 0), a crate falling on it and a ball thrown sideways: some motion to compare. */
struct Scene {
    ECS::Registry world;
    ECS::SystemManager systems;
    ECS::Entity crate;
    ECS::Entity ball;

    Scene() {
        Physics::install(world, systems);
        spawn(world, V(0.f, -1.f), Collider::Box{V(50.f, 1.f)});
        crate = spawn(world, V(-2.f, 3.f), Collider::Box{V(0.5f, 0.5f)}, 20.f);
        world.getComponent<RigidBody>(crate).angularVelocity = 2.f;
        ball = spawn(world, V(2.f, 1.f), Collider::Circle{0.3f}, 2.f);
        world.getComponent<RigidBody>(ball).velocity = V(4.f, 6.f);
    }
};

bool same(const Transform& a, const Transform& b) { return a.position == b.position && a.rotation == b.rotation; }

/** The jump of the showcase character (jumpHeight 2.5 m), shown at frames from `frame`: the highest step and its height at rest. */
template<typename Frame>
float jumpApex(Frame&& frame) {
    ECS::Registry world;
    ECS::SystemManager systems;
    Physics::install(world, systems);
    spawn(world, V(0.f, -1.f), Collider::Box{V(50.f, 1.f)});
    const ECS::Entity hero = spawn(world, V(0.f, 0.91f), Collider::Box{V(0.4f, 0.9f)}, 70.f);
    world.getComponent<Collider>(hero).response = Collider::Response::Stop;
    world.addComponent(hero, CharacterController{});
    world.addComponent(hero, CharacterInput{});
    Physics::FixedStep clock;
    float rest = 0.f, apex = 0.f;
    // Every step is looked at, not only the last of each frame: at 30 Hz the apex can fall on the first of two.
    for (double time = 0.0; time < 2.0;) {
        const double seconds = frame();
        time += seconds;
        world.getComponent<CharacterInput>(hero).jump = time >= 0.5;  // held from 0.5 s: the full jump
        for (int steps = clock.advance(seconds); steps > 0; --steps) {
            systems.update(world, Physics::Step);
            const float y = world.getComponent<Transform>(hero).position.y;
            if (!world.getComponent<CharacterInput>(hero).jump) rest = y;
            apex = std::max(apex, y);
        }
    }
    return apex - rest;
}
}

void test_fixed_step_clock() {
    "a frame of one step runs one step, and leaves nothing"_test = [] {
        Physics::FixedStep clock;
        expect(clock.advance(Physics::Step) == 1_i);
        expect(clock.alpha() == 0._d);
        expect(clock.step() == Physics::Step);
    };

    "10 s of frames run 600 steps at any rate, the rest waits for the next frame"_test = [] {
        for (const double hz : {30.0, 60.0, 75.0, 144.0, 240.0}) {
            Physics::FixedStep clock;
            int steps = 0;
            const int frames = static_cast<int>(std::lround(10.0 * hz));
            for (int i = 0; i < frames; ++i) {
                steps += clock.advance(1.0 / hz);
                expect(clock.alpha() >= 0.0 && clock.alpha() < 1.0);
            }
            expect(steps == 600_i) << hz << "Hz:" << steps << "steps, alpha" << clock.alpha();
        }
        // 1/45 s: one step and a third; then two thirds; then a whole step.
        Physics::FixedStep clock;
        expect(clock.advance(1.0 / 45.0) == 1_i && near(clock.alpha(), 1.0 / 3.0, 1e-9));
        expect(clock.advance(1.0 / 45.0) == 1_i && near(clock.alpha(), 2.0 / 3.0, 1e-9));
        expect(clock.advance(1.0 / 45.0) == 2_i && near(clock.alpha(), 0.0, 1e-9));
    };

    "time is kept: steps plus alpha are the frames added, whatever their durations"_test = [] {
        std::mt19937 random(2);
        std::uniform_real_distribution<double> frame(1.0 / 240.0, 1.0 / 30.0);
        Physics::FixedStep clock;
        double total = 0.0;
        long long steps = 0;
        for (int i = 0; i < 100000; ++i) {
            const double seconds = frame(random);
            total += seconds;
            steps += clock.advance(seconds);
        }
        expect(near((static_cast<double>(steps) + clock.alpha()) * Physics::Step, total, 1e-9)) << steps << total;
    };

    "a frame longer than MaxFrame counts as 0.25 s: 15 steps, the game slows down"_test = [] {
        Physics::FixedStep clock;
        expect(clock.advance(1.0) == 15_i);
        expect(near(clock.alpha(), 0.0, 1e-9));
        expect(clock.advance(30.0) == 15_i) << "a breakpoint of 30 s too";
        Physics::FixedStep longer(Physics::Step, 0.5);
        expect(longer.advance(1.0) == 30_i);
    };

    "no time from negative, zero or NaN frames; the time scale slows or speeds the steps"_test = [] {
        Physics::FixedStep clock;
        expect(clock.advance(-1.0) == 0_i && clock.advance(0.0) == 0_i);
        expect(clock.advance(std::numeric_limits<double>::quiet_NaN()) == 0_i);
        expect(clock.alpha() == 0._d);
        expect(clock.advance(Physics::Step) == 1_i) << "still counts after a NaN";
        int steps = 0;
        for (int i = 0; i < 60; ++i) steps += clock.advance(Physics::Step, 0.5);
        expect(steps == 30_i) << "half speed";
        steps = 0;
        for (int i = 0; i < 60; ++i) steps += clock.advance(Physics::Step, 2.0);
        expect(steps == 120_i) << "double speed";
        expect(clock.advance(Physics::Step, -1.0) == 0_i && clock.advance(Physics::Step, 0.0) == 0_i);
        expect(clock.advance(Physics::Step * 0.5) == 0_i);
        clock.reset();
        expect(clock.alpha() == 0._d);
    };
}

void test_interpolation() {
    "the InterpolationSystem gives each body a PreviousTransform: where it started the step"_test = [] {
        Scene scene;
        expect(!scene.world.hasComponents<PreviousTransform>(scene.crate));
        scene.systems.update(scene.world, Physics::Step);
        expect(scene.world.hasComponents<PreviousTransform>(scene.crate) && scene.world.hasComponents<PreviousTransform>(scene.ball));
        std::size_t remembered = 0;
        for (auto [entity, previous] : scene.world.view<PreviousTransform>()) {
            ++remembered;
        }
        expect(remembered == 2_u) << "the ground, without a RigidBody, never moves: none";
        const Transform before = scene.world.getComponent<Transform>(scene.crate);
        scene.systems.update(scene.world, Physics::Step);
        const PreviousTransform& kept = scene.world.getComponent<PreviousTransform>(scene.crate);
        expect(kept.position == before.position && kept.rotation == before.rotation);
        expect(scene.world.getComponent<Transform>(scene.crate).position != before.position) << "it fell";
    };

    "interpolated: at the start of the step for alpha 0, where it is for 1, in between otherwise"_test = [] {
        Scene scene;
        scene.systems.update(scene.world, Physics::Step);
        scene.systems.update(scene.world, Physics::Step);
        const PreviousTransform before = scene.world.getComponent<PreviousTransform>(scene.crate);
        const Transform now = scene.world.getComponent<Transform>(scene.crate);
        expect(same(Physics::interpolated(scene.world, scene.crate), now)) << "no RenderInterpolation: where it is";
        scene.world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{0.f});
        const Transform start = Physics::interpolated(scene.world, scene.crate);
        expect(start.position == before.position && start.rotation == before.rotation);
        scene.world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{1.f});
        expect(same(Physics::interpolated(scene.world, scene.crate), now));
        scene.world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{0.25f});
        const Transform quarter = Physics::interpolated(scene.world, scene.crate);
        expect(near(quarter.position, before.position + (now.position - before.position) * 0.25f, 1e-6f));
        expect(near(quarter.rotation, before.rotation + (now.rotation - before.rotation) * 0.25f, 1e-6f));
        const ECS::Entity scenery = scene.world.spawnEntity();
        scene.world.addComponent(scenery, Transform{V(5.f, 5.f), 1.f});
        expect(same(Physics::interpolated(scene.world, scenery), Transform{V(5.f, 5.f), 1.f})) << "no PreviousTransform";
    };

    "a rotation across pi turns the short way"_test = [] {
        ECS::Registry world;
        const ECS::Entity e = world.spawnEntity();
        world.addComponent(e, Transform{V(), -3.1f});
        world.addComponent(e, PreviousTransform{V(), 3.1f});
        world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{0.5f});
        // From 3.1 to -3.1 is 0.083 rad forwards across pi, not 6.2 back across 0: halfway is pi.
        const float drawn = Physics::interpolated(world, e).rotation;
        expect(near(Math::wrapAngle(drawn - Math::Pi<float>), 0.f, 1e-5f)) << drawn;
    };

    "rememberTransform after a teleport: drawn there at once"_test = [] {
        Scene scene;
        scene.systems.update(scene.world, Physics::Step);
        scene.systems.update(scene.world, Physics::Step);
        scene.world.setResource<Resource::RenderInterpolation>(Resource::RenderInterpolation{0.5f});
        scene.world.getComponent<Transform>(scene.ball).position = V(40.f, 10.f);
        expect(Physics::interpolated(scene.world, scene.ball).position.x < 30.f) << "without it, halfway there";
        Physics::rememberTransform(scene.world, scene.ball);
        expect(Physics::interpolated(scene.world, scene.ball).position == V(40.f, 10.f));
    };
}

void test_fixed_step_loop() {
    "at 30, 144, 240 Hz or a varying rate, bodies go through exactly the states of 60 Hz"_test = [] {
        std::mt19937 random(9);
        std::uniform_real_distribution<double> varying(1.0 / 240.0, 1.0 / 30.0);
        for (const int mode : {30, 144, 240, 0}) {
            Scene shown;
            Scene plain;
            Physics::FixedStep clock;
            int steps = 0;
            for (int frame = 0; frame < 300; ++frame) {
                const double seconds = mode > 0 ? 1.0 / mode : varying(random);
                const int ran = Physics::runFrame(shown.world, shown.systems, clock, seconds);
                for (int i = 0; i < ran; ++i) plain.systems.update(plain.world, Physics::Step);
                steps += ran;
                for (const ECS::Entity body : {shown.crate, shown.ball}) {
                    if (!shown.world.hasComponents<PreviousTransform>(body)) {
                        continue;  // no step yet (a first frame shorter than a step): drawn where it is
                    }
                    const Transform drawn = Physics::interpolated(shown.world, body);
                    const PreviousTransform& before = shown.world.getComponent<PreviousTransform>(body);
                    const Transform& now = shown.world.getComponent<Transform>(body);
                    // On the segment from before to now: as far along it as alpha.
                    const V along = now.position - before.position;
                    if (along.lengthSquared() > 1e-12f) {
                        const float share = (drawn.position - before.position).dot(along) / along.lengthSquared();
                        expect(near(share, static_cast<float>(clock.alpha()), 1e-3f));
                    }
                }
            }
            expect(steps > 0_i);
            expect(same(shown.world.getComponent<Transform>(shown.crate), plain.world.getComponent<Transform>(plain.crate)))
                << (mode > 0 ? mode : -1) << "Hz: the crate, bit for bit";
            expect(same(shown.world.getComponent<Transform>(shown.ball), plain.world.getComponent<Transform>(plain.ball)));
            expect(shown.world.getComponent<RigidBody>(shown.ball).velocity == plain.world.getComponent<RigidBody>(plain.ball).velocity);
        }
    };

    "a character jumps as high at 30, 60, 144, 240 Hz and at a varying rate (criterion C6)"_test = [] {
        const float at60 = jumpApex([] { return 1.0 / 60.0; });
        // jumpHeight, plus at most g dt^2 / 8 for the apex falling between two steps.
        expect(at60 >= 2.5f - 1e-4f && at60 <= 2.5f + 9.81f * Physics::Step * Physics::Step / 8.f + 1e-4f) << at60;
        for (const double hz : {30.0, 144.0, 240.0}) {
            expect(jumpApex([hz] { return 1.0 / hz; }) == at60) << hz << "Hz";
        }
        std::mt19937 random(6);
        std::uniform_real_distribution<double> varying(1.0 / 240.0, 1.0 / 30.0);
        expect(jumpApex([&] { return varying(random); }) == at60) << "varying from 30 to 240 Hz";
    };
}

void run_fixed_step_tests() {
    test_fixed_step_clock();
    test_interpolation();
    test_fixed_step_loop();
}
