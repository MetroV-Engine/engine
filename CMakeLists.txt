cmake_minimum_required(VERSION 3.24)

# Single entry point: configure from here, then build the target you need
# (cmake --build <dir> --target <name>). See CMakePresets.json.
option(ENGINE_BUILD_GUI        "Build the editor GUI (needs SDL3 and Dear ImGui)" ON)
option(ENGINE_RENDERER_BGFX    "Build the bgfx backend, the main renderer (fetches bgfx, builds its shader compiler: slow the first time)" ON)
option(ENGINE_BUILD_APP        "Build the executables (apps/)"                    ON)
option(ENGINE_BUILD_SOKOBAN    "Build the Sokoban (apps/sokoban/, needs curses)"   ON)
option(ENGINE_BUILD_TESTS      "Build unit tests"                                 OFF)
option(ENGINE_BUILD_BENCHMARKS "Build benchmarks (use a Release build)"           OFF)
option(ENGINE_ENABLE_COVERAGE  "Enable code coverage"                             OFF)

# MSVC: debug info inside each object (/Z7) rather than one shared .pdb (/Zi),
# which a compile cache (sccache, in CI) cannot store. Set here, before
# project(), so the cached CMAKE_<LANG>_FLAGS_DEBUG carry no /Zi: fetched
# projects (bgfx) reuse them. The default only applies to a later
# cmake_minimum_required (bgfx's), not to the one above. Other compilers
# ignore all of this.
if(POLICY CMP0141) # CMake 3.25+
  cmake_policy(SET CMP0141 NEW)
endif()
set(CMAKE_POLICY_DEFAULT_CMP0141 NEW)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")

include(cmake/Vcpkg.cmake) # before project(): vcpkg reads its settings there
project(engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(cmake/Coverage.cmake)

# Every executable (engine, editor, examples, tests) lands at the root of the
# build directory: ./build/<preset>/editor
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Modules: one CMakeLists.txt, one target, only the dependencies it needs.
add_subdirectory(src/ECS)
add_subdirectory(src/Renderer) # engine_render: required, engine_core draws through it
add_subdirectory(src/Engine) # engine_core: the main loop and the scenes
add_subdirectory(src/Platform/Sdl) # engine_platform_sdl: the only place SDL3 meets the engine
if(ENGINE_BUILD_GUI)
  add_subdirectory(src/Editor)
endif()

if(ENGINE_BUILD_APP)
  add_subdirectory(apps)
endif()

if(ENGINE_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(ENGINE_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()
