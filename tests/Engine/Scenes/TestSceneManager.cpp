#include <boost/ut.hpp>

#include <memory>
#include <string>

#include "Engine/Rendering/RenderService.hpp"
#include "Engine/Scenes/SceneManager.hpp"
#include "Support/RecordingScene.hpp"
#include "Support/SpyRenderer.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    std::unique_ptr<RecordingScene> make(const std::string& name, Log& log) {
        return std::make_unique<RecordingScene>(name, log);
    }
}

void run_scene_manager_tests() {
    // ---- empty / top

    "a new manager is empty and has no top scene"_test = [] {
        SceneManager scenes;
        expect(scenes.empty());
        expect(scenes.top() == nullptr);
    };

    "top returns the last pushed scene"_test = [] {
        Log log;
        SceneManager scenes;
        auto a = make("A", log);
        auto b = make("B", log);
        Scene* pa = a.get();
        Scene* pb = b.get();
        scenes.push(std::move(a));
        expect(scenes.top() == pa);
        scenes.push(std::move(b));
        expect(scenes.top() == pb);
        expect(!scenes.empty());
    };

    // ---- push

    "push calls onEnter on the new scene"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        expect(log == Log{"A:onEnter"});
    };

    "push pauses the previous top scene before entering the new one"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.push(make("B", log));
        expect(log == Log{"A:onEnter", "A:onPause", "B:onEnter"});
    };

    "push of a null scene is ignored"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(nullptr);
        expect(scenes.empty());

        scenes.push(make("A", log));
        scenes.push(nullptr);
        expect(log == Log{"A:onEnter"}); // A was not paused
        expect(scenes.top()->name() == std::string("A"));
    };

    "push of an empty unique_ptr is ignored, without running the initializer"_test = [] {
        Log log;
        int calls = 0;
        SceneManager scenes;
        scenes.setInitializer([&calls](Scene&) { ++calls; });
        scenes.push(make("A", log));
        log.clear();

        scenes.push(std::unique_ptr<Scene>{});

        expect(calls == 1);
        expect(log.empty());   // A is not paused
        expect(scenes.top()->name() == std::string("A"));
    };

    // ---- pop

    "pop exits the top scene and resumes the one below"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.push(make("B", log));
        log.clear();

        scenes.pop();

        expect(log == Log{"B:onExit", "A:onResume"});
        expect(scenes.top()->name() == std::string("A"));
    };

    "pop of the last scene empties the manager without resuming anything"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        log.clear();

        scenes.pop();

        expect(log == Log{"A:onExit"});
        expect(scenes.empty());
        expect(scenes.top() == nullptr);
    };

    "pop on an empty manager does nothing"_test = [] {
        SceneManager scenes;
        scenes.pop();
        expect(scenes.empty());
    };

    "pop destroys the scene"_test = [] {
        SceneManager scenes;
        bool destroyed = false;
        struct Probe : Scene {
            explicit Probe(bool& d) : Scene("Probe"), _d(d) {}
            ~Probe() override { _d = true; }
            bool& _d;
        };
        scenes.push(std::make_unique<Probe>(destroyed));
        expect(!destroyed);
        scenes.pop();
        expect(destroyed);
    };

    // ---- clear

    "clear exits every scene from the top down, without resuming any"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.push(make("B", log));
        scenes.push(make("C", log));
        log.clear();

        scenes.clear();

        expect(log == Log{"C:onExit", "B:onExit", "A:onExit"});
        expect(scenes.empty());
    };

    "clear on an empty manager does nothing"_test = [] {
        SceneManager scenes;
        scenes.clear();
        expect(scenes.empty());
    };

    "clear can be called twice"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.clear();
        log.clear();
        scenes.clear();
        expect(log.empty());
    };

    "a manager can be reused after clear"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.clear();
        scenes.push(make("B", log));
        expect(scenes.top()->name() == std::string("B"));
    };

    "the destructor exits the remaining scenes"_test = [] {
        Log log;
        {
            SceneManager scenes;
            scenes.push(make("A", log));
            scenes.push(make("B", log));
            log.clear();
        }
        expect(log == Log{"B:onExit", "A:onExit"});
    };

    // ---- update

    "update on an empty manager does nothing"_test = [] {
        SceneManager scenes;
        scenes.update(1.0);
        expect(scenes.empty());
    };

    "update runs the only scene with dt"_test = [] {
        Log log;
        SceneManager scenes;
        auto scene = make("A", log);
        RecordingScene* a = scene.get();
        scenes.push(std::move(scene));

        scenes.update(0.5);

        expect(a->updates == 1);
        expect(a->lastDt == 0.5);
    };

    "update skips the covered scenes by default"_test = [] {
        Log log;
        SceneManager scenes;
        auto bottom = make("A", log);
        RecordingScene* a = bottom.get();
        auto top = make("B", log);
        RecordingScene* b = top.get();
        scenes.push(std::move(bottom));
        scenes.push(std::move(top));

        scenes.update(1.0);

        expect(a->updates == 0);
        expect(b->updates == 1);
    };

    "update runs the scene below a top scene that lets the update through, top first"_test = [] {
        Log log;
        SceneManager scenes;
        auto bottom = make("A", log);
        RecordingScene* a = bottom.get();
        auto top = make("B", log);
        top->letsUpdateThrough = true;
        scenes.push(std::move(bottom));
        scenes.push(std::move(top));
        log.clear();

        scenes.update(0.1);

        expect(a->updates == 1);
        expect(a->lastDt == 0.1);
        expect(log == Log{"B:update", "A:update"}); // top to bottom: a HUD sees the input first
    };

    "the update goes down while each scene lets it through, and stops at one that does not"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.push(make("B", log));   // lets nothing through: A is not reached
        auto c = make("C", log);
        c->letsUpdateThrough = true;
        scenes.push(std::move(c));
        auto d = make("D", log);
        d->letsUpdateThrough = true;
        scenes.push(std::move(d));
        log.clear();

        scenes.update(1.0);

        expect(log == Log{"D:update", "C:update", "B:update"});
    };

    "a covered scene's own letsUpdateThrough does not make it update"_test = [] {
        Log log;
        SceneManager scenes;
        auto bottom = make("A", log);
        bottom->letsUpdateThrough = true;   // about the scenes below A, there are none
        auto middle = make("B", log);
        middle->letsUpdateThrough = true;
        scenes.push(std::move(bottom));
        scenes.push(std::move(middle));
        scenes.push(make("C", log));        // lets nothing through
        log.clear();

        scenes.update(1.0);

        expect(log == Log{"C:update"});
    };

    "letsDrawThrough alone does not let the update through"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        auto pause = make("Pause", log);
        pause->letsDrawThrough = true;
        scenes.push(std::move(pause));
        log.clear();

        scenes.update(1.0);

        expect(log == Log{"Pause:update"});
    };

    "the bottom scene letting the update through changes nothing"_test = [] {
        Log log;
        SceneManager scenes;
        auto only = make("A", log);
        only->letsUpdateThrough = true;
        scenes.push(std::move(only));
        log.clear();

        scenes.update(1.0);

        expect(log == Log{"A:update"});
    };

    "update of the manager accepts a zero dt"_test = [] {
        Log log;
        SceneManager scenes;
        auto scene = make("A", log);
        RecordingScene* a = scene.get();
        scenes.push(std::move(scene));
        scenes.update(0.0);
        expect(a->updates == 1);
        expect(a->lastDt == 0.0);
    };

    "a scene can pop itself during update"_test = [] {
        Log log;
        SceneManager scenes;
        auto scene = make("A", log);
        scene->onUpdate = [&scenes](double) { scenes.pop(); };
        scenes.push(std::move(scene));

        scenes.update(1.0);

        expect(scenes.empty());
        expect(log == Log{"A:onEnter", "A:update", "A:onExit"});
    };

    "a scene popping itself resumes the one below"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        auto top = make("B", log);
        top->onUpdate = [&scenes](double) { scenes.pop(); };
        scenes.push(std::move(top));
        log.clear();

        scenes.update(1.0);

        expect(log == Log{"B:update", "B:onExit", "A:onResume"});
        expect(scenes.top()->name() == std::string("A"));
    };

    "a scene can push another scene during update"_test = [] {
        Log log;
        SceneManager scenes;
        auto scene = make("A", log);
        scene->onUpdate = [&scenes, &log](double) {
            scenes.push(std::make_unique<RecordingScene>("B", log));
            scenes.top()->onExit(); // exercises top() while the vector grew
        };
        scenes.push(std::move(scene));

        scenes.update(1.0);

        expect(scenes.top()->name() == std::string("B"));
    };

    // ---- draw

    "draw on an empty manager does nothing"_test = [] {
        SpyRenderer renderer;
        RenderService render(renderer, "");
        SceneManager scenes;
        scenes.draw(render);
        expect(renderer.null().recorded().empty());
    };

    "draw draws only the top scene by default"_test = [] {
        Log log;
        SpyRenderer renderer;
        RenderService render(renderer, "");
        SceneManager scenes;
        auto bottom = make("A", log);
        RecordingScene* a = bottom.get();
        auto top = make("B", log);
        RecordingScene* b = top.get();
        scenes.push(std::move(bottom));
        scenes.push(std::move(top));

        scenes.draw(render);

        expect(a->draws == 0);
        expect(b->draws == 1);
    };

    "draw draws the scenes a top scene lets the drawing through to, bottom first"_test = [] {
        Log log;
        Log drawn;
        SpyRenderer renderer;
        RenderService render(renderer, "");
        SceneManager scenes;
        auto level = make("Level", log);
        level->onDraw = [&drawn] { drawn.push_back("Level"); };
        auto pause = make("Pause", log);
        pause->letsDrawThrough = true;
        pause->onDraw = [&drawn] { drawn.push_back("Pause"); };
        scenes.push(std::move(level));
        scenes.push(std::move(pause));

        scenes.draw(render);

        expect(drawn == Log{"Level", "Pause"});
    };

    "the drawing goes down while each scene lets it through, and stops at one that does not"_test = [] {
        Log log;
        Log drawn;
        SpyRenderer renderer;
        RenderService render(renderer, "");
        SceneManager scenes;
        for (const char* name : {"A", "B", "C", "D"}) {
            auto scene = make(name, log);
            scene->letsDrawThrough = std::string(name) != "B" && std::string(name) != "A";
            scene->onDraw = [&drawn, name] { drawn.push_back(name); };
            scenes.push(std::move(scene));
        }

        scenes.draw(render);

        expect(drawn == Log{"B", "C", "D"});   // B lets nothing through: A is hidden
    };

    "letsUpdateThrough alone does not let the drawing through"_test = [] {
        Log log;
        SpyRenderer renderer;
        RenderService render(renderer, "");
        SceneManager scenes;
        auto bottom = make("A", log);
        RecordingScene* a = bottom.get();
        auto top = make("B", log);
        top->letsUpdateThrough = true;
        scenes.push(std::move(bottom));
        scenes.push(std::move(top));

        scenes.draw(render);

        expect(a->draws == 0);
    };

    "draw never updates a scene"_test = [] {
        Log log;
        SpyRenderer renderer;
        RenderService render(renderer, "");
        SceneManager scenes;
        auto scene = make("A", log);
        RecordingScene* a = scene.get();
        scenes.push(std::move(scene));
        log.clear();

        scenes.draw(render);

        expect(a->updates == 0);
        expect(log.empty());
    };

    // ---- replace

    "replace exits the top scene and enters the new one, without resuming the one below"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.push(make("B", log));
        log.clear();

        scenes.replace(make("C", log));

        expect(log == Log{"B:onExit", "C:onEnter"});
        expect(scenes.top()->name() == std::string("C"));
        std::vector<std::string> seen;
        scenes.forEach([&seen](Scene& scene) { seen.push_back(scene.name()); });
        expect(seen == std::vector<std::string>{"A", "C"});
    };

    "replace on an empty manager is a push"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.replace(make("A", log));
        expect(log == Log{"A:onEnter"});
        expect(scenes.top()->name() == std::string("A"));
    };

    "replace with a null scene changes nothing"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        log.clear();

        scenes.replace(std::unique_ptr<Scene>{});

        expect(log.empty());
        expect(scenes.top()->name() == std::string("A"));
    };

    "replace runs the initializer on the new scene before its onEnter"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.setInitializer([&log](Scene& scene) { log.push_back(scene.name() + ":init"); });
        log.clear();

        scenes.replace(make("B", log));

        expect(log == Log{"A:onExit", "B:init", "B:onEnter"});
    };

    "replace by id creates the scene, then replaces the top one"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("level2", [&log] { return std::make_unique<RecordingScene>("Level2", log); });
        scenes.push(make("Level1", log));
        log.clear();

        expect(scenes.replace("level2"));

        expect(log == Log{"Level1:onExit", "Level2:onEnter"});
        expect(scenes.top()->name() == std::string("Level2"));
    };

    "replace by id of an unknown id returns false and pops nothing"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        log.clear();

        expect(!scenes.replace("nope"));

        expect(log.empty());
        expect(scenes.top()->name() == std::string("A"));
    };

    "replace by id with a factory returning nothing returns false and pops nothing"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("empty", [] { return std::unique_ptr<Scene>{}; });
        scenes.push(make("A", log));

        expect(!scenes.replace("empty"));
        expect(scenes.top()->name() == std::string("A"));
    };

    "replace by id on an empty manager pushes the scene"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("a", [&log] { return std::make_unique<RecordingScene>("A", log); });
        expect(scenes.replace("a"));
        expect(scenes.top()->name() == std::string("A"));
    };

    // ---- push by id

    "push by id creates, pushes and enters the registered scene"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("menu", [&log] { return std::make_unique<RecordingScene>("Menu", log); });

        expect(scenes.push("menu"));

        expect(scenes.top() != nullptr);
        expect(scenes.top()->name() == std::string("Menu"));
        expect(log == Log{"Menu:onEnter"});
    };

    "push by id of an unknown id returns false and changes nothing"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        log.clear();

        expect(!scenes.push("nope"));

        expect(scenes.top()->name() == std::string("A"));
        expect(log.empty());
    };

    "push by id with an empty id returns false"_test = [] {
        SceneManager scenes;
        expect(!scenes.push(""));
        expect(scenes.empty());
    };

    "push by id pauses the scene below"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("b", [&log] { return std::make_unique<RecordingScene>("B", log); });
        scenes.push(make("A", log));
        log.clear();

        scenes.push("b");

        expect(log == Log{"A:onPause", "B:onEnter"});
    };

    "push by id twice builds two distinct scenes"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("b", [&log] { return std::make_unique<RecordingScene>("B", log); });
        scenes.push("b");
        Scene* first = scenes.top();
        scenes.push("b");
        expect(scenes.top() != first);
    };

    "push by id with a factory returning nothing returns false"_test = [] {
        SceneManager scenes;
        scenes.registry().add("broken", [] { return std::unique_ptr<Scene>(); });
        expect(!scenes.push("broken"));
        expect(scenes.empty());
    };

    "the registry is the same on every call"_test = [] {
        SceneManager scenes;
        expect(&scenes.registry() == &scenes.registry());
        const SceneManager& view = scenes;
        expect(&view.registry() == &scenes.registry());
    };

    // ---- initializer

    "the initializer runs on a scene before its onEnter"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.setInitializer([&log](Scene& scene) { log.push_back(scene.name() + ":init"); });
        scenes.push(make("A", log));
        expect(log == Log{"A:init", "A:onEnter"});
    };

    "the initializer also runs on scenes pushed by id"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.registry().add("b", [&log] { return std::make_unique<RecordingScene>("B", log); });
        scenes.setInitializer([&log](Scene& scene) { log.push_back(scene.name() + ":init"); });
        scenes.push("b");
        expect(log == Log{"B:init", "B:onEnter"});
    };

    "the initializer does not run for a null scene or an unknown id"_test = [] {
        int calls = 0;
        SceneManager scenes;
        scenes.setInitializer([&calls](Scene&) { ++calls; });
        scenes.push(nullptr);
        scenes.push("nope");
        expect(calls == 0);
    };

    "an empty initializer is allowed"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.setInitializer({});
        scenes.push(make("A", log));
        expect(!scenes.empty());
    };

    // ---- forEach

    "forEach visits the scenes bottom to top"_test = [] {
        Log log;
        SceneManager scenes;
        scenes.push(make("A", log));
        scenes.push(make("B", log));
        std::vector<std::string> seen;
        scenes.forEach([&seen](Scene& scene) { seen.push_back(scene.name()); });
        expect(seen == std::vector<std::string>{"A", "B"});
    };

    "forEach on an empty manager does nothing"_test = [] {
        SceneManager scenes;
        int calls = 0;
        scenes.forEach([&calls](Scene&) { ++calls; });
        expect(calls == 0);
    };
}
