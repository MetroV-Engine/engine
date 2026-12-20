#include <boost/ut.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "Engine/Rendering/DrawPass.hpp"
#include "Engine/Rendering/DrawSystemCatalog.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Renderer/NullRenderer/NullRenderer.hpp"
#include "Support/CaptureCerr.hpp"
#include "Support/TestDrawSystems.hpp"

using namespace boost::ut;
using namespace metrov;
using drawtest::DrawLog;

namespace {
    static_assert(!std::is_copy_constructible_v<DrawPass>, "a pass owns its draw systems: not copyable");
    static_assert(std::is_nothrow_move_constructible_v<DrawPass>, "a pass can be moved");

    using Names = std::vector<std::string>;

    // Draw systems of these tests that the catalog refuses or cannot build.
    class Misnamed : public IDrawSystem {
        public:
            void draw(ECS::Registry&, RenderService&) override {}
            std::string name() const override { return "passtest::NotThis"; }
    };

    void registerFaultyOnce() {
        static const bool done = [] {
            DrawSystemCatalog& catalog = DrawSystemCatalog::instance();
            catalog.add<Misnamed>("passtest::Misnamed");
            catalog.add("passtest::Throws", []() -> std::unique_ptr<IDrawSystem> {
                throw std::runtime_error("no GPU");
            });
            catalog.add("passtest::ThrowsInt", []() -> std::unique_ptr<IDrawSystem> { throw 42; });
            return true;
        }();
        (void)done;
    }

    // A pass whose warnings are kept in `warnings`.
    DrawPass collecting(const Names& names, Names& warnings) {
        return DrawPass(names, [&warnings](const std::string& message) { warnings.push_back(message); });
    }
}

void run_draw_pass_tests() {
    registerFaultyOnce();

    // ---- constructors, size, empty, names

    "a default pass is empty and draws nothing"_test = [] {
        DrawLog::clear();
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, "");
        ECS::Registry world;
        DrawPass pass;
        expect(pass.empty());
        expect(pass.size() == 0_u);
        expect(pass.names().empty());
        pass.draw(world, render);
        expect(DrawLog::calls.empty());
        expect(renderer.recorded().empty());
    };

    "a pass built from an empty list is empty, without warnings"_test = [] {
        Names warnings;
        const DrawPass pass = collecting({}, warnings);
        expect(pass.empty());
        expect(warnings.empty());
    };

    "a pass creates its draw systems from the catalog, in order"_test = [] {
        Names warnings;
        const DrawPass pass = collecting({"drawtest::Second", "drawtest::First"}, warnings);
        expect(pass.size() == 2_u);
        expect(!pass.empty());
        expect(pass.names() == Names{"drawtest::Second", "drawtest::First"});
        expect(warnings.empty());
    };

    "a name listed twice gives two draw systems"_test = [] {
        const DrawPass pass({"drawtest::First", "drawtest::First"});
        expect(pass.names() == Names{"drawtest::First", "drawtest::First"});
    };

    "an unknown name is skipped with a warning, and the others are created"_test = [] {
        Names warnings;
        const DrawPass pass = collecting({"drawtest::First", "passtest::Unknown", "drawtest::Second"}, warnings);
        expect(pass.names() == Names{"drawtest::First", "drawtest::Second"});
        expect(warnings == Names{"unknown draw system 'passtest::Unknown', skipped"});
    };

    "an empty name is skipped with a warning"_test = [] {
        Names warnings;
        const DrawPass pass = collecting({"", "drawtest::First"}, warnings);
        expect(pass.names() == Names{"drawtest::First"});
        expect(warnings == Names{"a draw system name must be a non-empty string, skipped"});
    };

    "a draw system the catalog refuses is skipped with a warning"_test = [] {
        Names warnings;
        CaptureCerr cerr;   // the catalog prints its own error
        const DrawPass pass = collecting({"passtest::Misnamed"}, warnings);
        expect(pass.empty());
        expect(warnings.size() == 1_u);
        expect(warnings[0].find("'passtest::Misnamed' cannot be created") != std::string::npos);
    };

    "a draw system whose constructor throws is skipped with a warning"_test = [] {
        Names warnings;
        const DrawPass pass = collecting({"passtest::Throws", "passtest::ThrowsInt", "drawtest::First"}, warnings);
        expect(pass.names() == Names{"drawtest::First"});
        expect(warnings == Names{"draw system 'passtest::Throws' failed to start: no GPU, skipped",
                                 "draw system 'passtest::ThrowsInt' failed to start: unknown error, skipped"});
    };

    "without a warning handler, warnings are printed on std::cerr"_test = [] {
        CaptureCerr cerr;
        const DrawPass pass({"passtest::Unknown"});
        expect(pass.empty());
        expect(cerr.text() == "[draw] warning: unknown draw system 'passtest::Unknown', skipped\n");
    };

    "a moved pass keeps its draw systems"_test = [] {
        DrawPass source({"drawtest::First", "drawtest::Second"});
        DrawPass moved(std::move(source));
        expect(moved.names() == Names{"drawtest::First", "drawtest::Second"});
        DrawPass assigned;
        assigned = std::move(moved);
        expect(assigned.size() == 2_u);
    };

    // ---- add (name)

    "add(name) appends a draw system after the others"_test = [] {
        DrawPass pass({"drawtest::First"});
        expect(pass.add("drawtest::Second"));
        expect(pass.names() == Names{"drawtest::First", "drawtest::Second"});
    };

    "add(name) of an unknown or empty name adds nothing, with a warning"_test = [] {
        Names warnings;
        DrawPass pass = collecting({}, warnings);
        expect(!pass.add("passtest::Unknown"));
        expect(!pass.add(""));
        expect(pass.empty());
        expect(warnings.size() == 2_u);
    };

    // ---- add (system)

    "add(system) appends a draw system made by code"_test = [] {
        DrawPass pass({"drawtest::First"});
        expect(pass.add(std::make_unique<drawtest::Second>()));
        expect(pass.names() == Names{"drawtest::First", "drawtest::Second"});
    };

    "add(system) refuses a null draw system, without a warning"_test = [] {
        Names warnings;
        DrawPass pass = collecting({}, warnings);
        expect(!pass.add(std::unique_ptr<IDrawSystem>{}));
        expect(pass.empty());
        expect(warnings.empty());
    };

    // ---- draw

    "draw calls every draw system in order, on the world and the service given"_test = [] {
        DrawLog::clear();
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, "");
        ECS::Registry world;
        DrawPass pass({"drawtest::Second", "drawtest::First"});

        renderer.beginFrame(gfx::Black);   // the NullRenderer records inside a frame
        pass.draw(world, render);
        renderer.endFrame();

        expect(DrawLog::calls == Names{"drawtest::Second", "drawtest::First"});
        expect(DrawLog::worlds == std::vector<ECS::Registry*>{&world, &world});
        expect(DrawLog::services == std::vector<RenderService*>{&render, &render});
        expect((renderer.recorded().size() == 2_u) >> fatal);
        expect(renderer.recorded()[0].rect.dest.x == 2.0f);
        expect(renderer.recorded()[1].rect.dest.x == 1.0f);
    };

    "draw can be called again: every call draws again"_test = [] {
        DrawLog::clear();
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, "");
        ECS::Registry world;
        DrawPass pass({"drawtest::First"});
        pass.draw(world, render);
        pass.draw(world, render);
        expect(DrawLog::calls.size() == 2_u);
    };

    "draw never frames: no beginFrame nor endFrame"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, "");
        ECS::Registry world;
        DrawPass pass({"drawtest::First"});
        pass.draw(world, render);
        expect(renderer.framesPresented() == 0_u);
    };

    "draw lets the exception of a draw system through, after the ones before it"_test = [] {
        DrawLog::clear();
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, "");
        ECS::Registry world;
        DrawPass pass({"drawtest::First", "drawtest::Throwing", "drawtest::Second"});
        expect(throws<std::runtime_error>([&] { pass.draw(world, render); }));
        expect(DrawLog::calls == Names{"drawtest::First"});
    };

    "a draw system sets the camera; the host may set it again after the pass"_test = [] {
        gfx::NullRenderer renderer(64, 64);
        RenderService render(renderer, "");
        ECS::Registry world;
        DrawPass pass({"drawtest::CameraSetter"});

        renderer.beginFrame(gfx::Black);
        pass.draw(world, render);
        expect(renderer.camera().center.x == 10.0f);
        expect(renderer.camera().zoom == 3.0f);
        renderer.setCamera(gfx::Camera2D{gfx::Vec2{5.0f, 6.0f}, 2.0f});   // the editor's free camera
        renderer.endFrame();

        expect(renderer.camera().center.x == 5.0f);
        expect(renderer.camera().zoom == 2.0f);
    };
}
