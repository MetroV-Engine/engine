// The runtime: runs a scene file with the engine, without the editor.
//
//   runtime <scene file> [--fps N] [--backend=bgfx|sdl] [--size WxH]
//
// It installs every game linked into the program (GameCatalog: their
// services), builds a DataScene from the file (entities + the systems it
// lists), pushes it and runs the engine's loop until the window is closed
// (WindowCloseRequested), the game sends AppExit, or no scene is left.
// A scene that draws (its file lists "drawSystems") gets a window and a
// renderer, owned here: the engine only borrows them. It names no game:
// which games it contains is chosen in CMake.
#include <cstdio>
#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "Engine/Engine.hpp"
#include "Engine/Game/GameCatalog.hpp"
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

    // Loaded first: whether it draws decides whether a window is needed.
    std::unique_ptr<metrov::DataScene> scene = metrov::DataScene::fromFile(options.scene, "main");
    if (!scene) {
        std::fprintf(stderr, "Cannot run '%s' (see the errors above).\n", options.scene.c_str());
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
        platform = metrov::SdlPlatform::create("MetroV - " + options.scene, options.width, options.height, &error);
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
        engine.addService<metrov::RenderService>(*renderer, tools::pathNextToExecutable("assets/")).resize(size.width, size.height);
        engine.setPlatform(platform.get());
    }
    // The games prepare the engine (their services). Which games are there
    // is decided by what is linked into the program, not by this code.
    try {
        metrov::GameCatalog::instance().installAll(engine);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "A game failed to install: %s\n", error.what());
        engine.shutdown();
        return 1;
    }

    engine.scenes().push(std::move(scene));
    const int code = engine.run();
    engine.shutdown();   // destroys the scenes, then the services (a game's terminal is released here)
    if (loadedWithErrors)
        std::fprintf(stderr, "'%s' ran with load errors (see above).\n", options.scene.c_str());
    return code;
}
