# Components

The components every game shares. A game made of the 2D ones shows with no
draw code of its own, and the editor's tools can move any game's objects.
They are reflected: a scene file names them `"metrov::Transform"`...

## 2D components

| Component | Fields (default) |
| --- | --- |
| `Transform` | `position` (world units, y down), `rotation` (radians, clockwise), `scale` ({1, 1}) |
| `Sprite` | `texture` (asset name), `frame`, `frameSize` ({0, 0}: whole texture), `size` ({0, 0}: the frame's size in pixels), `anchor` ({0.5, 0.5}: fraction of the image put on the position), `flipX`, `tint`, `layer`, `screenSpace` |
| `Camera` | `zoom` (1); its Transform's position is the centre of the screen |
| `RectShape` | `size` ({100, 100}, top-left corner on the position), `color`, `layer`, `screenSpace` |
| `CircleShape` | `radius` (10, centred), `color`, `layer`, `screenSpace` |
| `PolygonShape` | `points` (relative to the position, convex), `color`, `layer`, `screenSpace` |
| `Text` | `text` (top-left on the position), `color`, `layer`, `screenSpace`; drawn with the `RenderService`'s font |

```json
"drawSystems": ["metrov::CameraDraw", "metrov::WorldDraw"],
"entities": [{ "id": "...", "components": {
    "metrov::Transform": { "position": { "x": 120, "y": 600 } },
    "metrov::Sprite": { "texture": "hero.png", "frameSize": { "x": 64, "y": 64 }, "anchor": { "x": 0.5, "y": 1 } }
}}]
```

- **Drawing.** `metrov::CameraDraw` sets the camera from the first entity
  with a `Camera` and a `Transform`. `metrov::WorldDraw` draws every entity
  with a `Transform` and one of the others, layer by layer (`Background`,
  `Game`, `Foreground`), and within a layer: circles, polygons, rectangles,
  sprites, texts.
- **`screenSpace: true`** draws in screen pixels, ignoring the camera (HUDs,
  menus: the playground's `pause.json`).
- **Scale and rotation.** The scale multiplies a sprite's and a shape's size,
  a circle's radius (by the larger scale) and a polygon's points. The
  rotation turns a sprite about its centre, a rectangle and a polygon about
  the position. Circles and texts do not turn; texts are not scaled.
- **Sprite sheets.** Frame n is at column n % columns, row n / columns
  (columns: how many frames fit across the texture).
- **In files**, colours are bytes 0-255 (`{"r": 255, "g": 128, "b": 0, "a": 255}`;
  a value above 255 is refused) and a `DrawLayer` is a number (0, 1, 2).
- **Nothing is drawn** for a sprite whose texture cannot be loaded, a shape of
  zero size, a polygon of fewer than 3 points, a text without a font or an
  empty one.
- A game keeps its own components for what is its own (the playground's sky
  and sun, the Sokoban's `Player` and `Box`) and its own draw systems, before
  or after `metrov::WorldDraw` ([Rendering](../Rendering/README.md)).

## Identity: `Name` and `Uuid`

- **`Name`** (`value`): optional display name, for people (the editor's
  hierarchy, logs), not an identity. `spawnEntity(registry, name)` adds it
  when not empty; `displayName(registry, entity)` gives the name or
  `"Entity <index>"`.
- **`Uuid`**: persistent identity. Scene files identify entities by it, and
  references between entities are saved as their target's Uuid
  ([Serialization](../Serialization/README.md#entity-ids)). Never change it
  once set; a copied entity needs a new one (`uuid::generate()`). Helpers:
  `uuid::generate`, `toString`, `fromString`, `isNull`.

## Files

| File | Content |
| --- | --- |
| `Transform.hpp`, `Sprite.hpp`, `Camera.hpp`, `Shapes.hpp`, `Text.hpp` | The 2D components |
| `Graphics2D.hpp` | `DrawLayer`, `toGfxLayer` / `toGfxSpace`, the reflection of `gfx::Vec2` and `gfx::Color` |
| `Components2D.hpp` | Includes them all with `CameraDraw` and `WorldDraw`; included by `DataScene.cpp`, so every scene file finds them by name |
| `Name.hpp` | `Name`, `spawnEntity`, `displayName` |
| `Uuid.hpp` | `Uuid`, its reflection and the `uuid::` helpers |
