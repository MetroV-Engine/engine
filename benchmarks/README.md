# Benchmarks

Wall-clock benchmarks for the ECS. They are separate from the unit tests
because their timings depend on the machine and the run.

Benchmarks are built only when `ENGINE_BUILD_BENCHMARKS=ON`. Always use a
`Release` build: timings from a Debug build mean nothing.

## Build

Run from the repository root:

```sh
cmake -S . -B cmake-build-bench -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DENGINE_BUILD_BENCHMARKS=ON \
    -DENGINE_BUILD_TESTS=OFF \
    -DENGINE_BUILD_APP=OFF \
    -DENGINE_BUILD_GUI=OFF
cmake --build cmake-build-bench --parallel
```

Every benchmark executable ends up at the root of `cmake-build-bench/`.

## Available benchmarks

| Executable | Source | Measures |
| --- | --- | --- |
| `bench_zipper_driver` | [BenchZipperDriver.cpp](BenchZipperDriver.cpp) | View/Zipper iteration driven by the smallest storage (#36) |
| `bench_has_components` | [BenchHasComponents.cpp](BenchHasComponents.cpp) | `hasComponents`, spawn/kill and add/remove, which read or write entity signatures (#41) |
| `bench_collision_recentering` | [BenchCollisionRecentering.cpp](BenchCollisionRecentering.cpp) | Precision and cost of `sweep(circle, rectangle)` computed in world space or around (0, 0), from 0 m to 100 km from the origin (#65) |
| `bench_physics_state` | [BenchPhysicsState.cpp](BenchPhysicsState.cpp) | The whole physics (`Physics::install`) against the success criteria C1 to C8 of the hard point: cost of a step, capacity, tunneling, stacks, static friction, jump height, determinism, precision far from the origin |

### bench_zipper_driver

```sh
./cmake-build-bench/bench_zipper_driver [repetitions]
```

`repetitions` defaults to 200. Raise it (for example to 1000) when results are
noisy. The benchmark reports the median and the minimum time in microseconds
for each scenario.

To keep a result so you can compare it later:

```sh
./cmake-build-bench/bench_zipper_driver > zipper_driver_before.txt
```

### bench_has_components

```sh
./cmake-build-bench/bench_has_components [repetitions]
```

`repetitions` defaults to 200. Scenarios 5 to 7 register 1,000 extra
component types first, to show what a check costs when every entity's row
of membership bits is much wider.

### bench_collision_recentering

```sh
taskset -c 2 ./cmake-build-bench/bench_collision_recentering [repetitions] [all|precision|cost]
```

Compares three versions of `sweep(circle, rectangle)`: the former code, the
current structure in world space (the control: only the frame differs), and
the current code, which works around (0, 0).

- `precision` runs the same 1,000,000 seeded cases at 0 m, 100 m, 1 km,
  10 km and 100 km from the origin. It does not depend on `repetitions` and
  gives the same numbers on every run and with every compiler.
- `cost` times the three versions back to back in each repetition (paired, in
  rotating order), and reports the median overheads with their quartiles.
  `repetitions` defaults to 200.
- `taskset` pins the run to one core. The program ends with a PASS/FAIL line
  for each success criterion.

Timings of a function this small also depend on where the compiler places its
code. To check that a result does not, rebuild with a few paddings and compare:

```sh
for pad in 0 32 64 96; do
    g++ -std=gnu++20 -O3 -DNDEBUG -DBENCH_LAYOUT_PADDING=$pad -Isrc -Ibenchmarks \
        benchmarks/BenchCollisionRecentering.cpp -o bench_pad_$pad
    taskset -c 2 ./bench_pad_$pad 200 cost
done
```

### bench_physics_state

```sh
taskset -c 2 ./cmake-build-bench/bench_physics_state [all|C1|C2|...|C8]...
```

Runs the engine's own systems, registered by `Engine::Physics::install`, on
ECS worlds, and ends with a PASS/FAIL line per criterion. With no argument it
runs all of them (about 30 s). Only C1 and C2 are timings and depend on the
machine; C3 to C8 give the same numbers on every run.

| Criterion | Scenario | Threshold |
| --- | --- | --- |
| C1 | Reference room: 100 x 60 static tiles of 0.5 m, two walls, 500 boxes and circles dropped on it; 600 steps timed after 2 s of fall | median step <= 4 ms, worst <= 8 ms |
| C2 | The same room with 250, 500, 1000, 2000, 4000 bodies | >= 2000 bodies within a 4 ms median |
| C3 | 10 000 seeded shots of a 0.1 m circle at 0 to 60 m/s on a platform 0.25 m thick | 0 shots through |
| C4 | 10 crates of 1 m stacked on the ground, every step from 1 s to 10 s | top within 10 mm of its start |
| C5 | The showcase character pushing a 400 kg crate for 1.5 s | crate moves <= 1 mm |
| C6 | Full jump (`jumpHeight` 2.5 m) at a constant 30, 60, 144, 240 Hz, and with a step varying from 1/240 to 1/30 s | 2.5 m to 2.5 m + g dt² / 8 |
| C7 | 400 tiles, 200 bodies and a scripted character, run twice for 10 000 steps | identical state hash |
| C8 | 1 000 crates resting on a ground at 0 m, then 100 m to 100 km from the origin | gap error <= 10 µm, same contacts |

C7 runs twice in the same process: it proves the step has no hidden state,
not that another machine or compiler gives the same result. Compare the hash
it prints between machines for that.

## Adding a benchmark

1. Add `BenchSomething.cpp` to this directory. Include
   [BenchSupport.hpp](BenchSupport.hpp) for `measure` and `report`.
2. Register it in [CMakeLists.txt](CMakeLists.txt):
   ```cmake
   add_executable(bench_something BenchSomething.cpp)
   target_link_libraries(bench_something PRIVATE engine_ecs)
   ```
3. Add a row to the table above, plus a section with its run command.
