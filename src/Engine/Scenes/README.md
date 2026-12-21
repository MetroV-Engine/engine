# Scenes

A scene is a world: its own `ECS::Registry`, `SystemManager` and `DrawPass`.
The scenes form a stack (`engine.scenes()`); the top one is active. By
default a scene is a `DataScene`: entities and systems read from a scene file.

## The stack

```cpp
engine.scenes().registry().add("menu", [] { return std::make_unique<MenuScene>(); });
engine.scenes().push("menu");      // false (nothing pushed) when the id cannot be created
engine.scenes().replace("level");  // pop the top, push "level"
engine.scenes().pop();
```

The top scene always runs and is drawn. Each scene says what it lets through
to the scene below it; it goes down the stack, each scene deciding in turn.

| `Scene` flags | The scene below... | Example |
| --- | --- | --- |
| none (default) | is frozen and hidden | a new level, a full-screen menu |
| `letsDrawThrough` | is drawn, but frozen | a pause menu over the level |
| `letsUpdateThrough` + `letsDrawThrough` | keeps running and is drawn | a HUD over the level |

- **Update: top first.** A HUD sees the input before the level and can
  `input.consume(MouseButton::Left)` a click on its buttons.
- **Draw: bottom first.** The overlay is drawn over the level.
- `onPause()` / `onResume()` mean "no longer / again on top", whatever the
  flags. Other hooks: `onEnter()`, `onExit()`.
- A `DataScene` reads both flags from its file (`"letsDrawThrough": true`,
  absent: false) and `save()` writes them back.

## Changing scene from a system: `SceneRequests`

A system cannot change the stack on the spot (popping its own scene would
destroy the running system). It writes requests into the `SceneRequests`
service (added by `init()`); `step()` applies them after the update, in order.

```cpp
auto& requests = getService<SceneRequests>(registry);
requests.push("pause");          // a menu over the game
requests.pop();                  // close it
requests.replaceWith("level2");  // pop the current scene, push level2
requests.popAll();               // empty stack: run() ends after this frame
```

- An id that cannot be created (unknown, a file that does not load) changes
  nothing (`replaceWith` pops nothing). It is printed on `std::cerr` and sent
  as a `SceneRequestFailed { request }` event, which a menu can read.
- A request made while requests are applied (in a scene's `onEnter()`) waits
  for the next `step()`. `requests.cancel()` drops the pending ones;
  `shutdown()` does too.
- A host (the editor, a test) changes the stack directly through
  `engine.scenes()`, between two frames.
- Example: `apps/playground/Systems/PauseSystems` (Esc pushes `pause`, Esc
  pops it, R does `popAll()` then `push("level")`).

## Scenes made of data: `DataScene`

A `DataScene` is built from a scene file ([format](../Serialization/README.md)):
its entities **and** its systems are data. The code only defines which
systems exist (`E_SYSTEM`, `E_DRAW_SYSTEM`).

```cpp
addDataScene(engine.scenes().registry(), "level1", "levels/level1.json");
engine.scenes().push("level1");

// optional: systems of the code (setup, run after the file's), and a report handler
addDataScene(registry, "level2", "levels/level2.json",
    [](DataScene& scene) { scene.systems().addSystem<DebugOverlaySystem>(scene.registry()); },
    [](const std::string& id, const serial::Report& report) { if (!report.ok()) markBroken(id); });
```

A game run from a project does not call this itself: `registerScenes()`
registers every scene of `project.json` ([Game](../Game/README.md)).

How it is built:

1. **On every `push(id)`** the file is read (`DataScene::fromFile`) and the
   entities are loaded. A file that cannot be loaded gives no scene:
   `push(id)` returns `false`. Popping then pushing again re-reads the file.
2. **In `onEnter()`** (after the engine injected its services): the file's
   systems are created in order, then the draw pass (`"drawSystems"`), then
   the setup runs. A system's `init()` sees the entities and the services.

Rules:

- **Tolerant.** An unknown system is a warning, skipped. A system whose
  constructor or `init()` throws, or a setup that throws, is an error; the
  other systems are still created. No exception leaves `onEnter()`.
- **Reports.** Errors and warnings are printed as
  `[scene <name>] error|warning: ...` and kept in `scene.loadReport()`. The
  `onReport` handler is called once per `push(id)`, even when all went well:
  at the end of `onEnter()`, or right away when the load fails.
- **Saving.** `scene.save(file)` writes the entities (giving a `Uuid` to
  those without one, so two saves write the same ids), the flags, and the
  systems and draw systems that came from the data (`scene.info()`), not
  those the code added (they are added again on every load).
- **Editing.** `setSystems(list)` / `setDrawSystems(list)` replace the
  systems of the data (what `save()` writes). Before `onEnter()` they change
  what is created; after, the running systems stay. Empty names are skipped
  with a warning (in the `Report*` given, not `loadReport()`); unknown names
  are kept.
- `DataScene::fromText(text)` builds a scene from text in memory: the
  editor's Play uses it, so no file is written.

## Which kind of scene to write

**By default: a `DataScene` plus systems.** Logic in systems, content in the
scene file made in the editor. Generated content fits too: a generator
system creates the entities in its `init()` and keeps its state (seed...) in
a component, so the scene saves and reloads like any other.

Write a `Scene` subclass in C++ only when a system cannot do the job:

- reacting to `onPause` / `onResume` / `onExit` (systems are not told yet);
- changing how the scene runs (override `update(dt)`: fixed step, slow motion);
- scenes that are not game content: loading screen, debug tools, tests.

A C++ scene has no file: the editor can run it but not edit it. To turn one
into data, save its world once with `serial::saveFile`, passing
`serial::SceneInfo{scene.systems().names(), scene.drawPass().names()}`.

## Files

| File | Content |
| --- | --- |
| `Scene.hpp` | `Scene`: registry, systems, draw pass, hooks, `update(dt)`, `draw(render)`, the two flags |
| `SceneManager.hpp/.cpp` | The stack: `push`, `pop`, `replace` (by scene or by id), `clear`, `update`, `draw`, `registry()` |
| `SceneRegistry.hpp/.cpp` | Id -> scene factory: `add`, `remove`, `has`, `create` |
| `SceneRequests.hpp` | `SceneRequests` (`push`, `pop`, `replaceWith`, `popAll`, `cancel`) and the `SceneRequestFailed` event |
| `DataScene.hpp/.cpp` | `DataScene` and `addDataScene` |
