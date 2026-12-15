# Physics

The engine's 2D physics: forces, integration, collisions and characters. Each
system lives in its own folder; how it works inside is documented in its
header, as docstrings.

## Installing it

`Physics::install` ([Physics.hpp](Physics.hpp)) registers every system in the
order the physics needs. The physics always steps by `Physics::Step` (1/60 s):
jump heights, resting speeds and the stability of springs depend on it.

```cpp
systems.addSystem<PlayerInputSystem>(world);  // the game's systems that write inputs and forces
Physics::install(world, systems);
systems.addSystem<CameraSystem>(world);       // the game's systems that read the results
```

Each system sets the resources it needs (`Resource::GravitySettings`,
`Resource::CollisionSettings`, `Resource::Contacts`) when they are not there
yet. Set your own before `install` to change them.

## The game loop: fixed steps, smooth drawing

The display does not run at 60 Hz everywhere (30, 144, 240 Hz, or a rate that
varies). Never step by the frame's duration: a jump would not reach the same
height (65 mm off at a rate varying from 30 to 240 Hz, criterion C6). A
`Physics::FixedStep` ([FixedStep.hpp](FixedStep.hpp)) accumulates the frames'
durations and runs whole steps of 1/60 s: 0, 1 or more per frame, the rest
waiting for the next frame. `Physics::runFrame` does a whole frame:

```cpp
Physics::FixedStep clock;
while (running) {
    Physics::runFrame(world, systems, clock, frameSeconds);  // the steps this frame holds
    for (entity : bodies) draw(Physics::interpolated(world, entity));
}
```

- **Same game at any rate.** The physics goes through exactly the same
  states, bit for bit, at 30, 60, 144, 240 Hz or a varying rate: the jump is
  2.5003 m every time for 2.5 m asked.
- **Smooth drawing.** Between two steps, draw each body at
  `Physics::interpolated(world, entity)`: between where it started the last
  step and where it is, as far as the display is into the next step
  (`Resource::RenderInterpolation`, which `runFrame` sets). The
  `InterpolationSystem`, the first of `install`, keeps where each body starts
  the step (`Component::PreviousTransform`). The drawing is up to one step
  (1/60 s) behind the physics.
- **A hitch slows the game down.** A frame longer than 0.25 s
  (`Physics::MaxFrame`, a breakpoint, a window dragged) counts as 0.25 s:
  15 steps at most. Catching up all of it would make the next frame longer
  still (the spiral of death).
- **Per-step logic in systems.** What must happen once per step (scripts,
  inputs read by the physics) goes in systems of the `SystemManager`, not in
  the frame loop.
- **Teleports.** After moving a body by hand, call
  `Physics::rememberTransform(world, entity)`: drawn there at once, not slid
  there over one step.

The editor's play mode (`PlayController`) and the Showcase demo run this
way. A loop that does more around each step calls `clock.advance(frameSeconds)`
and runs the steps itself, then sets the `RenderInterpolation` to
`clock.alpha()`.

## Systems, in order

| # | System | Folder | Does |
| --- | --- | --- | --- |
| 0 | `InterpolationSystem` | [Interpolation/](Interpolation/) | keeps where each body starts the step (`PreviousTransform`), to draw it between two steps |
| 1 | `GravitySystem` | [Gravity/](Gravity/) | uniform gravity and `GravityAttractor`s |
| 2 | `SpringSystem` | [Spring/](Spring/) | `Spring` forces between bodies or to an anchor |
| 3 | `RadialFieldSystem` | [Radial/](Radial/) | `RadialField` pushes and pulls |
| 4 | `DragSystem` | [Drag/](Drag/) | air and fluid drag |
| 5 | `BuoyancySystem` | [Buoyancy/](Buoyancy/) | `Buoyant` bodies in `FluidVolume`s |
| 6 | `CharacterControllerSystem` | [Character/](Character/) | runs and jumps the characters, after the forces it compensates |
| 7 | `FrictionSystem` | [Friction/](Friction/) | friction along `SurfaceContact`s, after every other force |
| 8 | `IntegrationSystem` | [Integration/](Integration/) | forces into velocities, velocities into motion |
| 9 | `ContinuousCollisionSystem` | [Collision/](Collision/) | a fast body stops where its motion first meets the scenery (static colliders, tiles, moving platforms), instead of crossing it |
| 10 | `CollisionSystem` | [Collision/](Collision/) | finds overlapping colliders (sort and sweep), filtered by layer and mask, and the tiles of each `TileMap` under the dynamic bodies |
| 11 | `CollisionResponseSystem` | [Collision/](Collision/) | separation, bounces, impact friction, and the `SurfaceContact`s the next step reads |

Systems 1 to 5 only add to `RigidBody::force` and `torque`.

## Fast bodies: continuous collision

Collisions are tested where each step ends. A body that moves more than
about its size in one step could cross a thin platform without ever being seen
in it, or sink past its middle and be pushed out on the far side (tunneling:
before E3, 4 291 of 10 000 balls shot at 0 to 60 m/s went through a platform
0.25 m thick, criterion C3). `ContinuousCollisionSystem` sweeps the motion of
each fast body against the scenery, and stops it where it first touches: the
response then makes it bounce there.

- **Which bodies.** A dynamic body moving at least half its inner radius
  (`Collider::innerRadius()`) in one step, on its own or relative to a moving
  platform: a ball of radius 0.1 m above 3 m/s, the 0.8 m wide character
  above 12 m/s (fast falls only: it runs at 7 m/s). Tune it with
  `CollisionSettings::continuousFraction` (0.5, as Box2D; infinity turns it off).
- **Against what.** Static colliders, the tiles of every `TileMap`, and
  kinematic bodies (moving platforms, swept in their motion). Not other dynamic
  bodies.
- **Sliding is not stopped.** A body already touching anything (overlapping
  it, or within 1 mm) only sweeps its core, against everything: a circle of a
  quarter of its inner radius around its middle. It slides along a floor or a
  wall at any speed, over one box, boxes set side by side or tiles, and only
  stops if its middle would go through. The joints between tiles never catch
  it.
- **The middle never goes through.** Whatever the body touches, either its
  core is swept or its whole shape is, and the whole shape touches first. This
  holds even in exact contact, where float rounding leaves no hit and no
  overlap (`bench_physics_state` C3, and 2 000 bodies shot from exact contact
  in the tests).
- **What it costs.** Nothing when no body is fast. An impact loses the rest of
  that step's motion (at most 1/60 s of travel), once.
- **Limits.** The sweep moves the shape without turning it: a long thin body
  spinning fast can still pass an end through a thin wall. Two fast bodies can
  cross each other. A body sunk past its middle into one of several boxes set
  side by side can stop at the side of the next (build such floors as a
  `TileMap`).

## Levels: tile maps

Build the floors, walls and slopes of a level as a `Component::TileMap`
([TileMap.hpp](../../Component/Physics/TileMap.hpp)), not as one entity per
tile. Each dynamic body only meets the cells under its bounding box, so the
tiles cost nothing where no body stands: 6,000 tiles took 2.2 ms per step as
entities, and 0.001 ms as a map (`bench_physics_state`, criterion C1). A body
is pushed by a floor, a wall or a ramp of tiles as by one flat surface: no tile
pushes through a side its neighbor covers, and the contacts through faces on
one line (a row, a column, a ramp of slopes) merge into one pair.

A cell is `Empty`, `Solid`, a 45° slope (`SlopeUp`, `SlopeDown`) or half of a
26.6° slope, which rises one cell over two (`GentleUpLow` then `GentleUpHigh`,
`GentleDownHigh` then `GentleDownLow`). Draw a map as text, top row first:

```cpp
// '#' Solid, '/' '\\' 45°, 'a' 'b' and 'd' 'c' 26.6° (two cells each), anything else Empty.
Component::TileMap map = Component::TileMap::fromRows({
    "    /####\\          ",
    "   /######\\    ab###",
    "##/########\\ab######",
    "####################",
}, {0.f, 0.f}, 0.5f);  // origin (bottom-left corner), cell size in m
const ECS::Entity level = world.spawnEntity();
world.addComponent(level, map);  // no Transform, no Collider
```

Or fill it: `map.resize(100, 60)`, `map.fill(0, 0, 99, 9, Tile::Solid)`,
`map.set(x, y, Tile::SlopeUp)`. A character runs up and over a ramp of slopes
as over one triangle collider (same trajectory, to 0.1 mm, in the tests).

Not there yet: one-way platforms. A body pushed fully under the top row of a
mass of tiles is no longer pushed out (buried tiles never push): under a high
pile, the one-pass response lets bottom bodies sink that far (criterion C4).

## Where the rest lives

| What | Where |
| --- | --- |
| Components (`RigidBody`, `Collider`, `TileMap`, `CharacterController`, ...) | [Component/Physics/](../../Component/Physics/) |
| Resources: world-wide data, set once per world (`GravitySettings`, `CollisionSettings`, the step's `Contacts`) | [Resource/Physics/](../../Resource/Physics/) |
| Formulas with no ECS (kinematics, impacts, forces, collision shapes, raycasts) | [Common/Physic/](../../Common/Physic/) |
| Tests | [tests/Engine/System/Physics/](../../../../tests/Engine/System/Physics/) |

## Guides

- [Character](Character/README.md): the player's physics, from the
  components to the tuning, the layers and the known limits.
