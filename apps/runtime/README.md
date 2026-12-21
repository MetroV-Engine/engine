# Runtime

The program that runs a game without the editor. It names no game: it runs
the game a project names, among the games linked into it (the
`GameCatalog`, see [src/Engine/Game](../../src/Engine/Game/README.md)), chosen in its `CMakeLists.txt`.
Later it will load games from shared libraries instead.

```sh
cmake --preset all
cmake --build --preset all --target runtime
./build/all/runtime apps/playground                     # a game folder: a window
./build/all/runtime apps/sokoban/project.json              # its project file: the terminal
./build/all/runtime apps/playground/scenes/level.json   # one scene file, no game installed
```

```
runtime <game folder | project.json | scene file> [--fps N] [--backend=bgfx|sdl] [--size WxH]

  --fps N              Frames per second (default 60, 0: as fast as possible)
  --backend=bgfx|sdl   What draws in the window (default bgfx; sdl when bgfx cannot start)
  --size WxH           Size of the window, in pixels (default 1280x720)
  --help, -h           Show this help
```

- **A game folder** holds a `project.json` (format in
  [src/Engine/Game](../../src/Engine/Game/README.md#project-file-projectjson)): the game's name (the window's title),
  the game to install (`"game"`), its scenes by id and its start scene, its
  assets folder. The runtime installs that game only, registers every scene
  under its id (so a system can ask for `"level2"` with `SceneRequests`) and
  pushes the start scene. A project whose `"game"` is not linked into this
  runtime stops at once, listing the games it has.
- **A scene file alone** is pushed with no game installed: its systems run,
  but no game adds its services (the Sokoban then has no terminal, the
  playground no font). Useful to try a scene; a game runs from its folder.
- **A window only for a scene that draws.** The start scene (or the scene
  file) decides: one that lists
  `"drawSystems"` gets a window, a renderer drawing in it and a
  `RenderService`; the others (the Sokoban, drawn in its terminal) run without
  one. `--backend` and `--size` only apply to a window.
- **bgfx** draws by default. `--backend=sdl` draws with SDL3 instead, for a
  machine where bgfx cannot start. A build with `-DENGINE_RENDERER_BGFX=OFF`
  has no bgfx: `--backend=bgfx` then stops with an error.
- **Input.** In a window, the platform sends the keyboard and the mouse to
  the engine, which the game reads through its `Input` service: in the
  playground, A / D or the arrows walk the bull, Space makes it hop.
- **Quitting.** Closing the window or Ctrl+C (the platform sends a
  `WindowCloseRequested`), or the game sending an `AppExit` event; the run
  also ends when no scene is left.
- **Assets.** A project's textures and fonts are read from its assets
  folder (`"assets"`, by default the `assets` folder next to
  `project.json`). A scene file alone reads them from `assets/` next to the
  runtime, where the build copies the folder of every game linked in (the
  `METROV_ASSETS_DIR` property of its target).
- **Exit code.** 0 after a normal run; 1 when the project or the scene file
  cannot be loaded, the project's game is not in the runtime or fails to
  install, or the window or renderer cannot be created; 2 for an invalid
  command line.

| File | Content |
| --- | --- |
| `main.cpp` | Reads the options, loads the project (or the scene file) and the start scene, opens the window if it draws, installs the project's game, registers its scenes, runs the engine |
| `Options.hpp/.cpp` | The command line (`parseOptions`, `usage`) |
Options form the `runtime_host` library, tested in `tests/Runtime`. The window
(`metrov::SdlPlatform`, the engine's `IPlatform` with SDL3) and the base path
come from the SDL3 platform layer, `src/Platform/Sdl` (`engine_platform_sdl`):
the runtime itself contains no SDL code.
