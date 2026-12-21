# Games and projects

A **game** is the code its scene files need: components (`E_REFLECT`),
systems (`E_SYSTEM`), draw systems (`E_DRAW_SYSTEM`) and an install function
registered with `E_GAME`. A **project** (`project.json`) is a game folder: it
says which game to install and which scenes to load. Together they let a
generic program (`apps/runtime`) run any game without naming it.

## `E_GAME` and the `GameCatalog`

The install function prepares the Engine for the game: its services, its
event queues, settings such as `setQuitOnWindowClose`.

```cpp
namespace sokoban { inline void install(metrov::Engine& engine) { engine.addService<Terminal>(); } }
E_GAME(sokoban, sokoban::install)   // registered before main, under "sokoban"
```

```cpp
GameCatalog::instance().install(project.game, engine);   // false: no such game in this program
GameCatalog::instance().installAll(engine);              // every game, sorted by name (tests, tools)
```

- Examples: `apps/playground/Playground.hpp` (adds its `Jumped` events, sets
  up the font when there is a `RenderService`), `apps/sokoban/Sokoban.hpp`.
- An exception of an install function propagates: a game that cannot
  prepare the Engine stops the program at start-up.
- A name taken twice is not an exception (it happens before `main`): it is
  listed in `GameCatalog::instance().errors()` and printed on `std::cerr`.
- **The game must be fully linked**, since nothing references its
  registrations: an `OBJECT` library (`playground_game`, `sokoban_game`),
  `WHOLE_ARCHIVE`, or its sources compiled into the executable. Which games
  the runtime contains is chosen in `apps/runtime/CMakeLists.txt` only.
- Later, a plugin loader will load games from shared libraries: their
  registrations run when the library is loaded, `install` is the same.

## Project file: `project.json`

```json
{
  "format": "metrov.project",
  "version": 1,
  "name": "Playground",
  "game": "playground",
  "startScene": "level",
  "scenes": { "level": "scenes/level.json", "pause": "scenes/pause.json" },
  "assets": "assets"
}
```

| Key | Meaning |
| --- | --- |
| `name` | Shown to the player (the window's title). Required |
| `game` | The `E_GAME` name to install. Absent: data only, nothing installed |
| `scenes` | Scene id -> scene file, at least one. The ids are what `push(id)` and `SceneRequests` name |
| `startScene` | The id pushed first; one of `scenes` |
| `assets` | Folder of textures and fonts. Absent: `assets` next to `project.json` (may not exist) |

Paths are relative to the folder of `project.json`.

```cpp
std::optional<Project> project = loadProject("games/mygame");   // the folder, or its project.json
if (!project) return 1;                                         // the errors are printed
GameCatalog::instance().install(project->game, engine);
registerScenes(*project, engine.scenes().registry());           // a DataScene per id
engine.scenes().push(project->startScene);
```

- **Errors** (no project, all reported at once): a file that cannot be read,
  text that is not JSON, a wrong `format` or `version`, a missing or empty
  `name`, a `game` that is not a non-empty string, `scenes` empty or not an
  object, a scene id empty or repeated, a scene file missing, a `startScene`
  not in `scenes`, an `assets` folder given but not found. Printed as
  `[project <file>] error: ...` and added to the `serial::Report*` given.
- **Warnings**: an unknown key is ignored.
- `registerScenes` returns false when an id is already taken in the
  registry (that scene is skipped, the others are registered).
- `parseProject(text, root, report)` checks a text without reading a file
  and prints nothing. `isProjectPath(path)` tells a project (a folder, or a
  file named `project.json`) from a scene file, without reading it.
- Whether the `game` is linked into the program is the program's check: the
  runtime stops when `GameCatalog::has(game)` is false.

## Files

| File | Content |
| --- | --- |
| `GameCatalog.hpp` | `GameCatalog` (`add`, `has`, `names`, `install`, `installAll`, `errors`) and `E_GAME` |
| `../Project/Project.hpp/.cpp` | `Project`, `ProjectScene`, `loadProject`, `parseProject`, `isProjectPath`, `registerScenes` |
