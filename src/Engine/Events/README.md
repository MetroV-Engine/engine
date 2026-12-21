# Events

Systems talk to each other, and the host talks to the game, through typed
queues of events. An event is plain data (a struct copied into its queue).
No callback is called: a reader pulls the events when its system runs, so
the order of the frame stays the order of the systems.

## Usage

```cpp
struct PlayerDied { ECS::Entity player; int score = 0; };

// once, in the game's install():
engine.addEvents<PlayerDied>();   // an Events<PlayerDied> service, aged by the engine

// a system that sends:
getService<Events<PlayerDied>>(registry).send({player, 120});

// a system that reads keeps its own reader, as a member:
EventReader<PlayerDied> _died;
for (const PlayerDied& e : _died.read(getService<Events<PlayerDied>>(registry)))
    ...
```

Every queue is a service, shared by all the scenes, the host and the
platform. Example: the playground's `Jumped` (`apps/playground/Events/`),
sent by `PlayerSystem`, read by `JumpCounterSystem`.

## Delivery rules

- **Two frames.** An event is kept for the frame it is sent in and the next
  one: `step()` ages every queue at its end (`Events<T>::update()`). An event
  sent between two frames (by the host or the platform) counts as sent in
  the next frame.
- **Once per reader.** A reader never gets the same event twice. Readers are
  independent: an event read by one system is still there for the others.
- **Order.** A system that runs before the sender gets the event in the next
  frame. Nothing is lost if the reader runs at least every other frame.
- **A reader that slept misses what happened.** A reader that did not read
  during the previous frame (a new one, or one whose scene was paused or just
  pushed) only gets the events of the current frame. So the Escape that
  closed a pause menu does not reopen it in the level below, and the click on
  "Play" does not reach the level it pushed.
- **Hosts must `skip()`.** A host that reads after `step()` calls
  `reader.skip(queue)` when it creates its reader; otherwise its first read
  only gets the current frame.
- `addEvents<T>()` keeps a queue already there (even one added with
  `addService`) and ages it from then on. `events<T>()` returns it, and
  throws `std::out_of_range` if it was never added. `step()` before `init()`
  ages nothing.

## The engine's events

`init()` adds these queues (plus the input events, see [Input](../Input/README.md),
and `SceneRequestFailed`, see [Scenes](../Scenes/README.md)).

| Event | Sent by | What `run()` does |
| --- | --- | --- |
| `AppExit` | the game (any system) or the host | ends `run()` after the frame it was sent in (that frame is drawn) |
| `WindowCloseRequested` | the platform (window closed, Ctrl+C) | ends `run()` before that frame's update, unless `setQuitOnWindowClose(false)` |
| `WindowResized { width, height }` | the platform, in pixels | resizes the `RenderService` to the last size of the frame, before the update; a size of 0 (minimized) is ignored |

```cpp
getService<Events<AppExit>>(registry).send({});   // quit, from a system

engine.setQuitOnWindowClose(false);   // "are you sure?": a system reads
                                      // WindowCloseRequested, then sends AppExit
```

- Events sent before `run()` starts are not taken as a quit nor a resize.
- `step()` never ends anything: a host with its own loop (the editor) reads
  these queues itself. An `AppExit` stays in its queue after `run()`.
- Game systems can read them too (`WindowResized` to lay out a HUD).

## The window: `IPlatform`

The engine opens no window and names no SDL type. The host (the runtime,
with `metrov::SdlPlatform` from `src/Platform/Sdl`) implements `IPlatform`:

```cpp
class IPlatform {
    public:
        // Sends what happened since the last call (window, keyboard, mouse)
        // into the engine's queues found in services; a missing queue is skipped.
        virtual void pollEvents(Services& services) = 0;
};
engine.setPlatform(&platform);   // borrowed: keep it alive while run() runs
```

- `run()` polls it once at the start of every frame. `step()` and `render()`
  never poll.
- Without a platform (the default), `run()` polls nothing: a headless or
  terminal game ends with `stop()`, an `AppExit` or an empty stack.

## Files

| File | Content |
| --- | --- |
| `Events.hpp` | `Events<T>` (`send`, `update`, `clear`), `EventReader<T>` (`read`, `skip`), `EventRange<T>` (what `read` returns) |
| `EngineEvents.hpp` | `AppExit`, `WindowCloseRequested`, `WindowResized` |
| `../Platform/IPlatform.hpp` | `IPlatform` and `PixelSize` |
