# Engine

The runtime library of a game (`engine_core`): the main loop, the scene
stack, the events, the input and the drawing of the scenes. It contains no
editor, no ImGui, no SDL3 and no bgfx: it only talks to interfaces
(`gfx::IRenderer`, `IPlatform`, services) that its host implements. The hosts
are the runtime (`apps/runtime`, with the SDL3 layer `src/Platform/Sdl`), the
editor and the tests.

Everything is in the namespace `metrov` (serialization: `metrov::serial`).
Includes are written from `src/`: `#include "Engine/Engine.hpp"`. New `.cpp`
files are picked up by CMake.

## Pages

| Page | Read it for |
| --- | --- |
| [Scenes/](Scenes/README.md) | The scene stack, overlays, changing scene from a system (`SceneRequests`), scenes made of data (`DataScene`) |
| [Events/](Events/README.md) | `Events<T>` / `EventReader<T>`, the engine's events (`AppExit`, window close, resize), the window (`IPlatform`) |
| [Input/](Input/README.md) | `Input`: keys and mouse of the frame, `Key`, `consume` |
| [Rendering/](Rendering/README.md) | `RenderService`, draw systems (`IDrawSystem`, `E_DRAW_SYSTEM`), `DrawPass`, the camera |
| [Components/](Components/README.md) | The built-in components: `Transform`, `Sprite`, `Camera`, shapes, `Text`, `Name`, `Uuid` |
| [Game/](Game/README.md) | `E_GAME`, the `GameCatalog`, the project file `project.json` |
| [Serialization/](Serialization/README.md) | The scene file format, saving and loading a world |

The ECS itself (components, systems, `E_SYSTEM`) is in
[src/ECS](../ECS/README.md), reflection (`E_REFLECT`) in
[src/ECS/Reflection](../ECS/Reflection/README.md).

## The `Engine` and its frame

`Engine` (`Engine.hpp`) owns the services and the scene stack.

| Call | Does |
| --- | --- |
| `init()` | Adds the engine's event queues and the `Input` and `SceneRequests` services. Needed before `step()` / `run()` |
| `run()` | The main loop, until `stop()`, an `AppExit`, a window close or an empty stack; then exits the scenes |
| `step(dt)` / `render()` | One frame, for a host with its own loop (the editor) |
| `addService<T>(args...)` / `services()` | Services: objects owned by the engine, shared by every scene |
| `addEvents<T>()` / `events<T>()` | An event queue (a service, aged every frame) |
| `scenes()` | The `SceneManager` |
| `setPlatform(&platform)` | The host's window (borrowed): polled by `run()` |
| `setTargetFrameRate(fps)` / `setMaxFrameTime(s)` | Pace of `run()`: 60 fps and 0.25 s by default; 0 means no limit / no cap |
| `setQuitOnWindowClose(bool)` | Whether a window close ends `run()` (true by default) |
| `shutdown()` | Destroys the scenes, then the services |

```
run(), each frame
 ├─ platform.pollEvents()        window, keyboard, mouse -> event queues
 │    WindowCloseRequested: stop before this frame;  WindowResized: RenderService::resize()
 ├─ step(dt)
 │    1. Input      fold the new KeyInput / MouseButtonInput / MouseMoved
 │    2. update     scenes from the top down (through letsUpdateThrough)
 │    3. requests   apply the SceneRequests, in order
 │    4. events     age every queue (an event lives 2 frames)
 ├─ render()        beginFrame, scenes drawn from the bottom up (through letsDrawThrough), endFrame
 ├─ AppExit sent?   stop after this frame
 └─ sleep until the next frame (target frame rate); dt = real time, capped by maxFrameTime
```

- `step()` never polls, sleeps nor draws; `render()` never updates. A host
  with its own loop calls `step(dt)` then `render()` and reads the queues
  itself.
- **Pace.** With a target of 0, `run()` runs as fast as it can (a core stays
  busy). A late frame is not caught up. One rate for everything for now; a
  fixed simulation step may come later beside it.
- A service reaches a system through its registry:
  `getService<T>(registry)`, `hasService<T>(registry)`. Services are
  injected into every scene, including scenes pushed later.
- Without a `RenderService` (or without a scene), `render()` draws nothing:
  the game runs headless (the Sokoban, in a terminal).

## Write a game in 5 steps

The [playground](../../apps/playground) is the living example: a level and a
pause overlay (`scenes/`), components, systems, an event (`Events/Jumped.hpp`)
and `E_GAME` (`Playground.hpp`). The [Sokoban](../../apps/sokoban/README.md)
is the same without a window.

1. **A component**: plain data, reflected so scene files can name it.

   ```cpp
   namespace mygame { struct Health { int current = 100; int max = 100; }; }
   E_REFLECT(mygame::Health)
       E_FIELD(current, int)
       E_FIELD(max, int)
   E_END
   ```

2. **A system**: the logic, registered by name (`name()` must equal the name
   given to `E_SYSTEM`).

   ```cpp
   namespace mygame {
       class RegenSystem : public ECS::ISystem {
           public:
               void update(ECS::Registry& world, double dt) override {
                   for (auto [entity, health] : world.view<Health>()) { /* ... */ }
               }
               const std::string name() const override { return "mygame::RegenSystem"; }
       };
   }
   E_SYSTEM(mygame::RegenSystem)
   ```

3. **A scene file** (`scenes/level.json`): entities, systems and draw
   systems, usually made in the editor. Format:
   [Serialization](Serialization/README.md).

   ```json
   { "format": "metrov.world", "version": 1,
     "systems": ["mygame::RegenSystem"],
     "drawSystems": ["metrov::CameraDraw", "metrov::WorldDraw"],
     "entities": [] }
   ```

4. **A project file** (`project.json`): the game's name, its code, its
   scenes. Format: [Game](Game/README.md#project-file-projectjson).

   ```json
   { "format": "metrov.project", "version": 1, "name": "My game",
     "game": "mygame", "startScene": "level",
     "scenes": { "level": "scenes/level.json" } }
   ```

5. **Register the game and run it.** One header includes the components and
   systems and registers an install function; compile it in an `OBJECT`
   library and add that target to the list in `apps/runtime/CMakeLists.txt`.

   ```cpp
   namespace mygame { inline void install(metrov::Engine& engine) { /* services, addEvents<T>() */ } }
   E_GAME(mygame, mygame::install)
   ```

   ```sh
   ./build/all/runtime path/to/mygame      # see apps/runtime/README.md
   ```

## Build

```sh
cmake --preset all
cmake --build --preset all --target engine_core
```
