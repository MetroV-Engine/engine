# Engine

The runtime library of a game (`engine_core`): the main loop, the scenes, and
how they are drawn through the renderer's interface (`engine_render`). No
editor, no ImGui, no window, and no SDL3 or bgfx: the engine only talks to
interfaces (`gfx::IRenderer`, `IPlatform`, services), and does not link SDL3.
Whoever runs it (the host: the runtime through the SDL3 platform layer
`src/Platform/Sdl`, the editor, a test) implements them. The editor
(`engine_editor`) and the executables link it.

Everything here is in the namespace `metrov` (the serialization in
`metrov::serial`); the examples below leave the prefix out, as a game file
with `using namespace metrov;` would. The names of the engine's reflected
types are keys of the scene files: `"metrov::Name"`, `"metrov::Uuid"`.

| File | Content |
| --- | --- |
| `Engine.hpp/.cpp` | `Engine`: `init()`, `step(dt)` (one frame, for a host with its own loop such as the editor), `render()` (draws the scenes that show), `run()` (polls the platform, then calls `step` then `render`, until `stop()`, an `AppExit`, a window close or no scene is left), `setPlatform(platform)`, `setQuitOnWindowClose(bool)`, `addEvents<T>()` / `events<T>()`, `setTargetFrameRate(fps)` / `setMaxFrameTime(s)` (the pace of `run()`), `shutdown()`, `scenes()`, `services()` / `addService<T>()` |
| `Scenes/Scene.hpp` | `Scene`: a world (its own `ECS::Registry`, `SystemManager` and `DrawPass`) with `onEnter` / `onExit` / `onPause` / `onResume` hooks and `draw()` |
| `Scenes/DataScene.hpp/.cpp` | `DataScene`: a scene built from a scene file (see below). `addDataScene(registry, id, file, setup)` registers one under an identifier |
| `Scenes/SceneManager.hpp/.cpp` | `SceneManager`: a stack of scenes, the top one is active; overlays let the update or the drawing through to the scenes below. `push(id)` / `replace(id)` build a scene from its identifier |
| `Project/Project.hpp/.cpp` | `Project`: a game folder's `project.json` (name, game, scenes by id, start scene, assets); `loadProject`, `parseProject`, `isProjectPath`, `registerScenes` |
| `Scenes/SceneRequests.hpp` | `SceneRequests`: the service through which a system changes the stack (`push`, `pop`, `replaceWith`, `popAll`), applied by `step()`; `SceneRequestFailed` event |
| `Scenes/SceneRegistry.hpp/.cpp` | `SceneRegistry`: identifier -> scene factory (`add`, `remove`, `has`, `create`) |
| `Game/GameCatalog.hpp` | `GameCatalog` and `E_GAME`: the games in the program, and how each one prepares the Engine (see below) |
| `Events/Events.hpp` | `Events<T>` (a queue of events of type T, kept two frames), `EventReader<T>` (reads each event once), `EventRange<T>` (see below) |
| `Input/Keys.hpp` | `Key` and `MouseButton`: the keys the engine knows, with no SDL type (see below) |
| `Input/InputEvents.hpp` | The raw input events: `KeyInput`, `MouseButtonInput`, `MouseMoved` |
| `Input/Input.hpp/.cpp` | `Input`: the keyboard and mouse of the frame (held, pressed, released, mouse position, `consume`), a service of every initialized Engine (see below) |
| `Events/EngineEvents.hpp` | The engine's events: `AppExit`, `WindowCloseRequested`, `WindowResized` (see below) |
| `Platform/IPlatform.hpp` | `IPlatform`: the host's window, which sends its events into the engine's queues; polled by `run()` (see below) |
| `Services/Services.hpp` | `Services`: objects owned by the Engine (asset cache, audio...), injected into every scene as `ServiceRef<T>`; read with `getService<T>(registry)` |
| `Rendering/RenderService.hpp/.cpp` | `RenderService`: the host's `gfx::IRenderer` (referenced, never owned), the texture cache, the default font, the viewport size and the clear colour (see below) |
| `Rendering/TextureCache.hpp/.cpp` | `TextureCache`: textures by asset name, loaded on first use |
| `Rendering/IDrawSystem.hpp` | `IDrawSystem`: draws part of a world (`draw(registry, render)`, `name()`) |
| `Rendering/DrawSystemCatalog.hpp` | `DrawSystemCatalog` and `E_DRAW_SYSTEM`: the draw systems that can be created by name |
| `Rendering/DrawPass.hpp/.cpp` | `DrawPass`: draw systems created by name, called in order on a registry |
| `Components/Name.hpp` | `Name`: optional display name of an entity, as a component; `spawnEntity(registry, name)` and `displayName(registry, entity)` (its Name, or "Entity <index>"). Not part of the ECS: a name is for people, not for the ECS |
| `Components/Transform.hpp`, `Sprite.hpp`, `Camera.hpp`, `Shapes.hpp`, `Text.hpp` | The engine's 2D components, shared by every game (see "2D components" below) |
| `Components/Graphics2D.hpp` | `DrawLayer`, `toGfxLayer` / `toGfxSpace`, and the reflection of `gfx::Vec2` and `gfx::Color` (bytes, 0 to 255) |
| `Components/Components2D.hpp` | Includes them all with their draw systems; included by `DataScene.cpp`, so a scene file finds them by name |
| `Rendering/DrawSystems/CameraDraw.hpp/.cpp`, `WorldDraw.hpp/.cpp` | `metrov::CameraDraw` (`findCamera`) and `metrov::WorldDraw`: draw the 2D components |
| `Components/Uuid.hpp` | `Uuid`: persistent identity of an entity, and its reflection (in the header, so that including it registers the type) |
| `Serialization/` | Saves and loads a world or a reflected value as text: see [Serialization/README.md](Serialization/README.md) |

New `.cpp` files are picked up by CMake automatically. Includes are written
from `src/`: `#include "Engine/Engine.hpp"`.

```sh
cmake --preset all
cmake --build --preset all --target engine_core
```

```cpp
Engine engine;
engine.init();
engine.addService<AssetCache>();                       // outlives the scenes
engine.scenes().registry().add("menu", [] { return std::make_unique<MenuScene>(); });
engine.scenes().push("menu");
engine.run();                                          // or engine.step(dt) from your own loop
// in a system: auto& cache = getService<AssetCache>(registry);
```

## Rendering

The engine draws its scenes through a `gfx::IRenderer` (`src/Renderer`), but
**never creates one**, nor a window, nor an SDL or bgfx context: the host
(the runtime, a test, the editor) creates them and gives the renderer to a
`RenderService`. bgfx is one per process, and the editor already owns it.

```cpp
auto renderer = gfx::makeRenderer(gfx::Backend::Null, nullptr, 1280, 720);   // the host creates it
Engine engine;                                   // after the renderer: destroyed before it
engine.init();
RenderService& render = engine.addService<RenderService>(*renderer, "assets/");
render.resize(1280, 720);                        // the viewport the draw systems read
render.loadFont("DejaVuSans.ttf", 24.0f);        // optional: font() is null without it
engine.scenes().push("level1");
engine.step(dt);                                 // update
engine.render();                                 // draw the scenes that show
```

- **Who owns what.** The host owns the renderer (and the window behind it).
  The `RenderService` references it, and owns the textures
  (`textures().get("bull.png")`, loaded once, a missing file logged once) and
  the font, created on that renderer: **it must be destroyed before the
  renderer**. `Engine::shutdown()` and the Engine's destructor destroy the
  services after the scenes; create the renderer before the Engine, or call
  `shutdown()` before destroying the renderer.
- **The frame.** `render()` calls `beginFrame(clearColor())`, the `draw()` of
  the scenes that show (the top one, over the scenes it lets the drawing
  through to: see [Scene stack](#scene-stack-overlays-and-scene-changes)), then
  `endFrame()`. `run()` calls it after `step(dt)` every frame; `step()` never
  draws, so a host with its own loop calls `step(dt)` then `render()`.
  Without a `RenderService` or without a scene, `render()` does nothing: a
  headless game keeps working.
- **Draw systems.** A scene is drawn by its `DrawPass`: `IDrawSystem`s,
  called in order. They are not `ECS::ISystem`s (the ECS does not know the
  renderer), and are registered by name like systems:

```cpp
namespace mygame {
    class SpriteDraw : public IDrawSystem {
        public:
            void draw(ECS::Registry& world, RenderService& render) override {
                for (auto [entity, transform, sprite] : world.view<Transform, Sprite>())
                    render.renderer().drawSprite({render.textures().get(sprite.sheet), {}, toRect(transform)});
            }
            std::string name() const override { return "mygame::SpriteDraw"; }
    };
}
E_DRAW_SYSTEM(mygame::SpriteDraw)   // registered name == name()
```

- A scene file lists them in `"drawSystems"`, next to `"systems"`; a
  `DataScene` builds its pass from it in `onEnter()` (unknown names: a
  warning, skipped). A C++ scene adds them with `scene.drawPass().add(...)`.
- **Drawing never changes the world**: a draw system reads components and
  calls the renderer; game logic stays in the update systems.
- **Without an Engine.** A `DrawPass` draws any registry: the editor draws
  its edited document this way while stopped.

```cpp
DrawPass pass({"mygame::BackgroundDraw", "mygame::SpriteDraw"});
renderer->beginFrame(render.clearColor());
pass.draw(registry, render);
renderer->endFrame();
```

- **Camera.** The draw systems set it (`renderer().setCamera(...)`, from a
  camera entity for example). The camera set last before `endFrame()` applies
  to the frame, so a host may call `setCamera()` again after the pass to
  override it (the editor's free camera).

## 2D components: `Transform`, `Sprite`, `Camera`, shapes, `Text`

Every game uses the same basic components, so a game made of them shows
with no draw code of its own, and the editor's tools can move any game's
objects. They are reflected: a scene file names them `"metrov::Transform"`...

| Component | Fields |
| --- | --- |
| `Transform` | `position` (world units, y down), `rotation` (radians, clockwise), `scale` ({1, 1}) |
| `Sprite` | `texture` (asset), `frame`, `frameSize` ({0, 0}: the whole texture), `size` ({0, 0}: the frame's size in pixels), `anchor` (fraction of the image put on the position), `flipX`, `tint`, `layer`, `screenSpace` |
| `Camera` | `zoom`; its Transform's position is the centre of the screen |
| `RectShape` | `size` (top-left corner on the position), `color`, `layer`, `screenSpace` |
| `CircleShape` | `radius` (centred), `color`, `layer`, `screenSpace` |
| `PolygonShape` | `points` (relative to the position), `color`, `layer`, `screenSpace` |
| `Text` | `text`, `color`, `layer`, `screenSpace`; drawn with the `RenderService`'s font |

```json
"drawSystems": ["metrov::CameraDraw", "metrov::WorldDraw"],
"entities": [{ "id": "...", "components": {
    "metrov::Transform": { "position": { "x": 120, "y": 600 } },
    "metrov::Sprite": { "texture": "hero.png", "frameSize": { "x": 64, "y": 64 }, "anchor": { "x": 0.5, "y": 1 } }
}}]
```

- **Drawing.** `metrov::CameraDraw` sets the camera of the first entity with
  a `Camera` and a `Transform`. `metrov::WorldDraw` draws every entity that
  has a `Transform` and one of the others, layer by layer (`Background`,
  `Game`, `Foreground`) and within a layer: circles, polygons, rectangles,
  sprites, texts.
- **Scale and rotation.** The scale multiplies a sprite's and a shape's
  size, a circle's radius (by the larger scale) and a polygon's points. The
  rotation turns a sprite about its centre, a rectangle and a polygon about
  the position; a circle and a text do not turn, a text is not scaled.
- **Sprite sheets.** Frame n is at column n % columns, row n / columns,
  where columns is how many frames fit across the texture.
- **Colors** are bytes, 0 to 255 (`{"r": 255, "g": 128, "b": 0, "a": 255}`);
  a value above 255 is refused when a file is read. The `DrawLayer` is
  written as a number: 0, 1, 2.
- **Nothing is drawn** for a sprite whose texture cannot be loaded, a shape
  of zero size, a polygon of fewer than 3 points, a text without a font or
  an empty one.
- A game keeps its own components for what is its own (the playground's
  sky and sun, the Sokoban's `Player` and `Box`), and adds draw systems
  before or after `metrov::WorldDraw` in its scene file.

## Events

Systems talk to each other, and the host talks to the game, through typed
queues of events. An event is plain data (a struct, copied into its queue):
it carries no function, and the systems that read it decide what to do.

```cpp
struct PlayerDied { ECS::Entity player; int score = 0; };

// once, in the game's install():
engine.addEvents<PlayerDied>();   // an Events<PlayerDied> service, aged by the engine

// a system that sends:
getService<Events<PlayerDied>>(registry).send({player, 120});

// a system that reads: it keeps its own reader
EventReader<PlayerDied> _died;
for (const PlayerDied& e : _died.read(getService<Events<PlayerDied>>(registry)))
    ...
```

Every queue is a service: it is shared by all the scenes, the host and the
platform. No callback is called: a reader pulls the events when its system
runs, so the order of the frame stays the order of the systems.

**Delivery rules.**

- An event is kept for the frame it is sent in and the next one: the engine
  ages every queue at the end of each `step()` (`Events<T>::update()`).
  An event sent between two frames (by the host or the platform) counts as
  sent in the next frame.
- A reader never gets the same event twice. Readers are independent: an
  event read by one system is still there for the others.
- A system that runs before the sender in the frame gets the event in the
  next frame. Nothing is lost as long as the reader runs at least every
  other frame.
- A reader that did not read during the previous frame (a new one, or one
  whose scene was paused or just pushed) only reads the events of the
  current frame, the ones sent since the last ageing. What happened while it
  slept is not for it: the Escape that closed a pause menu does not reopen
  it in the game below, the click on "Play" does not reach the level it
  pushed. A host that reads after `step()` calls `reader.skip(queue)` when it
  creates its reader, or its first read only gets the current frame.
- `addEvents<T>()` keeps a queue already there (even one added with
  `addService`) and ages it from then on. `events<T>()` returns it, and
  throws when it was never added. `step()` before `init()` ages nothing.

## The engine's events: `AppExit`, window close, resize

`init()` adds three queues (`Engine/Events/EngineEvents.hpp`):

| Event | Sent by | What `run()` does |
| --- | --- | --- |
| `AppExit` | the game (any system) or the host | ends `run()` after the frame in which it was sent (that frame is drawn), then `shutdown()` exits the scenes |
| `WindowCloseRequested` | the platform (window closed, Ctrl+C) | ends `run()` before that frame's update, unless `setQuitOnWindowClose(false)` |
| `WindowResized { width, height }` | the platform, in pixels | resizes the `RenderService` to the last size of the frame, before the frame is updated (a size of 0, a minimized window, is ignored) |

```cpp
// in a system:
getService<Events<AppExit>>(registry).send({});

// a game that asks "are you sure?" before closing:
engine.setQuitOnWindowClose(false);   // then a system reads WindowCloseRequested and sends AppExit
```

- Events sent before `run()` starts are not taken as a quit nor a resize.
- `step()` never ends anything: a host with its own loop (the editor) reads
  the queues itself. An `AppExit` stays in its queue after `run()`.
- Game systems can read these queues too, for example `WindowResized` to
  lay out a HUD.
- In the Sokoban, Esc sends `AppExit` from a system that reads `Input`.

## Input: `Input` and the raw input events

The raw input events are the one source of the input. A source sends them
in the order they happen: the platform (the runtime's window), the editor's
Viewport, a terminal (the Sokoban). At the start of every `step()` the engine
folds the new ones into the `Input` service; the systems read `Input`.

```
platform / Viewport / terminal ──► Events<KeyInput>, Events<MouseButtonInput>, Events<MouseMoved>
                                          │  start of step(): beginFrame(), then apply() each new event
                                          ▼
                                        Input  ──►  systems: getService<Input>(registry)
```

```cpp
const Input& input = getService<Input>(registry);
if (input.isDown(Key::A) || input.isDown(Key::Left)) ...   // held now
if (input.wasPressed(Key::Space)) ...                       // went down this frame
if (input.wasReleased(MouseButton::Left)) ...               // went up this frame
gfx::Vec2 mouse = input.mousePosition();                    // pixels of the window, origin top left
```

- **Per frame.** `wasPressed` / `wasReleased` hold for the step that folded
  the event, and are forgotten at the next one; a key held stays `isDown`
  across frames. A key tapped within one frame is pressed and released, not
  down. A repeat (a press of a key already down) changes nothing.
- **Keys.** A letter is the key that types it on the user's layout:
  `Key::A` is the key marked A on QWERTY and AZERTY alike, as in the editor
  (ImGui). Other keys (digits, arrows, F1...) are found by their position.
  A game that wants WASD on every layout binds both (W/Z, A/Q). Typed text
  will be its own event when the engine needs it.
- **Consume (optional).** `input.consume(Key::Space)` hides the key from
  every read until it is pressed again: a HUD that takes a click so the game
  does not see it. Nothing is hidden unless a system asks.
- **The raw events can be read too**, with an `EventReader<KeyInput>`, when
  the order of the presses within a frame matters.
- A key event sent during a step (by a system) is folded at the next step.
- `init()` adds the three queues and `Input` (an `Input` added before is
  kept). Without `Input`, `step()` folds nothing; a host without an Engine
  (the editor's Viewport) calls `beginFrame()` and `apply()` itself, and
  `clear()` when it stops listening, so no key stays held.

## Window: `IPlatform`

The engine opens no window: the host does (the runtime, with SDL3) and gives
the engine an `IPlatform`. The engine names no SDL type.

```cpp
class IPlatform {
    public:
        // Sends what happened since the last call into the engine's queues
        // (window, keyboard, mouse); a queue that is missing is skipped.
        virtual void pollEvents(Services& services) = 0;
};
engine.setPlatform(&platform);   // borrowed: the host keeps it alive while run() runs
```

- **When.** `run()` polls the platform once, at the start of every frame,
  before `step(dt)`. `step()` and `render()` never poll: a host with its own
  loop (the editor) reads its own events.
- **Without a platform** (the default), `run()` polls nothing: a headless or
  terminal game ends with `stop()`, an `AppExit` or an empty stack.

## Frame rate

`run()` is the game's main loop. Each frame gets as `dt` the real time since
the previous one.

```cpp
engine.setTargetFrameRate(60);   // the default: run() sleeps until the next frame is due (0: no limit)
engine.setMaxFrameTime(0.25);    // the default: after a long pause, a frame gets at most 0.25 s
```

- 60 frames per second by default. With 0, `run()` runs as fast as it can
  and keeps a core busy. A late frame is not caught up: the schedule starts again.
- Both only apply to `run()`. `step(dt)` never sleeps and passes its `dt` as
  it is: a host with its own loop (the editor) sets its own pace.
- One rate for everything for now. A fixed simulation step (physics at 60 Hz
  while the rendering goes faster) can be added later beside it.

## Scene stack: overlays and scene changes

The scenes are a stack (`engine.scenes()`). The top one always runs and is
always drawn. What happens to the scenes below depends on the scenes above
them, each one saying what it lets through:

| `Scene` flag | The scene below… | Example |
|---|---|---|
| neither (default) | is frozen and hidden | a new level, a full-screen menu |
| `letsDrawThrough` | is drawn under it, but frozen | a pause menu over the level |
| `letsUpdateThrough` + `letsDrawThrough` | keeps running and is drawn | a HUD over the level |

It goes down the stack: below a scene that lets something through, the next
one decides in turn. A `DataScene` reads both flags from its file
(`"letsUpdateThrough": true`, `"letsDrawThrough": true`, absent: false) and
`save()` writes them back.

- **Update order: top first.** `step()` updates the scenes that run from the
  top down, so a HUD sees the input before the level and can
  `input.consume(MouseButton::Left)` a click on one of its buttons.
- **Draw order: bottom first.** `render()` draws them from the bottom up, so
  the overlay is drawn over the level.
- `onPause()` / `onResume()` still mean "no longer / again on top", whatever
  the flags.

**Changing scene from a system.** A system cannot change the stack on the
spot: popping its own scene during its update would destroy the system that
is running. It writes a request into the `SceneRequests` service (added by
`init()`); `step()` applies the requests after the update, in the order they
were made:

```cpp
auto& requests = getService<SceneRequests>(registry);
requests.push("pause");          // a menu over the game
requests.pop();                  // close it
requests.replaceWith("level2");  // the next level: the current one is popped, level2 pushed
requests.popAll();               // no scene left: run() ends after this frame
```

- An id that cannot be created (unknown, a scene file that does not load)
  changes nothing (`replaceWith` pops nothing). It is printed on `std::cerr`
  and sent as a `SceneRequestFailed` event, which a menu can read to say
  "level not found".
- A request made while the requests are applied (in a scene's `onEnter()`)
  is applied at the next `step()`. `requests.cancel()` drops the ones not
  applied yet; `shutdown()` drops them too.
- A host (the editor, a test) changes the stack directly through
  `engine.scenes()`, between two frames.

## Scenes made of data: `DataScene`

A `DataScene` is a scene built from a scene file (the format of
[Serialization/README.md](Serialization/README.md)): its entities **and** its
systems are data, made in the editor. The code only defines which systems
exist (`E_SYSTEM`, see the ECS README).

```json
{ "format": "metrov.world", "version": 1,
  "systems": ["InputSystem", "MovementSystem"],
  "drawSystems": ["mygame::SpriteDraw"],
  "entities": [ ... ] }
```

```cpp
addDataScene(engine.scenes().registry(), "level1", "levels/level1.json");
engine.scenes().push("level1");   // false, nothing pushed, if the file cannot be loaded

// with systems of the code, added after the file's ones:
addDataScene(engine.scenes().registry(), "level2", "levels/level2.json", [](DataScene& scene) {
    scene.systems().addSystem<DebugOverlaySystem>(scene.registry());
});
```

It is built in two steps:

1. **Creation** (`DataScene::fromFile` / `fromText`, called by the factory on
   every `push(id)`): the entities are loaded. A file that cannot be loaded
   gives no scene, so `push(id)` returns `false`.
2. **`onEnter()`**: the file's systems are created in order, then its draw
   pass (`"drawSystems"`), then the optional setup runs. The SceneManager calls it after the Engine injected
   its services, so a system's `init()` sees both the entities and the
   services.

- Reading is tolerant: an unknown system, or one the catalog refuses, is a
  warning and the scene goes on without it; a system whose constructor or
  `init()` throws, or a setup that throws, is an error, and the other
  systems are still created. No exception leaves `onEnter()`, so `push(id)`
  does not throw for them.
- Every error and warning is printed on `std::cerr` as
  `[scene <name>] error|warning: ...` (until the engine has its logger) and
  kept in `scene.loadReport()`.
- Logs are for a human. For the **code** that must act on the result (mark a
  scene as broken in the editor, fail a test, go back to a menu), pass an
  `onReport` handler: it is called once per `push(id)`, with the id and the
  report, at the end of `onEnter()` (load, systems and setup together), or
  right away with the load's errors when `push(id)` fails. It is called even
  when everything went well; an exception it throws is caught.

```cpp
addDataScene(registry, "level1", "levels/level1.json", {}, [](const std::string& id, const serial::Report& report) {
    if (!report.ok()) markBroken(id);
});
```

- `scene.setDrawSystems(list)` does the same for the draw systems
  (`"drawSystems"`).
- `scene.setSystems(list)` replaces the systems of the data: what `save()`
  writes and the next load creates. The editor adds, removes and reorders a
  scene's systems with it. Called before `onEnter()`, it changes which
  systems `onEnter()` creates; after, it does not touch the systems already running;
  empty names are skipped with a warning (in the `Report*` it is given, like
  `save()`, not in `loadReport()`), unknown names are kept.
- Popping then pushing the scene again reads the file again.
- `fromText` builds a scene from text in memory: the editor's Play uses it on
  the text of an open scene (`serial::serialize`), so no file is written.
- `scene.save(file)` writes the scene back: its entities (entities without a
  `Uuid` get one, so saving twice writes the same file) and the systems and
  draw systems of `scene.info()`, the ones that came from the data. Those
  added by the code (setup) are not written: the code adds them again on every load, so writing
  them would create them twice.

### Which kind of scene to write

**By default, a scene is a `DataScene` plus systems.** The logic of the game
lives in systems (registered with `E_SYSTEM`), the content in the scene file,
made in the editor. Even generated content fits: a generator system creates
the entities in its `init()`, and keeps its state (seed...) in a component,
so the scene saves and reloads like any other.

Write a `Scene` subclass in C++ only when a system cannot do the job:

- reacting to the scene's own hooks (`onPause`, `onResume`, `onExit`): a
  system is not told about them yet;
- changing how the scene runs (`update()`: fixed time step, slow motion...);
- scenes that are not game content: loading screen, debug tools, test
  scenes. They are registered and pushed like any other scene:

```cpp
engine.scenes().registry().add("physics-test", [] { return std::make_unique<PhysicsTestScene>(); });
engine.scenes().push("physics-test");
```

A C++ scene has no file: the editor can run it (Play goes through the same
`SceneRegistry`) but not edit its content. To turn one into data, run it once
and save its world with `serial::saveFile`, passing
`serial::SceneInfo{scene.systems().names()}` for its systems.

## Games: `E_GAME` and the `GameCatalog`

A game is the code its scene files need: components (`E_REFLECT`), systems
(`E_SYSTEM`), and an **install function** that prepares the Engine for it
(its services: a terminal, an asset cache...). It registers that function
with `E_GAME`, before `main`:

```cpp
namespace sokoban { inline void install(metrov::Engine& engine) { engine.addService<Terminal>(); } }
E_GAME(sokoban, sokoban::install)
```

A generic program installs the game a project names (see Projects below),
without naming any itself:

```cpp
GameCatalog::instance().install(project.game, engine);   // false: no such game here
GameCatalog::instance().installAll(engine);              // every game, sorted by name (tests, tools)
```

An exception of an install function goes through. This is what makes
`apps/runtime` generic: which games it contains is chosen in CMake only. It does not matter how a game's code gets into the program:

- **linked** into the executable (today, and for a shipped game: one binary).
  The game must be fully linked, since nothing references its registrations:
  an `OBJECT` library (like `apps/sokoban`), `WHOLE_ARCHIVE`, or its sources
  compiled into the executable;
- **loaded** from a shared library by a plugin loader (later): its
  registrations run when the library is loaded, and `install` is the same.

A name taken twice is not an exception (it would happen before `main`): it is
listed in `GameCatalog::instance().errors()` and printed on `std::cerr`.

## Projects: `project.json`

A game folder says what to load and where its files are, in its
`project.json` (`Project/Project.hpp`):

```json
{
  "format": "metrov.project",
  "version": 1,
  "name": "Playground",
  "game": "playground",
  "startScene": "level",
  "scenes": { "level": "scenes/level.json" },
  "assets": "assets"
}
```

| Key | Meaning |
|---|---|
| `name` | shown to the player (the window's title); required |
| `game` | the game's code to install, a `GameCatalog` name (`E_GAME`); absent: data only, nothing installed |
| `scenes` | scene id → scene file, at least one; the ids are what `SceneRequests` and `push(id)` name |
| `startScene` | the id of the scene pushed first; one of `scenes` |
| `assets` | the folder of textures and fonts; absent: the `assets` folder next to `project.json` (which may not exist) |

Paths are relative to the folder of `project.json`.

```cpp
std::optional<Project> project = loadProject("games/mygame");   // the folder, or its project.json
if (!project) return 1;                                         // the errors are printed
GameCatalog::instance().install(project->game, engine);
registerScenes(*project, engine.scenes().registry());           // a DataScene per id
engine.scenes().push(project->startScene);
```

- **Errors** (no project): a file that cannot be read, text that is not
  JSON, a wrong `format` or `version`, a missing or empty `name`, a `game`
  that is not a non-empty string, `scenes` empty or not an object, a scene
  id empty or given twice, a scene file missing, a `startScene` not in
  `scenes`, an `assets` folder given but not found. They are all reported
  at once, printed as `[project <file>] error: ...` and added to the
  `serial::Report` given.
- **Warnings**: a key the format does not know is ignored.
- `parseProject(text, root, report)` checks a text without reading a file
  and prints nothing; `isProjectPath(path)` tells a project (a folder, or a
  file named `project.json`) from a scene file without reading it.
- Whether the `game` is linked into the program is the program's check: the
  runtime stops when it is not (`GameCatalog::has`).

