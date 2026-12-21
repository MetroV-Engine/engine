#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Scenes/Scene.hpp"

// A scene that records what the SceneManager does to it, as "<name>:<event>"
// lines in a log shared by every scene of a test.
class RecordingScene : public metrov::Scene {
    public:
        RecordingScene(std::string name, std::vector<std::string>& log)
            : metrov::Scene(name), _log(log), _label(std::move(name)) {}

        // Called at the end of update(): a test makes the scene pop itself,
        // stop the engine... from there. Must be the last thing update() does,
        // since popping destroys the scene.
        std::function<void(double)> onUpdate;
        int updates = 0;
        double lastDt = -1.0;

        void update(double dt) override
        {
            ++updates;
            lastDt = dt;
            _log.push_back(_label + ":update");
            metrov::Scene::update(dt);
            if (onUpdate)
                onUpdate(dt);
        }

        // Counted, not logged: the logs of the tests stay about the lifecycle
        // and the updates. onDraw lets a test see the order of the draws.
        int draws = 0;
        std::function<void()> onDraw;

        void draw(metrov::RenderService& render) override
        {
            ++draws;
            if (onDraw)
                onDraw();
            metrov::Scene::draw(render);
        }

        void onEnter() override { _log.push_back(_label + ":onEnter"); }
        void onExit() override { _log.push_back(_label + ":onExit"); }
        void onPause() override { _log.push_back(_label + ":onPause"); }
        void onResume() override { _log.push_back(_label + ":onResume"); }

    private:
        std::vector<std::string>& _log;
        std::string _label;
};

using Log = std::vector<std::string>;
