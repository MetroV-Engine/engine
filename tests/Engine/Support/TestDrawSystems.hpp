#pragma once

#include <stdexcept>
#include <string>
#include <vector>

#include "ECS/ECS.hpp"
#include "Engine/Rendering/DrawSystemCatalog.hpp"
#include "Engine/Rendering/IDrawSystem.hpp"
#include "Engine/Rendering/RenderService.hpp"

// Draw systems shared by the rendering tests, registered with E_DRAW_SYSTEM
// in a namespace of their own: the catalog is process-wide.
namespace drawtest {
    // What the draw systems did, reset by every test.
    struct DrawLog {
        static inline std::vector<std::string> calls;          // names, in call order
        static inline std::vector<ECS::Registry*> worlds;     // the world of each call
        static inline std::vector<metrov::RenderService*> services;  // the service of each call

        static void clear() {
            calls.clear();
            worlds.clear();
            services.clear();
        }
    };

    // Logs the call and draws a rect whose x is `X`, so that the order also
    // shows in the renderer.
    template<int X>
    class Recorder : public metrov::IDrawSystem {
        public:
            void draw(ECS::Registry& world, metrov::RenderService& render) override {
                DrawLog::calls.push_back(name());
                DrawLog::worlds.push_back(&world);
                DrawLog::services.push_back(&render);
                render.renderer().drawRect(gfx::RectDraw{gfx::Rect{static_cast<float>(X), 0.0f, 1.0f, 1.0f}});
            }
    };

    class First : public Recorder<1> {
        public:
            std::string name() const override { return "drawtest::First"; }
    };

    class Second : public Recorder<2> {
        public:
            std::string name() const override { return "drawtest::Second"; }
    };

    // Sets the camera to center (10, 20), zoom 3.
    class CameraSetter : public metrov::IDrawSystem {
        public:
            void draw(ECS::Registry&, metrov::RenderService& render) override {
                render.renderer().setCamera(gfx::Camera2D{gfx::Vec2{10.0f, 20.0f}, 3.0f});
            }
            std::string name() const override { return "drawtest::CameraSetter"; }
    };

    // Throws from draw().
    class Throwing : public metrov::IDrawSystem {
        public:
            void draw(ECS::Registry&, metrov::RenderService&) override { throw std::runtime_error("draw failed"); }
            std::string name() const override { return "drawtest::Throwing"; }
    };
}

E_DRAW_SYSTEM(drawtest::First)
E_DRAW_SYSTEM(drawtest::Second)
E_DRAW_SYSTEM(drawtest::CameraSetter)
E_DRAW_SYSTEM(drawtest::Throwing)
