# Rendering

How the scenes are drawn. The engine draws through a `gfx::IRenderer`
([src/Renderer](../../Renderer/README.md)) but **never creates one**, nor a
window, nor an SDL or bgfx context: the host does and hands the renderer to a
`RenderService`. (bgfx is one per process, and the editor already owns it.)

## Usage

```cpp
auto renderer = gfx::makeRenderer(gfx::Backend::Null, nullptr, 1280, 720);   // the host creates it
Engine engine;                                    // after the renderer: destroyed before it
engine.init();
RenderService& render = engine.addService<RenderService>(*renderer, "assets/");
render.resize(1280, 720);                         // the viewport() draw systems read
render.loadFont("DejaVuSans.ttf", 24.0f);         // optional: font() is null without it
render.setClearColor(gfx::Black);                 // optional: black by default
engine.scenes().push("level");
engine.step(dt);                                  // update
engine.render();                                  // draw the scenes that show
```

`run()` calls `step()` then `render()` every frame. The runtime creates the
`RenderService` only when the start scene lists `"drawSystems"`.

## Draw systems

A scene is drawn by its `DrawPass`: `IDrawSystem`s called in order. They are
not `ECS::ISystem`s (the ECS does not know the renderer) and are registered
by name with `E_DRAW_SYSTEM` (registered name == `name()`):

```cpp
namespace mygame {
    class HealthBarDraw final : public IDrawSystem {
        public:
            void draw(ECS::Registry& world, RenderService& render) override {
                for (auto [entity, transform, health] : world.view<Transform, Health>())
                    render.renderer().drawRect({{transform.position.x, transform.position.y - 8.0f,
                                                 0.4f * health.current, 4.0f}, gfx::Red});
            }
            std::string name() const override { return "mygame::HealthBarDraw"; }
    };
}
E_DRAW_SYSTEM(mygame::HealthBarDraw)
```

- A scene file lists them in `"drawSystems"`; a `DataScene` builds its pass
  in `onEnter()`. A C++ scene calls `scene.drawPass().add("name")`.
- The engine's own: `metrov::CameraDraw` and `metrov::WorldDraw`, which draw
  the [built-in components](../Components/README.md). A game adds its own
  before or after them (the playground's `SkyDraw` and `HudDraw`,
  `apps/playground/Rendering/DrawSystems`).
- **Drawing never changes the world**: read components, call the renderer.
  Game logic stays in the update systems.
- Unknown names, empty names and draw systems that fail to start are skipped
  with a warning (`[draw] warning: ...`).

## Rules

- **Ownership.** The host owns the renderer and the window. The
  `RenderService` references the renderer and owns the textures and the font
  created on it, so **it must be destroyed before the renderer**. The Engine
  destroys its services after the scenes, in `shutdown()` or its destructor:
  create the renderer before the Engine, or call `shutdown()` first.
- **Frame.** `render()` does `beginFrame(clearColor())`, draws the scenes that
  show (bottom up, see [Scenes](../Scenes/README.md)), then `endFrame()`.
  Without a `RenderService` or a scene it does nothing (headless).
- **Textures.** `render.textures().get("hero.png")` loads a texture from the
  asset folder on first use; a missing file is logged once.
- **Camera.** Draw systems set it (`renderer().setCamera(...)`). The last one
  set before `endFrame()` applies, so a host may override it after the pass
  (the editor's free camera).
- **Without an Engine**, a `DrawPass` draws any registry (the editor draws its
  stopped document this way):

```cpp
DrawPass pass({"metrov::CameraDraw", "metrov::WorldDraw"});
renderer->beginFrame(render.clearColor());
pass.draw(registry, render);
renderer->endFrame();
```

## Files

| File | Content |
| --- | --- |
| `RenderService.hpp/.cpp` | The host's renderer (referenced), `textures()`, `font()` / `loadFont`, `resize` / `viewport()`, `clearColor` |
| `TextureCache.hpp/.cpp` | Textures by asset name, loaded on first use |
| `IDrawSystem.hpp` | `IDrawSystem`: `draw(registry, render)`, `name()` |
| `DrawSystemCatalog.hpp` | `DrawSystemCatalog` and `E_DRAW_SYSTEM`: draw systems created by name |
| `DrawPass.hpp/.cpp` | Draw systems created by name, called in order on a registry |
| `DrawSystems/CameraDraw.hpp/.cpp` | `metrov::CameraDraw` and `findCamera(registry)` |
| `DrawSystems/WorldDraw.hpp/.cpp` | `metrov::WorldDraw`: draws the built-in 2D components |
