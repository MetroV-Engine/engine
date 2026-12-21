# Runtime

The program that runs a game without the editor: it loads a scene file and
runs it with the engine. It names no game: it runs every game linked into it
(the `GameCatalog`, see `src/Engine/README.md`), chosen in its
`CMakeLists.txt`. Later it will load games from shared libraries instead.

```sh
cmake --preset all
cmake --build --preset all --target runtime
./build/all/runtime apps/playground/scenes/level.json   # a window
./build/all/runtime apps/demo/scenes/sokoban.json       # the terminal
```

```
runtime <scene file> [--fps N] [--backend=bgfx|sdl] [--size WxH]

  --fps N              Frames per second (default 60, 0: as fast as possible)
  --backend=bgfx|sdl   What draws in the window (default bgfx; sdl when bgfx cannot start)
  --size WxH           Size of the window, in pixels (default 1280x720)
  --help, -h           Show this help
```

- **A window only for a scene that draws.** A scene file that lists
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
- **Assets.** Each game linked in gives its folder of assets (the
  `METROV_ASSETS_DIR` property of its target); the build copies it into
  `assets/` next to the runtime, where the `RenderService` looks.
- **Exit code.** 0 after a normal run; 1 when the scene file cannot be
  loaded, the window or renderer cannot be created, or a game fails to
  install; 2 for an invalid command line.

| File | Content |
| --- | --- |
| `main.cpp` | Reads the options, loads the scene, opens the window if it draws, installs the games, runs the engine |
| `Options.hpp/.cpp` | The command line (`parseOptions`, `usage`) |
Options form the `runtime_host` library, tested in `tests/Runtime`. The window
(`metrov::SdlPlatform`, the engine's `IPlatform` with SDL3) and the base path
come from the SDL3 platform layer, `src/Platform/Sdl` (`engine_platform_sdl`):
the runtime itself contains no SDL code.
