// The runtime: runs a game with the engine, without the editor.
//
//   runtime <game folder | project.json | scene file> [--fps N] [--backend=bgfx|sdl] [--size WxH]
//
// A game folder (or its project.json, see Engine/Project/Project.hpp) says
// which game's code to install (one of the games linked into the program,
// GameCatalog), which scenes the game has (registered by id, so a system can
// ask for another one) and where its assets are; the start scene is pushed.
// A scene file alone is pushed with no game installed, its assets next to the
// executable. Then the engine's loop runs until the window is closed
// (WindowCloseRequested), the game sends AppExit, or no scene is left.
// A start scene that draws (its file lists "drawSystems") gets a window and a
// renderer, owned here: the engine only borrows them. It names no game:
// which games it contains is chosen in CMake.
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Engine/Engine.hpp"
#include "Engine/Game/GameCatalog.hpp"
#include "Engine/Project/Project.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Engine/Scenes/DataScene.hpp"
#include "Options.hpp"
#include "Platform/Sdl/BasePath.hpp"
#include "Renderer/RendererFactory/RendererFactory.hpp"
#include "Platform/Sdl/SdlPlatform.hpp"

int main(int argc, char** argv)
{
    const runtime::ParseResult parsed = runtime::parseOptions(std::vector<std::string>(argv + 1, argv + argc));
    if (!parsed.options) {
        std::fprintf(stderr, "%s\n\n%s", parsed.error.c_str(), runtime::usage(argv[0]).c_str());
        return 2;
    }
    const runtime::Options& options = *parsed.options;
    if (options.help) {
        std::printf("%s", runtime::usage(argv[0]).c_str());
        return 0;
    }

    // What to run: a project (its game, its scenes, its assets) or one scene
    // file. The start scene is loaded first: whether it draws decides
    // whether a window is needed.
    std::optional<metrov::Project> project;
    std::unique_ptr<metrov::DataScene> scene;
    std::string title = options.target;
    std::string assets;
    if (metrov::isProjectPath(options.target)) {
        project = metrov::loadProject(options.target);
        if (!project) {
            std::fprintf(stderr, "Cannot run '%s' (see the errors above).\n", options.target.c_str());
            return 1;
        }
        if (!project->game.empty() && !metrov::GameCatalog::instance().has(project->game)) {
            std::string available;
            for (const std::string& name : metrov::GameCatalog::instance().names())
                available += (available.empty() ? "" : ", ") + name;
            std::fprintf(stderr, "The game '%s' of '%s' is not in this runtime (games here: %s).\n",
                         project->game.c_str(), options.target.c_str(), available.empty() ? "none" : available.c_str());
            return 1;
        }
        const metrov::ProjectScene* start = project->scene(project->startScene);   // checked by loadProject
        scene = metrov::DataScene::fromFile(start->file, start->id);
        title = project->name;
        assets = project->assets.string();
    } else {
        scene = metrov::DataScene::fromFile(options.target, "main");
        assets = tools::pathNextToExecutable("assets/");
    }
    if (!scene) {
        std::fprintf(stderr, "Cannot run '%s' (see the errors above).\n", options.target.c_str());
        return 1;
    }
    bool loadedWithErrors = !scene->loadReport().ok();
    scene->setReportHandler(
        [&loadedWithErrors](const std::string&, const metrov::serial::Report& report) { loadedWithErrors = !report.ok(); });

    // Declared before the engine, so destroyed after it: its services
    // (RenderService) borrow the renderer, which draws in the window.
    std::unique_ptr<metrov::SdlPlatform> platform;
    std::unique_ptr<gfx::IRenderer> renderer;
    if (!scene->info().drawSystems.empty()) {
        if (!gfx::isBackendBuilt(options.backend)) {
            std::fprintf(stderr, "This build has no bgfx backend (ENGINE_RENDERER_BGFX=OFF), use --backend=sdl.\n");
            return 1;
        }
        std::string error;
        platform = metrov::SdlPlatform::create("MetroV - " + title, options.width, options.height, &error);
        if (!platform) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        const metrov::PixelSize size = platform->pixelSize();
        renderer = gfx::makeRenderer(options.backend, platform->window(), size.width, size.height);
        if (!renderer) {
            std::fprintf(stderr, "Cannot create the renderer (see the errors above)%s.\n",
                         options.backend == gfx::Backend::Bgfx ? "; --backend=sdl draws without bgfx" : "");
            return 1;
        }
    }

    metrov::Engine engine;
    engine.init();
    engine.setTargetFrameRate(options.fps);
    if (renderer) {
        const metrov::PixelSize size = platform->pixelSize();
        engine.addService<metrov::RenderService>(*renderer, assets).resize(size.width, size.height);
        engine.setPlatform(platform.get());
    }
    // The project's game prepares the engine (its services); a scene file
    // alone installs none. Which games exist is decided by what is linked
    // into the program, not by this code.
    if (project && !project->game.empty()) {
        try {
            metrov::GameCatalog::instance().install(project->game, engine);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "The game '%s' failed to install: %s\n", project->game.c_str(), error.what());
            engine.shutdown();
            return 1;
        }
    }
    if (project && !metrov::registerScenes(*project, engine.scenes().registry())) {
        engine.shutdown();
        return 1;
    }

    engine.scenes().push(std::move(scene));
    const int code = engine.run();
    engine.shutdown();   // destroys the scenes, then the services (a game's terminal is released here)
    if (loadedWithErrors)
        std::fprintf(stderr, "'%s' ran with load errors (see above).\n", options.target.c_str());
    return code;
}
