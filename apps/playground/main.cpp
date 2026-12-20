/*
    Created on: 11/17/26
    Filename: main.cpp
    Description: The playground game in the editor: an ECS world drawn through IRenderer into the Viewport.

    ███╗   ███╗███████╗████████╗██████╗  ██████╗ ██╗   ██╗
    ████╗ ████║██╔════╝╚══██╔══╝██╔══██╗██╔═══██╗██║   ██║
    ██╔████╔██║█████╗     ██║   ██████╔╝██║   ██║██║   ██║
    ██║╚██╔╝██║██╔══╝     ██║   ██╔══██╗██║   ██║╚██╗ ██╔╝
    ██║ ╚═╝ ██║███████╗   ██║   ██║  ██║╚██████╔╝ ╚████╔╝
    ╚═╝     ╚═╝╚══════╝   ╚═╝   ╚═╝  ╚═╝ ╚═════╝   ╚═══╝
*/

// The game: sky, hills, platforms and a bull (A/D or arrows walk, Space hops),
// loaded from scenes/level.json: ECS entities that the Hierarchy lists and the
// Inspector edits, with the systems and draw systems the file names (the same
// data the runtime runs). Play (F5) runs the systems, Stop puts the level back.
//
//   ./build/all/playground                    SDL3
//   ./build/bgfx/playground --backend=bgfx   bgfx (the bgfx preset)

#include "GameView/GameView.hpp"
#include "Playground.hpp"

#include "Engine/Input/Input.hpp"
#include "Engine/Rendering/RenderService.hpp"
#include "Engine/Scenes/DataScene.hpp"
#include "Engine/Services/Services.hpp"

#include "Platform/Sdl/BasePath.hpp"
#include "Renderer/RendererFactory/RendererFactory.hpp"

#include "core/Editor/Editor.hpp"
#include "core/GuiContext/GuiContext.hpp"
#include "core/GuiContext/UiBackendOption.hpp"
#include "core/Logger/Logger.hpp"

#include "ECS/ECS.hpp"

#include <cstdio>
#include <exception>
#include <memory>
#include <string>

namespace {


void printUsage(const char *program)
{
    std::printf("Usage: %s [--backend=sdl|bgfx]\n\n"
                "Opens the editor on the playground game.\n\n"
                "%s"
                "  --help, -h       Show this help\n",
        program, UiBackendOptionHelp);
}

} // namespace

int main(int argc, char **argv)
{
    UiBackend uiBackend = UiBackend::Sdl;
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        if (const auto chosen = parseUiBackendOption(arg)) {
            uiBackend = *chosen;
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else {
            std::fprintf(stderr, "Unknown option: %s\n\n", arg.c_str());
            printUsage(argv[0]);
            return 2;
        }
    }
    // The game draws with what draws the UI.
    const gfx::Backend backend = uiBackend == UiBackend::Bgfx ? gfx::Backend::Bgfx : gfx::Backend::Sdl3Cpu;
    if (!isUiBackendBuilt(uiBackend)) {
        std::fprintf(stderr, "The bgfx backend is not built (ENGINE_RENDERER_BGFX=OFF): use --backend=sdl\n");
        return 1;
    }
    const bool bgfx = backend == gfx::Backend::Bgfx;

    Logger &logger = Logger::instance();
    logger.captureSdlLogs();
    if (!logger.setLogFile("logs/playground.log"))
        logger.warning("Playground", "Cannot write logs/playground.log; logging to the terminal only");

    try {
        // Declaration order is the lifetime: everything holding a texture dies before the renderer, and it before the window.
        GuiContext gui("MetroV Playground", 1600, 900, uiBackend);
        // The game draws with what draws the UI: into a texture of the editor's SDL_Renderer, or on its bgfx context.
        const std::unique_ptr<gfx::IOffscreenRenderer> renderer = bgfx
            ? gfx::makeOffscreenRenderer(*gui.getBgfxContext(), 1280, 720)
            : gfx::makeOffscreenRenderer(backend, gui.getSdlRenderer(), 1280, 720);
        if (renderer == nullptr) {
            logger.error("Playground", "Cannot create the offscreen renderer");
            return 1;
        }

        // The textures and the font of the game, on the renderer: dies before it.
        metrov::RenderService render(*renderer, tools::pathNextToExecutable("assets/"));
        if (!playground::setUpRendering(render))
            logger.warning("Playground", "No font: the HUD has no text");

        // The engine's Input service, filled by the GameView: outlives the level that reads it.
        metrov::Input input;

        // The level, its systems and its draw systems come from the file; onEnter() creates the latter two.
        const std::string levelFile = tools::pathNextToExecutable("scenes/level.json");
        const std::unique_ptr<metrov::DataScene> level = metrov::DataScene::fromFile(levelFile, "level");
        if (level == nullptr) {
            logger.error("Playground", "Cannot load " + levelFile + " (see the errors above)");
            return 1;
        }
        level->registry().setResource<metrov::ServiceRef<metrov::Input>>(&input);
        level->onEnter();
        if (!level->loadReport().ok() || !level->loadReport().warnings.empty())
            logger.warning("Playground", "The level loaded with errors or warnings (see above)");

        Editor editor(gui, level->registry(), level->systems());
        GameView view(level->registry(), *renderer, render, level->drawPass(), input, [&editor] { return editor.playState(); });
        editor.setViewportRenderer([&view](ImDrawList *drawList, ImVec2 min, ImVec2 max) { return view(drawList, min, max); });
        logger.info("Playground", std::string("Rendering through ") + renderer->backendName());
        editor.run();
    } catch (const std::exception &e) {
        logger.error("Fatal", e.what());
        return 1;
    }
    return 0;
}
