# Input

The keyboard and the mouse of the frame, as the `Input` service. Systems read
`Input`; they never see an SDL type.

## Usage

```cpp
Input& input = getService<Input>(registry);
if (input.isDown(Key::A) || input.isDown(Key::Left)) ...   // held now
if (input.wasPressed(Key::Space)) ...                       // went down this frame
if (input.wasReleased(MouseButton::Left)) ...               // went up this frame
gfx::Vec2 mouse = input.mousePosition();                    // window pixels, origin top left
input.consume(Key::Escape);                                 // hidden from every read until pressed again
```

## Where it comes from

```
platform / terminal ──► Events<KeyInput>, Events<MouseButtonInput>, Events<MouseMoved>
                              │  start of step(): beginFrame(), then apply() each new event
                              ▼
editor Viewport ──────────► Input ──► systems: getService<Input>(registry)
                  (no Engine: beginFrame() and apply() called directly)
```

With an Engine, a source sends the raw events in the order they happen: the
runtime's window (`SdlPlatform`), a terminal (the Sokoban). The editor's
Viewport runs no Engine yet: it feeds `Input` itself (see Rules).
`init()` adds the three queues and `Input` (an `Input` added before is kept).

## Rules

- **Per frame.** `wasPressed` / `wasReleased` hold for the step that folded
  the event. A held key stays `isDown` across frames. A key tapped within one
  frame is pressed and released, never down. A repeat changes nothing.
- **Letters follow the layout.** `Key::A` is the key that types A, on QWERTY
  and AZERTY alike (as in ImGui). Other keys (digits, arrows, F1...) are
  found by position. For WASD on every layout, bind both (W/Z, A/Q).
- **`consume`** hides a key or button from every read until it is pressed
  again: a HUD takes a click so the game does not see it. Since scenes update
  from the top down, an overlay consumes before the scene below reads.
  Nothing is hidden unless a system asks.
- **Raw events** can be read with an `EventReader<KeyInput>` when the order
  of presses within a frame matters ([Events](../Events/README.md)).
- A key event sent by a system during a step is folded at the next step.
- **Without an Engine**, a host (the editor's Viewport) calls `beginFrame()`
  and `apply()` itself, and `clear()` when it loses the focus so no key stays
  held.
- Typed text is not a `Key`: it will be its own event when needed.

## Files

| File | Content |
| --- | --- |
| `Input.hpp/.cpp` | `Input`: `isDown`, `wasPressed`, `wasReleased`, `mousePosition`, `consume`, `apply`, `beginFrame`, `clear` |
| `InputEvents.hpp` | Raw events: `KeyInput { key, pressed }`, `MouseButtonInput { button, pressed }`, `MouseMoved { x, y }` |
| `Keys.hpp` | `Key` (letters, digits, F1-F12, arrows, modifiers...) and `MouseButton` (`Left`, `Middle`, `Right`, `X1`, `X2`) |
