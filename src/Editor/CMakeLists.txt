# engine_editor: the editor GUI, as a library. Built with ENGINE_BUILD_GUI=ON
# (cmake --preset editor). A program that has an ECS world (the engine, a
# game) links it to open the editor on that world:
#   target_link_libraries(my_game PRIVATE engine_editor)
# The executables are in apps/editor and apps/examples, the tests in tests/Editor.
find_package(SDL3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

# Every .cpp under src/ is picked up automatically; CONFIGURE_DEPENDS re-runs
# the glob at build time so new files are detected without re-running cmake.
file(GLOB_RECURSE EDITOR_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
if(NOT ENGINE_RENDERER_BGFX)
  list(FILTER EDITOR_SOURCES EXCLUDE REGEX "/BgfxUiRenderer/")
endif()

add_library(engine_editor STATIC ${EDITOR_SOURCES})

# Public: the editor's headers include the ECS, SDL3 and Dear ImGui.
# engine_core brings engine_ecs: the editor sits on top of the engine.
# engine_render_backends: the editor is a host, it draws for real (its
# offscreen renderer, its bgfx context), and ENGINE_RENDERER_BGFX comes with it.
target_include_directories(engine_editor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(engine_editor PUBLIC
    engine_core
    engine_render_backends
    SDL3::SDL3
    imgui::imgui
)

# The bgfx UI backend: ImGui drawn through bgfx, on the BgfxContext of src/Renderer.
# ENGINE_RENDERER_BGFX is defined by engine_render_backends: without it the
# editor would still compile, with every bgfx block silently left out.
if(ENGINE_RENDERER_BGFX)
  get_target_property(EDITOR_LINKS engine_editor LINK_LIBRARIES)
  if(NOT "engine_render_backends" IN_LIST EDITOR_LINKS)
    message(FATAL_ERROR "engine_editor must link engine_render_backends: it defines ENGINE_RENDERER_BGFX")
  endif()
  include(FetchContent)
  FetchContent_GetProperties(bgfx)
  target_link_libraries(engine_editor PRIVATE bgfx bx)
  # Only for the example's precompiled shaders, included by a prefixed path: never its ImGui headers.
  target_include_directories(engine_editor PRIVATE ${bgfx_SOURCE_DIR}/bgfx)
endif()
