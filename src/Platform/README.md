# Platform

The layers that connect the engine to an operating system and its devices.
The engine (`src/Engine`) only talks to interfaces: `gfx::IRenderer`,
`IPlatform`, and services. A platform layer implements them for a host that
runs the engine in a window, so that the engine itself never calls or links
SDL3.

| Folder | Target | Content |
| --- | --- | --- |
| `Sdl/` | `engine_platform_sdl` | `SdlPlatform`: a resizable SDL3 window as the engine's `IPlatform`: sends `WindowCloseRequested` and `WindowResized` into the engine's event queues. `BasePath`: `tools::pathNextToExecutable`, where the build copies the assets |

## Where SDL3 is used

| Who | For what | What the engine sees |
| --- | --- | --- |
| The renderer's backends (`engine_render_backends`) | drawing (SDL3 renderer, bgfx on an SDL window) | `gfx::IRenderer` |
| This platform layer (`engine_platform_sdl`) | the window and its events; next, the keyboard and mouse (#124) and the sound (#142) | `IPlatform`, event queues, services |
| The editor (`engine_editor`) | its own window and ImGui | nothing: it gives the engine an offscreen renderer |

`engine_platform_sdl` links `engine_core` and `engine_render_backends` (a host
creates the renderer that draws in the window). A program that needs no
window (a test, a terminal game) simply does not link it.

```cpp
#include "Platform/Sdl/SdlPlatform.hpp"

std::unique_ptr<metrov::SdlPlatform> platform = metrov::SdlPlatform::create("My game", 1280, 720);
const metrov::PixelSize size = platform->pixelSize();
auto renderer = gfx::makeRenderer(gfx::Backend::Sdl3Cpu, platform->window(), size.width, size.height);
metrov::Engine engine;                 // after the platform and the renderer: destroyed before them
engine.init();
engine.addService<metrov::RenderService>(*renderer, tools::pathNextToExecutable("assets/")).resize(size.width, size.height);
engine.setPlatform(platform.get());    // run() polls it once per frame
```

Tests: `tests/Platform` (`tests_platform`), headless on SDL's `dummy` video driver.
