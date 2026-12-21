#include <boost/ut.hpp>

#include <algorithm>
#include <chrono>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "Engine/Engine.hpp"
#include "Engine/Platform/IPlatform.hpp"
#include "Support/CaptureCerr.hpp"
#include "Support/RecordingScene.hpp"
#include "Support/SpyRenderer.hpp"
#include "Support/TestDrawSystems.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    // A scene that pops itself after `frames` updates.
    std::unique_ptr<RecordingScene> endsAfter(int frames, Engine& engine, Log& log, const std::string& name = "A") {
        auto scene = std::make_unique<RecordingScene>(name, log);
        RecordingScene* raw = scene.get();
        scene->onUpdate = [&engine, raw, frames](double) {
            if (raw->updates >= frames)
                engine.scenes().pop(); // destroys the scene: last thing done
        };
        return scene;
    }

    // What a FakePlatform sends in one poll.
    struct FakeFrame {
        bool close = false;
        std::vector<PixelSize> resizes;
    };

    // A platform scripted frame by frame: its n-th pollEvents() sends frames[n]
    // (nothing past the end) into the engine's queues and logs "poll".
    class FakePlatform : public IPlatform {
        public:
            explicit FakePlatform(Log& log, std::vector<FakeFrame> frames = {})
                : _log(log), _frames(std::move(frames)) {}
            void pollEvents(Services& services) override {
                _log.push_back("poll");
                const std::size_t frame = polls++;
                if (frame >= _frames.size())
                    return;
                if (_frames[frame].close)
                    services.get<Events<WindowCloseRequested>>().send({});
                for (const PixelSize& size : _frames[frame].resizes)
                    services.get<Events<WindowResized>>().send({size.width, size.height});
            }
            std::size_t polls = 0;

        private:
            Log& _log;
            std::vector<FakeFrame> _frames;
    };

    struct Scored {
        int points = 0;
    };
}

void run_engine_tests() {
    // ---- init

    "init returns 0"_test = [] {
        Engine engine;
        expect(engine.init() == 0);
    };

    "init can be called twice"_test = [] {
        Engine engine;
        expect(engine.init() == 0);
        expect(engine.init() == 0);
    };

    // ---- step

    "step before init returns 1 and updates nothing"_test = [] {
        Log log;
        Engine engine;
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));

        expect(engine.step(0.016) == 1);
        expect(a->updates == 0);
    };

    "step updates the scenes once with the given dt"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));

        expect(engine.step(0.25) == 0);

        expect(a->updates == 1);
        expect(a->lastDt == 0.25);
    };

    "step does not exit the scenes nor empty the stack"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        engine.step(0.016);
        engine.step(0.016);
        expect(!engine.scenes().empty());
        expect(log == Log{"A:onEnter", "A:update", "A:update"});
    };

    "step with no scene returns 0"_test = [] {
        Engine engine;
        engine.init();
        expect(engine.step(0.016) == 0);
    };

    "step accepts a dt of 0"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));
        expect(engine.step(0.0) == 0);
        expect(a->updates == 1);
    };

    "step with a negative dt returns 1 and updates nothing"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));
        expect(engine.step(-0.1) == 1);
        expect(a->updates == 0);
    };

    "step with a NaN dt returns 1 and updates nothing"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));
        expect(engine.step(std::numeric_limits<double>::quiet_NaN()) == 1);
        expect(a->updates == 0);
    };

    "step runs without run: a host can drive the frames itself"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(endsAfter(2, engine, log));
        int frames = 0;
        while (!engine.scenes().empty()) {
            engine.step(0.016);
            ++frames;
        }
        expect(frames == 2);
        expect(log == Log{"A:onEnter", "A:update", "A:update", "A:onExit"});
    };

    "step is not stopped by stop"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));
        engine.stop();
        expect(engine.step(0.016) == 0);
        expect(a->updates == 1);
    };

    // ---- shutdown

    "shutdown exits and destroys the scenes"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        log.clear();

        expect(engine.shutdown() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"A:onExit"});
    };

    "shutdown on a fresh engine returns 0"_test = [] {
        Engine engine;
        expect(engine.shutdown() == 0);
    };

    "shutdown can be called twice"_test = [] {
        Engine engine;
        engine.init();
        expect(engine.shutdown() == 0);
        expect(engine.shutdown() == 0);
    };

    "run and step need init again after shutdown"_test = [] {
        Engine engine;
        engine.init();
        engine.shutdown();
        expect(engine.run() == 1);
        expect(engine.step(0.016) == 1);
        engine.init();
        expect(engine.step(0.016) == 0);
    };

    "shutdown destroys the services after the scenes"_test = [] {
        struct Probe {
            explicit Probe(Log& l) : log(l) {}
            ~Probe() { log.push_back("service:destroyed"); }
            Log& log;
        };
        Log log;
        Engine engine;
        engine.init();
        engine.addService<Probe>(log);
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        log.clear();

        engine.shutdown();

        expect(log == Log{"A:onExit", "service:destroyed"});
        expect(engine.services().size() == std::size_t{0});
    };

    // ---- services

    "a service added before a scene is pushed is injected into it"_test = [] {
        struct Gravity { double value; };
        Log log;
        Engine engine;
        engine.addService<Gravity>(Gravity{9.8});
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        expect(getService<Gravity>(engine.scenes().top()->registry()).value == 9.8);
    };

    "a service added after a scene is pushed is injected into it"_test = [] {
        struct Gravity { double value; };
        Log log;
        Engine engine;
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        engine.addService<Gravity>(Gravity{1.5});
        expect(getService<Gravity>(engine.scenes().top()->registry()).value == 1.5);
    };

    "every scene of the stack shares the same service"_test = [] {
        struct Counter { int value = 0; };
        Log log;
        Engine engine;
        Counter& counter = engine.addService<Counter>();
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        Scene* a = engine.scenes().top();
        engine.scenes().push(std::make_unique<RecordingScene>("B", log));

        getService<Counter>(a->registry()).value = 5;

        expect(&getService<Counter>(engine.scenes().top()->registry()) == &counter);
        expect(counter.value == 5);
    };

    "a service survives the scene that used it"_test = [] {
        struct Counter { int value = 0; };
        Log log;
        Engine engine;
        engine.addService<Counter>().value = 3;
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        getService<Counter>(engine.scenes().top()->registry()).value = 8;
        engine.scenes().pop();

        engine.scenes().push(std::make_unique<RecordingScene>("B", log));

        expect(getService<Counter>(engine.scenes().top()->registry()).value == 8);
    };

    "a system reads the service through its registry during step"_test = [] {
        struct Counter { int value = 0; };
        struct Bump : ECS::ISystem {
            void update(ECS::Registry& reg, double) override { ++getService<Counter>(reg).value; }
            const std::string name() const override { return "Bump"; }
        };
        Log log;
        Engine engine;
        engine.init();
        Counter& counter = engine.addService<Counter>();
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->systems().addSystem<Bump>(scene->registry());
        engine.scenes().push(std::move(scene));

        engine.step(0.016);
        engine.step(0.016);

        expect(counter.value == 2);
    };

    "a scene created by id gets the services"_test = [] {
        struct Gravity { double value; };
        Log log;
        Engine engine;
        engine.addService<Gravity>(Gravity{2.0});
        engine.scenes().registry().add("a", [&log] { return std::make_unique<RecordingScene>("A", log); });
        expect(engine.scenes().push("a"));
        expect(getService<Gravity>(engine.scenes().top()->registry()).value == 2.0);
    };

    "a scene without the service throws when asking for it"_test = [] {
        struct Gravity { double value; };
        Log log;
        Engine engine;
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        expect(throws<std::out_of_range>([&] { (void)getService<Gravity>(engine.scenes().top()->registry()); }));
    };

    "services returns the same object on every call"_test = [] {
        Engine engine;
        expect(&engine.services() == &engine.services());
    };

    "a service can be used by a scene in onExit"_test = [] {
        struct Counter { int value = 7; };
        struct Exiting : Scene {
            explicit Exiting(int& seen) : Scene("Exiting"), _seen(seen) {}
            void onExit() override { _seen = getService<Counter>(registry()).value; }
            int& _seen;
        };
        int seen = 0;
        Engine engine;
        engine.addService<Counter>();
        engine.scenes().push(std::make_unique<Exiting>(seen));
        engine.shutdown();
        expect(seen == 7);
    };

    // ---- scenes

    "scenes returns the same manager on every call"_test = [] {
        Engine engine;
        expect(&engine.scenes() == &engine.scenes());
    };

    "a new engine has no scene"_test = [] {
        Engine engine;
        expect(engine.scenes().empty());
    };

    "scenes pushed through the engine are kept by it"_test = [] {
        Log log;
        Engine engine;
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        expect(!engine.scenes().empty());
        expect(engine.scenes().top()->name() == std::string("A"));
    };

    // ---- run

    "run before init returns 1 and updates nothing"_test = [] {
        Log log;
        Engine engine;
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 1);
        expect(a->updates == 0);
        expect(!engine.scenes().empty()); // left untouched
    };

    "run with no scene returns 0 at once"_test = [] {
        Engine engine;
        engine.init();
        expect(engine.run() == 0);
    };

    "run updates the scene every frame until it is gone"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = endsAfter(3, engine, log);
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"A:onEnter", "A:update", "A:update", "A:update", "A:onExit"});
    };

    "run gives every scene a non-negative dt"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        bool allNonNegative = true;
        scene->onUpdate = [&](double dt) {
            allNonNegative = allNonNegative && dt >= 0.0;
            if (a->updates >= 5)
                engine.scenes().pop();
        };
        engine.scenes().push(std::move(scene));

        engine.run();

        expect(allNonNegative);
    };

    "run follows the scene stack until it is empty"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(endsAfter(1, engine, log, "A"));
        engine.scenes().push(endsAfter(1, engine, log, "B"));

        expect(engine.run() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"A:onEnter", "A:onPause", "B:onEnter", "B:update", "B:onExit", "A:onResume",
                          "A:update", "A:onExit"});
    };

    "run ends when a scene pushes nothing and pops the last one"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(endsAfter(1, engine, log));
        expect(engine.run() == 0);
        expect(engine.scenes().empty());
    };

    // ---- stop

    "stop returns 0"_test = [] {
        Engine engine;
        expect(engine.stop() == 0);
    };

    "stop from a scene ends run and exits the remaining scenes"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->onUpdate = [&engine](double) { engine.stop(); };
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"A:onEnter", "A:update", "A:onExit"});
    };

    "stop ends the loop after the current frame"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->onUpdate = [&engine](double) { engine.stop(); };
        engine.scenes().push(std::move(scene));
        // The scene is gone after run(): read the count from the log.
        engine.run();
        int updates = 0;
        for (const std::string& line : log)
            if (line == "A:update")
                ++updates;
        expect(updates == 1);
    };

    "stop before run does not prevent run from running"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.stop();
        engine.scenes().push(endsAfter(2, engine, log));

        expect(engine.run() == 0);

        expect(log == Log{"A:onEnter", "A:update", "A:update", "A:onExit"});
    };

    "stop can be called twice"_test = [] {
        Engine engine;
        expect(engine.stop() == 0);
        expect(engine.stop() == 0);
    };

    // ---- frame rate: setTargetFrameRate / setMaxFrameTime

    "a new engine runs at 60 frames per second and caps dt at 0.25 s"_test = [] {
        const Engine engine;
        expect(engine.targetFrameRate() == 60.0);
        expect(engine.maxFrameTime() == 0.25);
    };

    "setTargetFrameRate accepts a positive rate or 0"_test = [] {
        Engine engine;
        expect(engine.setTargetFrameRate(60.0));
        expect(engine.targetFrameRate() == 60.0);
        expect(engine.setTargetFrameRate(0.0));
        expect(engine.targetFrameRate() == 0.0);
    };

    "setTargetFrameRate refuses a negative, NaN or infinite rate and keeps the previous one"_test = [] {
        Engine engine;
        engine.setTargetFrameRate(30.0);
        expect(!engine.setTargetFrameRate(-1.0));
        expect(!engine.setTargetFrameRate(std::numeric_limits<double>::quiet_NaN()));
        expect(!engine.setTargetFrameRate(std::numeric_limits<double>::infinity()));
        expect(engine.targetFrameRate() == 30.0);
    };

    "setMaxFrameTime accepts a positive duration or 0"_test = [] {
        Engine engine;
        expect(engine.setMaxFrameTime(0.1));
        expect(engine.maxFrameTime() == 0.1);
        expect(engine.setMaxFrameTime(0.0));
        expect(engine.maxFrameTime() == 0.0);
    };

    "setMaxFrameTime refuses a negative, NaN or infinite duration and keeps the previous one"_test = [] {
        Engine engine;
        engine.setMaxFrameTime(0.5);
        expect(!engine.setMaxFrameTime(-0.1));
        expect(!engine.setMaxFrameTime(std::numeric_limits<double>::quiet_NaN()));
        expect(!engine.setMaxFrameTime(std::numeric_limits<double>::infinity()));
        expect(engine.maxFrameTime() == 0.5);
    };

    "run with a target frame rate sleeps between frames"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(100.0);   // one frame every 10 ms
        engine.scenes().push(endsAfter(6, engine, log));

        const auto start = std::chrono::steady_clock::now();
        expect(engine.run() == 0);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

        expect(elapsed >= 0.045);   // 5 sleeps of 10 ms between the 6 frames, minus some slack
        expect(elapsed < 2.0);
    };

    "run with a target frame rate gives frames a mean dt of at least the period"_test = [] {
        // Only the mean is checked: run() keeps a fixed schedule, so a frame
        // woken late by the OS (coarse timers on Windows, busy CI machines)
        // is followed by a shorter one. The schedule never lets a frame start
        // early, so the frames after the first span at least one period each.
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(50.0);    // 20 ms
        Log log;
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        double laterDtSum = 0.0;
        int laterFrames = 0;
        scene->onUpdate = [&](double dt) {
            if (a->updates > 1) {
                laterDtSum += dt;
                ++laterFrames;
            }
            if (a->updates >= 6)
                engine.scenes().pop();
        };
        engine.scenes().push(std::move(scene));

        engine.run();

        expect(laterFrames == 5);
        expect(laterDtSum / laterFrames >= 0.019);   // 20 ms, minus the slack of the first frame's start
    };

    "run caps a long frame's dt at maxFrameTime"_test = [] {
        Engine engine;
        engine.init();
        engine.setMaxFrameTime(0.02);
        Log log;
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        double secondDt = -1.0;
        scene->onUpdate = [&](double dt) {
            if (a->updates == 1)
                std::this_thread::sleep_for(std::chrono::milliseconds(60));   // a slow frame
            if (a->updates == 2) {
                secondDt = dt;
                engine.scenes().pop();
            }
        };
        engine.scenes().push(std::move(scene));

        engine.run();

        expect(secondDt >= 0.0);
        expect(secondDt <= 0.02);
    };

    "run does not cap dt when maxFrameTime is 0"_test = [] {
        Engine engine;
        engine.init();
        engine.setMaxFrameTime(0.0);
        Log log;
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        double secondDt = -1.0;
        scene->onUpdate = [&](double dt) {
            if (a->updates == 1)
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
            if (a->updates == 2) {
                secondDt = dt;
                engine.scenes().pop();
            }
        };
        engine.scenes().push(std::move(scene));

        engine.run();

        expect(secondDt >= 0.05);
    };

    "step neither sleeps nor caps dt: the host drives the frames"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(1.0);     // one frame per second, if step slept
        engine.setMaxFrameTime(0.1);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));

        const auto start = std::chrono::steady_clock::now();
        engine.step(1.5);
        engine.step(1.5);
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

        expect(a->lastDt == 1.5);
        expect(elapsed < 0.5);
    };

    "stop with a target frame rate ends run without waiting for another frame"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(1.0);     // a 1 s sleep, if run slept after stop
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->onUpdate = [&engine](double) { engine.stop(); };
        engine.scenes().push(std::move(scene));

        const auto start = std::chrono::steady_clock::now();
        engine.run();
        const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

        expect(elapsed < 0.5);
    };

    // ---- run again

    "run can be called again with new scenes"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(endsAfter(1, engine, log, "A"));
        expect(engine.run() == 0);

        engine.scenes().push(endsAfter(1, engine, log, "B"));
        expect(engine.run() == 0);

        expect(log == Log{"A:onEnter", "A:update", "A:onExit", "B:onEnter", "B:update", "B:onExit"});
    };

    "run works after a failed run once init is called"_test = [] {
        Log log;
        Engine engine;
        engine.scenes().push(endsAfter(1, engine, log));
        expect(engine.run() == 1);

        engine.init();
        expect(engine.run() == 0);
        expect(engine.scenes().empty());
    };

    // ---- destruction

    "destroying the engine exits the scenes still on the stack"_test = [] {
        Log log;
        {
            Engine engine;
            engine.scenes().push(std::make_unique<RecordingScene>("A", log));
            log.clear();
        }
        expect(log == Log{"A:onExit"});
    };

    // ---- render

    "render before init returns 1 and draws nothing"_test = [] {
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.addService<RenderService>(renderer, "");
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->drawPass().add("drawtest::First");
        engine.scenes().push(std::move(scene));

        expect(engine.render() == 1);
        expect(renderer.beginFrames == 0);
        expect(renderer.null().recorded().empty());
        engine.shutdown();
    };

    "render without a RenderService returns 0 and does nothing"_test = [] {
        drawtest::DrawLog::clear();
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->drawPass().add("drawtest::First");
        engine.scenes().push(std::move(scene));

        expect(engine.render() == 0);
        expect(drawtest::DrawLog::calls.empty());
    };

    "render without a scene returns 0 and does not touch the renderer"_test = [] {
        SpyRenderer renderer;
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");

        expect(engine.render() == 0);
        expect(renderer.beginFrames == 0);
        expect(renderer.endFrames == 0);
        engine.shutdown();
    };

    "render frames once: beginFrame with the clear colour, the draw systems, endFrame"_test = [] {
        drawtest::DrawLog::clear();
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        RenderService& render = engine.addService<RenderService>(renderer, "");
        render.setClearColor(gfx::Color{1, 2, 3, 255});
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->drawPass().add("drawtest::First");
        scene->drawPass().add("drawtest::Second");
        ECS::Registry* world = &scene->registry();
        engine.scenes().push(std::move(scene));

        expect(engine.render() == 0);

        expect(renderer.beginFrames == 1);
        expect(renderer.endFrames == 1);
        expect(!renderer.inFrame);
        expect(renderer.null().lastClear().r == 1_u);
        expect(renderer.null().lastClear().b == 3_u);
        expect(drawtest::DrawLog::calls == Log{"drawtest::First", "drawtest::Second"});
        expect(drawtest::DrawLog::worlds == std::vector<ECS::Registry*>{world, world});
        expect(drawtest::DrawLog::services == std::vector<RenderService*>{&render, &render});
        engine.shutdown();
    };

    "render frames once per call"_test = [] {
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));

        engine.render();
        engine.render();
        engine.render();

        expect(renderer.beginFrames == 3);
        expect(renderer.endFrames == 3);
        engine.shutdown();
    };

    "render draws only the scene on top of the stack"_test = [] {
        drawtest::DrawLog::clear();
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        auto below = std::make_unique<RecordingScene>("Below", log);
        below->drawPass().add("drawtest::First");
        auto top = std::make_unique<RecordingScene>("Top", log);
        top->drawPass().add("drawtest::Second");
        engine.scenes().push(std::move(below));
        engine.scenes().push(std::move(top));

        engine.render();

        expect(drawtest::DrawLog::calls == Log{"drawtest::Second"});
        engine.shutdown();
    };

    "render never updates the scenes"_test = [] {
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        engine.scenes().push(std::move(scene));

        engine.render();

        expect(a->updates == 0);
        engine.shutdown();
    };

    "render ends the frame before letting a draw system's exception through"_test = [] {
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->drawPass().add("drawtest::Throwing");
        engine.scenes().push(std::move(scene));

        expect(throws<std::runtime_error>([&engine] { engine.render(); }));
        expect(renderer.beginFrames == 1);
        expect(renderer.endFrames == 1);
        expect(!renderer.inFrame);
        engine.shutdown();
    };

    "render after shutdown returns 1"_test = [] {
        SpyRenderer renderer;
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        engine.shutdown();
        expect(engine.render() == 1);
        expect(renderer.beginFrames == 0);
    };

    "the host may override the camera between render's draw and endFrame: a draw system sets it"_test = [] {
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->drawPass().add("drawtest::CameraSetter");
        engine.scenes().push(std::move(scene));

        engine.render();

        expect(renderer.null().camera().center.y == 20.0f);
        expect(renderer.null().camera().zoom == 3.0f);
        engine.shutdown();
    };

    // ---- step and run with a RenderService

    "step never draws"_test = [] {
        drawtest::DrawLog::clear();
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->drawPass().add("drawtest::First");
        engine.scenes().push(std::move(scene));

        engine.step(0.016);
        engine.step(0.016);

        expect(renderer.beginFrames == 0);
        expect(drawtest::DrawLog::calls.empty());
        engine.shutdown();
    };

    "run renders every frame after its update"_test = [] {
        drawtest::DrawLog::clear();
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.addService<RenderService>(renderer, "");
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        scene->drawPass().add("drawtest::First");
        // Stops after the third update: that frame is still rendered.
        scene->onUpdate = [&engine, a](double) {
            if (a->updates == 3)
                engine.stop();
        };
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);

        expect(renderer.beginFrames == 3);
        expect(renderer.endFrames == 3);
        expect(drawtest::DrawLog::calls.size() == 3_u);
        engine.shutdown();
    };

    "run does not render a frame whose update emptied the stack"_test = [] {
        SpyRenderer renderer;
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.addService<RenderService>(renderer, "");
        engine.scenes().push(endsAfter(2, engine, log));

        expect(engine.run() == 0);

        expect(renderer.beginFrames == 1);   // frame 1 drawn; frame 2 popped the last scene
        engine.shutdown();
    };

    "run without a RenderService keeps running headless"_test = [] {
        Log log;   // before the engine: its scenes write to it until they are destroyed
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.scenes().push(endsAfter(3, engine, log));
        expect(engine.run() == 0);
        expect(engine.scenes().empty());
    };

    // ---- init: the engine's event queues

    "init adds the engine's event queues, empty"_test = [] {
        Engine engine;
        engine.init();
        expect(engine.services().has<Events<AppExit>>());
        expect(engine.services().has<Events<WindowCloseRequested>>());
        expect(engine.services().has<Events<WindowResized>>());
        expect(engine.events<AppExit>().empty());
    };

    "init twice keeps the same queues and their events"_test = [] {
        Engine engine;
        engine.init();
        Events<AppExit>& first = engine.events<AppExit>();
        first.send({});
        engine.init();
        expect(&engine.events<AppExit>() == &first);
        expect(first.size() == 1_ul);
    };

    "init after shutdown adds the queues again"_test = [] {
        Engine engine;
        engine.init();
        engine.shutdown();
        expect(!engine.services().has<Events<AppExit>>());
        engine.init();
        expect(engine.services().has<Events<AppExit>>());
        engine.events<AppExit>().send({});
        engine.step(0.016);
        engine.step(0.016);
        expect(engine.events<AppExit>().empty());   // aged again after the new init
    };

    // ---- addEvents / events

    "addEvents adds a game's queue, aged at the end of every step"_test = [] {
        Engine engine;
        engine.init();
        Events<Scored>& scored = engine.addEvents<Scored>();
        expect(engine.services().has<Events<Scored>>());
        scored.send({10});
        expect(engine.step(0.016) == 0);
        expect(scored.size() == 1_ul);   // kept for the frame after
        expect(engine.step(0.016) == 0);
        expect(scored.empty());
    };

    "addEvents twice returns the same queue with its events, aged once per step"_test = [] {
        Engine engine;
        engine.init();
        Events<Scored>& first = engine.addEvents<Scored>();
        first.send({1});
        expect(&engine.addEvents<Scored>() == &first);
        expect(first.size() == 1_ul);
        engine.step(0.016);
        expect(first.size() == 1_ul);   // aged once, not twice
    };

    "addEvents keeps a queue added with addService and ages it"_test = [] {
        Engine engine;
        engine.init();
        Events<Scored>& mine = engine.addService<Events<Scored>>();
        mine.send({1});
        expect(&engine.addEvents<Scored>() == &mine);
        engine.step(0.016);
        engine.step(0.016);
        expect(mine.empty());
    };

    "addEvents before init works, and init keeps it"_test = [] {
        Engine engine;
        Events<Scored>& scored = engine.addEvents<Scored>();
        engine.init();
        expect(&engine.events<Scored>() == &scored);
    };

    "a queue replaced with addService is still aged"_test = [] {
        Engine engine;
        engine.init();
        engine.addEvents<Scored>();
        Events<Scored>& replaced = engine.addService<Events<Scored>>();
        replaced.send({1});
        engine.step(0.016);
        engine.step(0.016);
        expect(replaced.empty());
    };

    "step before init ages nothing"_test = [] {
        Engine engine;
        Events<Scored>& scored = engine.addEvents<Scored>();
        scored.send({1});
        expect(engine.step(0.016) == 1);
        expect(engine.step(0.016) == 1);
        expect(scored.size() == 1_ul);
    };

    "events returns the queue, and throws when there is none"_test = [] {
        Engine engine;
        expect(throws([&] { (void)engine.events<AppExit>(); }));
        expect(throws([&] { (void)engine.events<Scored>(); }));
        engine.init();
        expect(&engine.events<AppExit>() == &engine.services().get<Events<AppExit>>());
        expect(throws([&] { (void)engine.events<Scored>(); }));
    };

    "a system reads a game event sent by an earlier system in the same step"_test = [] {
        struct Score : ECS::ISystem {
            void update(ECS::Registry& registry, double) override {
                getService<Events<Scored>>(registry).send({5});
            }
            const std::string name() const override { return "Score"; }
        };
        struct Count : ECS::ISystem {
            EventReader<Scored> reader;
            int total = 0;
            void update(ECS::Registry& registry, double) override {
                for (const Scored& s : reader.read(getService<Events<Scored>>(registry)))
                    total += s.points;
            }
            const std::string name() const override { return "Count"; }
        };
        Log log;
        Engine engine;
        engine.init();
        engine.addEvents<Scored>();
        auto scene = std::make_unique<RecordingScene>("A", log);
        scene->systems().addSystem<Score>(scene->registry());
        Count& count = scene->systems().addSystem<Count>(scene->registry());
        engine.scenes().push(std::move(scene));
        engine.step(0.016);
        expect(count.total == 5);
        engine.step(0.016);
        expect(count.total == 10);   // one new event per step, none read twice
    };

    // ---- AppExit

    "an AppExit sent from a scene ends run after that frame"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        scene->onUpdate = [&](double) {
            if (a->updates == 2)
                getService<Events<AppExit>>(a->registry()).send({});
        };
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"A:onEnter", "A:update", "A:update", "A:onExit"});
    };

    "an AppExit sent before run does not end it"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.events<AppExit>().send({});
        engine.scenes().push(endsAfter(2, engine, log));

        expect(engine.run() == 0);

        expect(log == Log{"A:onEnter", "A:update", "A:update", "A:onExit"});
    };

    "an AppExit is still in its queue after run, for the host to read"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        scene->onUpdate = [a](double) { getService<Events<AppExit>>(a->registry()).send({}); };
        engine.scenes().push(std::move(scene));
        engine.run();
        expect(engine.events<AppExit>().size() == 1_ul);
    };

    "step does not end on an AppExit: the host reads it"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        engine.events<AppExit>().send({});
        expect(engine.step(0.016) == 0);
        expect(engine.step(0.016) == 0);
        expect(!engine.scenes().empty());
    };

    // ---- platform

    "an engine has no platform by default"_test = [] {
        Engine engine;
        expect(engine.platform() == nullptr);
    };

    "setPlatform sets and clears the platform"_test = [] {
        Log log;
        FakePlatform platform(log);
        Engine engine;
        engine.setPlatform(&platform);
        expect(engine.platform() == &platform);
        engine.setPlatform(nullptr);
        expect(engine.platform() == nullptr);
    };

    "run polls the platform once at the start of every frame"_test = [] {
        Log log;
        FakePlatform platform(log);
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        engine.scenes().push(endsAfter(2, engine, log));
        log.clear();

        expect(engine.run() == 0);

        expect(platform.polls == 2_u);
        expect(log == Log{"poll", "A:update", "poll", "A:update", "A:onExit"});
    };

    "step and render never poll the platform"_test = [] {
        Log log;
        SpyRenderer renderer;
        FakePlatform platform(log);
        Engine engine;
        engine.init();
        engine.setPlatform(&platform);
        engine.addService<RenderService>(renderer, "");
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        engine.step(0.016);
        engine.render();
        expect(platform.polls == 0_u);
        engine.shutdown();
    };

    // ---- window close

    "a new engine quits when the window is closed"_test = [] {
        Engine engine;
        expect(engine.quitOnWindowClose());
        engine.setQuitOnWindowClose(false);
        expect(!engine.quitOnWindowClose());
        engine.setQuitOnWindowClose(true);
        expect(engine.quitOnWindowClose());
    };

    "a window close ends run before that frame's update"_test = [] {
        Log log;
        FakePlatform platform(log, {FakeFrame{}, FakeFrame{true, {}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        log.clear();

        expect(engine.run() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"poll", "A:update", "poll", "A:onExit"});
    };

    "with setQuitOnWindowClose(false), a window close is left to the game's systems"_test = [] {
        Log log;
        FakePlatform platform(log, {FakeFrame{true, {}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setQuitOnWindowClose(false);
        engine.setPlatform(&platform);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        auto reader = std::make_shared<EventReader<WindowCloseRequested>>();
        int closes = 0;
        scene->onUpdate = [&, a, reader](double) {
            closes += static_cast<int>(reader->read(getService<Events<WindowCloseRequested>>(a->registry())).size());
            if (a->updates == 3)
                engine.scenes().pop();   // e.g. after an "are you sure?" dialog
        };
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);

        expect(closes == 1);
        expect(platform.polls == 3_u);
    };

    "a window close sent before run does not end it"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.events<WindowCloseRequested>().send({});
        engine.scenes().push(endsAfter(2, engine, log));
        expect(engine.run() == 0);
        expect(log == Log{"A:onEnter", "A:update", "A:update", "A:onExit"});
    };

    // ---- window resize

    "a window resize resizes the RenderService before that frame's update"_test = [] {
        Log log;
        SpyRenderer renderer;
        FakePlatform platform(log, {FakeFrame{false, {PixelSize{800, 600}}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        RenderService& render = engine.addService<RenderService>(renderer, "");
        float width = 0.0f;
        auto scene = endsAfter(1, engine, log);
        scene->onUpdate = [&](double) {
            width = render.viewport().x;
            engine.scenes().pop();
        };
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);

        expect(width == 800.0_f);
        expect(renderer.resizes == 1);
        expect(renderer.width == 800_u);
        engine.shutdown();
    };

    "several resizes in one frame resize once, to the last size"_test = [] {
        Log log;
        SpyRenderer renderer;
        FakePlatform platform(log, {FakeFrame{false, {PixelSize{800, 600}, PixelSize{1024, 768}}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        engine.addService<RenderService>(renderer, "");
        engine.scenes().push(endsAfter(1, engine, log));

        expect(engine.run() == 0);

        expect(renderer.resizes == 1);
        expect(renderer.width == 1024_u);
        expect(renderer.height == 768_u);
        engine.shutdown();
    };

    "a resize sent before run is not applied"_test = [] {
        Log log;
        SpyRenderer renderer;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.addService<RenderService>(renderer, "");
        engine.events<WindowResized>().send({800, 600});
        engine.scenes().push(endsAfter(1, engine, log));
        expect(engine.run() == 0);
        expect(renderer.resizes == 0);
        engine.shutdown();
    };

    "a window resize without a RenderService is ignored"_test = [] {
        Log log;
        FakePlatform platform(log, {FakeFrame{false, {PixelSize{800, 600}}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        engine.scenes().push(endsAfter(1, engine, log));
        expect(engine.run() == 0);
        expect(engine.scenes().empty());
    };

    "a window resize to zero keeps the RenderService's size"_test = [] {
        Log log;
        SpyRenderer renderer;
        FakePlatform platform(log, {FakeFrame{false, {PixelSize{0, 0}}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        RenderService& render = engine.addService<RenderService>(renderer, "");
        render.resize(640, 480);
        engine.scenes().push(endsAfter(1, engine, log));
        expect(engine.run() == 0);
        expect(render.viewport().x == 640.0_f);
        engine.shutdown();
    };

    "a game system reads the window resizes too"_test = [] {
        Log log;
        FakePlatform platform(log, {FakeFrame{false, {PixelSize{800, 600}}}});
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        auto reader = std::make_shared<EventReader<WindowResized>>();
        uint32_t width = 0;
        scene->onUpdate = [&, a, reader](double) {
            for (const WindowResized& r : reader->read(getService<Events<WindowResized>>(a->registry())))
                width = r.width;
            engine.scenes().pop();
        };
        engine.scenes().push(std::move(scene));
        expect(engine.run() == 0);
        expect(width == 800_u);
    };

    // ---- input

    "init adds the input queues and the Input service"_test = [] {
        Engine engine;
        engine.init();
        expect(engine.services().has<Events<KeyInput>>());
        expect(engine.services().has<Events<MouseButtonInput>>());
        expect(engine.services().has<Events<MouseMoved>>());
        expect(engine.services().has<Input>());
    };

    "init keeps an Input added before it, and twice keeps the same"_test = [] {
        Engine engine;
        Input& mine = engine.addService<Input>();
        engine.init();
        expect(&engine.services().get<Input>() == &mine);
        engine.init();
        expect(&engine.services().get<Input>() == &mine);
    };

    "step folds the key events sent before it into Input"_test = [] {
        Engine engine;
        engine.init();
        engine.events<KeyInput>().send({Key::A, true});
        engine.step(0.016);
        const Input& input = engine.services().get<Input>();
        expect(input.isDown(Key::A));
        expect(input.wasPressed(Key::A));
    };

    "a key held stays down over the next steps, pressed only on the first"_test = [] {
        Engine engine;
        engine.init();
        engine.events<KeyInput>().send({Key::D, true});
        engine.step(0.016);
        engine.step(0.016);
        const Input& input = engine.services().get<Input>();
        expect(input.isDown(Key::D));
        expect(!input.wasPressed(Key::D));   // each event is folded once
        engine.events<KeyInput>().send({Key::D, false});
        engine.step(0.016);
        expect(!input.isDown(Key::D));
        expect(input.wasReleased(Key::D));
        engine.step(0.016);
        expect(!input.wasReleased(Key::D));
    };

    "step folds mouse buttons and moves into Input"_test = [] {
        Engine engine;
        engine.init();
        engine.events<MouseButtonInput>().send({MouseButton::Right, true});
        engine.events<MouseMoved>().send({3.0f, 4.0f});
        engine.events<MouseMoved>().send({30.0f, 40.0f});
        engine.step(0.016);
        const Input& input = engine.services().get<Input>();
        expect(input.wasPressed(MouseButton::Right));
        expect(input.mousePosition().x == 30.0_f);
        expect(input.mousePosition().y == 40.0_f);
    };

    "a system reads Input during the step that folded the events"_test = [] {
        struct Reads : ECS::ISystem {
            bool sawJump = false;
            void update(ECS::Registry& registry, double) override {
                sawJump = getService<Input>(registry).wasPressed(Key::Space);
            }
            const std::string name() const override { return "Reads"; }
        };
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        Reads& reads = scene->systems().addSystem<Reads>(scene->registry());
        engine.scenes().push(std::move(scene));
        engine.events<KeyInput>().send({Key::Space, true});
        engine.step(0.016);
        expect(reads.sawJump);
        engine.step(0.016);
        expect(!reads.sawJump);
    };

    "a key event sent by a system is folded at the next step"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        scene->onUpdate = [a](double) {
            if (a->updates == 1)
                getService<Events<KeyInput>>(a->registry()).send({Key::E, true});
        };
        engine.scenes().push(std::move(scene));
        engine.step(0.016);
        expect(!engine.services().get<Input>().isDown(Key::E));
        engine.step(0.016);
        expect(engine.services().get<Input>().wasPressed(Key::E));
    };

    "step before init folds nothing"_test = [] {
        Engine engine;
        Input& input = engine.addService<Input>();
        Events<KeyInput>& keys = engine.addEvents<KeyInput>();
        keys.send({Key::A, true});
        expect(engine.step(0.016) == 1);
        expect(!input.isDown(Key::A));
    };

    "step without the Input service, or without the queues, still runs"_test = [] {
        Engine engine;
        engine.init();
        engine.events<KeyInput>().send({Key::A, true});
        engine.services().clear();   // a host that removed every service
        expect(engine.step(0.016) == 0);
    };

    "step with Input but no input queue keeps Input as the host set it"_test = [] {
        Engine engine;
        engine.init();
        engine.services().clear();
        Input& input = engine.addService<Input>();
        input.apply(KeyInput{Key::A, true});
        expect(engine.step(0.016) == 0);
        expect(input.isDown(Key::A));
        expect(!input.wasPressed(Key::A));   // a new frame began
    };

    "input after shutdown and init starts again from the new queues"_test = [] {
        Engine engine;
        engine.init();
        engine.events<KeyInput>().send({Key::A, true});
        engine.events<KeyInput>().send({Key::A, false});
        engine.step(0.016);
        engine.shutdown();
        engine.init();
        engine.events<KeyInput>().send({Key::B, true});
        engine.step(0.016);
        const Input& input = engine.services().get<Input>();
        expect(input.wasPressed(Key::B));
        expect(!input.isDown(Key::A));
    };

    "run gives the platform's keys to the systems of the same frame"_test = [] {
        // A platform that presses Space on its first poll.
        class KeyPlatform : public IPlatform {
            public:
                void pollEvents(Services& services) override {
                    if (polls++ == 0)
                        services.get<Events<KeyInput>>().send({Key::Space, true});
                }
                int polls = 0;
        };
        Log log;
        KeyPlatform platform;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.setPlatform(&platform);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        std::vector<bool> pressed;
        scene->onUpdate = [&, a](double) {
            pressed.push_back(getService<Input>(a->registry()).wasPressed(Key::Space));
            if (a->updates == 2)
                engine.scenes().pop();
        };
        engine.scenes().push(std::move(scene));
        expect(engine.run() == 0);
        expect(pressed == std::vector<bool>{true, false});
    };

    // ---- scene requests (SceneRequests, applied by step)

    "init adds the SceneRequests service and the SceneRequestFailed queue"_test = [] {
        Engine engine;
        engine.init();
        expect(engine.services().has<SceneRequests>());
        expect(engine.services().has<Events<SceneRequestFailed>>());
    };

    "init again keeps the SceneRequests and the requests not applied yet"_test = [] {
        Engine engine;
        engine.init();
        SceneRequests* requests = &engine.services().get<SceneRequests>();
        requests->push("menu");
        engine.init();
        expect(&engine.services().get<SceneRequests>() == requests);
        expect(requests->size() == 1_ul);
    };

    "step with no request changes nothing on the stack"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        log.clear();

        engine.step(0.016);

        expect(log == Log{"A:update"});
        expect(engine.scenes().top()->name() == std::string("A"));
    };

    "a push request is applied after the update: the new scene runs from the next step"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("menu", [&log] { return std::make_unique<RecordingScene>("Menu", log); });
        auto game = std::make_unique<RecordingScene>("Game", log);
        game->onUpdate = [&engine](double) { engine.services().get<SceneRequests>().push("menu"); };
        engine.scenes().push(std::move(game));
        log.clear();

        engine.step(0.016);
        expect(log == Log{"Game:update", "Game:onPause", "Menu:onEnter"});
        expect(engine.services().get<SceneRequests>().empty());

        log.clear();
        engine.step(0.016);
        expect(log == Log{"Menu:update"});
    };

    "a scene that asks to pop itself finishes its update first"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(std::make_unique<RecordingScene>("Game", log));
        auto menu = std::make_unique<RecordingScene>("Menu", log);
        menu->onUpdate = [&engine, &log](double) {
            engine.services().get<SceneRequests>().pop();
            log.push_back("Menu:after request");   // still alive: nothing popped yet
        };
        engine.scenes().push(std::move(menu));
        log.clear();

        engine.step(0.016);

        expect(log == Log{"Menu:update", "Menu:after request", "Menu:onExit", "Game:onResume"});
    };

    "a replaceWith request swaps the top scene for the new one"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("level2", [&log] { return std::make_unique<RecordingScene>("Level2", log); });
        auto level1 = std::make_unique<RecordingScene>("Level1", log);
        level1->onUpdate = [&engine](double) { engine.services().get<SceneRequests>().replaceWith("level2"); };
        engine.scenes().push(std::move(level1));
        log.clear();

        engine.step(0.016);

        expect(log == Log{"Level1:update", "Level1:onExit", "Level2:onEnter"});
        expect(engine.scenes().top()->name() == std::string("Level2"));
    };

    "a popAll request empties the stack, and run ends after that frame"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        auto b = std::make_unique<RecordingScene>("B", log);
        b->onUpdate = [&engine](double) { engine.services().get<SceneRequests>().popAll(); };
        engine.scenes().push(std::move(b));
        log.clear();

        expect(engine.run() == 0);

        expect(engine.scenes().empty());
        expect(log == Log{"B:update", "B:onExit", "A:onExit"});   // like clear(): nothing is resumed
    };

    "run ends when a pop request removes the last scene"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.setTargetFrameRate(0.0);
        auto scene = std::make_unique<RecordingScene>("A", log);
        RecordingScene* a = scene.get();
        scene->onUpdate = [&engine, a](double) {
            if (a->updates == 3)
                engine.services().get<SceneRequests>().pop();
        };
        engine.scenes().push(std::move(scene));

        expect(engine.run() == 0);
        expect(engine.scenes().empty());
    };

    "several requests of one frame are applied in the order they were made"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("a", [&log] { return std::make_unique<RecordingScene>("A", log); });
        engine.scenes().registry().add("b", [&log] { return std::make_unique<RecordingScene>("B", log); });
        SceneRequests& requests = engine.services().get<SceneRequests>();
        requests.push("a");
        requests.push("b");
        requests.pop();
        requests.replaceWith("b");

        engine.step(0.0);

        expect(log == Log{"A:onEnter", "A:onPause", "B:onEnter", "B:onExit", "A:onResume", "A:onExit",
                          "B:onEnter"});
        std::vector<std::string> stack;
        engine.scenes().forEach([&stack](Scene& scene) { stack.push_back(scene.name()); });
        expect(stack == std::vector<std::string>{"B"});
    };

    "a push asked after popAll in the same frame still happens"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("menu", [&log] { return std::make_unique<RecordingScene>("Menu", log); });
        engine.scenes().push(std::make_unique<RecordingScene>("Game", log));
        SceneRequests& requests = engine.services().get<SceneRequests>();
        requests.popAll();
        requests.push("menu");

        engine.step(0.0);

        expect(engine.scenes().top()->name() == std::string("Menu"));
    };

    "a request with an unknown id changes nothing, is printed and sent as SceneRequestFailed"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        SceneRequests& requests = engine.services().get<SceneRequests>();
        requests.replaceWith("nope");
        requests.push("missing");
        EventReader<SceneRequestFailed> failures;   // a host reads after the step: it starts awake
        failures.skip(engine.events<SceneRequestFailed>());
        log.clear();

        CaptureCerr cerr;
        engine.step(0.0);

        expect(log == Log{"A:update"});   // nothing popped, nothing pushed
        expect(cerr.count("cannot create the scene 'nope'") == 1_ul);
        expect(cerr.count("cannot create the scene 'missing'") == 1_ul);
        std::vector<SceneRequests::Request> failed;
        for (const SceneRequestFailed& failure : failures.read(engine.events<SceneRequestFailed>()))
            failed.push_back(failure.request);
        expect(failed == std::vector<SceneRequests::Request>{{SceneRequests::Kind::ReplaceWith, "nope"},
                                                             {SceneRequests::Kind::Push, "missing"}});
    };

    "a failed request does not stop the ones after it"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("b", [&log] { return std::make_unique<RecordingScene>("B", log); });
        engine.scenes().push(std::make_unique<RecordingScene>("A", log));
        SceneRequests& requests = engine.services().get<SceneRequests>();
        requests.push("nope");
        requests.push("b");

        CaptureCerr cerr;
        engine.step(0.0);

        expect(engine.scenes().top()->name() == std::string("B"));
    };

    "pop and popAll on an empty stack change nothing and report no failure"_test = [] {
        Engine engine;
        engine.init();
        SceneRequests& requests = engine.services().get<SceneRequests>();
        requests.pop();
        requests.popAll();
        EventReader<SceneRequestFailed> failures;
        failures.skip(engine.events<SceneRequestFailed>());

        expect(engine.step(0.0) == 0);

        expect(engine.scenes().empty());
        expect(failures.read(engine.events<SceneRequestFailed>()).empty());
    };

    "a request made while the requests are applied waits for the next step"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("b", [&log] { return std::make_unique<RecordingScene>("B", log); });
        engine.scenes().registry().add("a", [&log] { return std::make_unique<RecordingScene>("A", log); });
        // Stands in for A's onEnter: the initializer runs while A is being pushed.
        engine.scenes().setInitializer([&engine](Scene& scene) {
            engine.services().injectInto(scene.registry());
            if (scene.name() == "A")
                engine.services().get<SceneRequests>().push("b");
        });
        engine.services().get<SceneRequests>().push("a");

        engine.step(0.0);
        expect(engine.scenes().top()->name() == std::string("A"));
        expect(engine.services().get<SceneRequests>().size() == 1_ul);

        engine.step(0.0);
        expect(engine.scenes().top()->name() == std::string("B"));
    };

    "step before init applies no request"_test = [] {
        Log log;
        Engine engine;
        engine.scenes().registry().add("a", [&log] { return std::make_unique<RecordingScene>("A", log); });
        engine.services().set<SceneRequests>().push("a");

        expect(engine.step(0.0) == 1);
        expect(engine.scenes().empty());
    };

    "shutdown drops the requests not applied yet"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        engine.scenes().registry().add("a", [&log] { return std::make_unique<RecordingScene>("A", log); });
        engine.services().get<SceneRequests>().push("a");

        engine.shutdown();
        engine.init();
        engine.step(0.0);

        expect(engine.scenes().empty());
    };

    "the scene below does not see the event that closed the menu above it"_test = [] {
        // The pause menu pops itself on a KeyInput; the game resumes the next
        // frame, while that event is still kept: its reader must not read it.
        struct Seen { std::vector<int> keys; };
        Log log;
        Engine engine;
        engine.init();
        Seen seen;
        auto game = std::make_unique<RecordingScene>("Game", log);
        auto gameReader = std::make_shared<EventReader<KeyInput>>();
        game->onUpdate = [&engine, &seen, gameReader](double) {
            for (const KeyInput& key : gameReader->read(engine.events<KeyInput>()))
                seen.keys.push_back(static_cast<int>(key.key));
        };
        engine.scenes().push(std::move(game));
        engine.step(0.0);                      // the game reads once, then the menu opens
        auto menu = std::make_unique<RecordingScene>("Menu", log);
        auto menuReader = std::make_shared<EventReader<KeyInput>>();
        menu->onUpdate = [&engine, menuReader](double) {
            if (!menuReader->read(engine.events<KeyInput>()).empty())
                engine.services().get<SceneRequests>().pop();
        };
        engine.scenes().push(std::move(menu));
        engine.step(0.0);                      // the menu runs, the game sleeps

        engine.events<KeyInput>().send({Key::Escape, true});
        engine.step(0.0);                      // the menu reads Escape and pops itself
        expect(engine.scenes().top()->name() == std::string("Game"));

        engine.step(0.0);                      // the game runs again: Escape is still kept
        expect(seen.keys.empty());

        engine.events<KeyInput>().send({Key::Space, true});
        engine.step(0.0);
        expect(seen.keys == std::vector<int>{static_cast<int>(Key::Space)});
    };

    // ---- overlays (letsUpdateThrough, letsDrawThrough)

    "a HUD above the level updates first and can consume a click before the level sees it"_test = [] {
        Log log;
        Engine engine;
        engine.init();
        bool levelSawClick = false;
        auto level = std::make_unique<RecordingScene>("Level", log);
        level->onUpdate = [&engine, &levelSawClick](double) {
            levelSawClick = engine.services().get<Input>().wasPressed(MouseButton::Left);
        };
        auto hud = std::make_unique<RecordingScene>("Hud", log);
        hud->letsUpdateThrough = true;
        hud->letsDrawThrough = true;
        hud->onUpdate = [&engine](double) {
            Input& input = engine.services().get<Input>();
            if (input.wasPressed(MouseButton::Left))
                input.consume(MouseButton::Left);   // the click was on a button of the HUD
        };
        engine.scenes().push(std::move(level));
        engine.scenes().push(std::move(hud));
        log.clear();

        engine.events<MouseButtonInput>().send({MouseButton::Left, true});
        engine.step(0.016);

        expect(log == Log{"Hud:update", "Level:update"});
        expect(!levelSawClick);
    };

    "render draws the level below a pause menu that lets the drawing through, then the menu"_test = [] {
        drawtest::DrawLog::clear();
        SpyRenderer renderer;
        Log log;
        Engine engine;
        engine.init();
        engine.addService<RenderService>(renderer, "");
        auto level = std::make_unique<RecordingScene>("Level", log);
        level->drawPass().add("drawtest::First");
        RecordingScene* levelScene = level.get();
        auto pause = std::make_unique<RecordingScene>("Pause", log);
        pause->drawPass().add("drawtest::Second");
        pause->letsDrawThrough = true;   // but not the update: the level is frozen
        engine.scenes().push(std::move(level));
        engine.scenes().push(std::move(pause));

        engine.step(0.016);
        engine.render();

        expect(drawtest::DrawLog::calls == Log{"drawtest::First", "drawtest::Second"});
        expect(levelScene->updates == 0);
        expect(renderer.beginFrames == 1);
        expect(renderer.endFrames == 1);
        engine.shutdown();
    };
}
