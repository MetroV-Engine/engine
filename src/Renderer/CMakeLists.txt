# The 2D renderer, as two targets:
#  - engine_render: the backend-agnostic interface (gfx::IRenderer,
#    IOffscreenRenderer), its types, the CPU helpers (colours, transforms,
#    quads, shapes, sprite animation, fonts, PNG loading) and the NullRenderer.
#    No SDL and no bgfx, in its headers or at link: engine_core links it alone.
#  - engine_render_backends: what draws for real, the SDL3 renderer and, with
#    ENGINE_RENDERER_BGFX=ON, the bgfx one, with makeRenderer /
#    makeOffscreenRenderer. Only hosts that open a window or draw offscreen
#    (the runtime's platform layer, the editor) link it.
# Neither depends on the ECS: the draw systems of engine_core (Engine/Rendering/) bridge the two.
# SDL3 and stb are base dependencies of the vcpkg manifest; bgfx comes from cmake/Bgfx.cmake.
find_package(SDL3 CONFIG REQUIRED)
find_package(Stb REQUIRED)

# Every .cpp below is picked up automatically, as in src/Editor; a backend is
# recognised by its folder.
file(GLOB_RECURSE RENDER_ALL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
set(RENDER_BACKEND_FOLDERS "/(Sdl[A-Za-z]*|Bgfx[A-Za-z]*|RendererFactory|BasePath)/")
set(RENDER_SOURCES ${RENDER_ALL_SOURCES})
list(FILTER RENDER_SOURCES EXCLUDE REGEX "${RENDER_BACKEND_FOLDERS}")
set(RENDER_BACKEND_SOURCES ${RENDER_ALL_SOURCES})
list(FILTER RENDER_BACKEND_SOURCES INCLUDE REGEX "${RENDER_BACKEND_FOLDERS}")
# The bgfx units are left out unless the bgfx backend is enabled.
if(NOT ENGINE_RENDERER_BGFX)
  list(FILTER RENDER_BACKEND_SOURCES EXCLUDE REGEX "/(Bgfx[A-Za-z]*|SdlWindowBridge)/")
endif()

function(render_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

# ---- engine_render: the interface, no SDL, no bgfx
add_library(engine_render STATIC ${RENDER_SOURCES})
# Includes are written from src/: #include "Renderer/IRenderer.hpp".
target_include_directories(engine_render PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
# SYSTEM keeps stb's own warnings out of the renderer's warning-clean build.
target_include_directories(engine_render SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
render_warnings(engine_render)

# ---- engine_render_backends: SDL3 and bgfx
add_library(engine_render_backends STATIC ${RENDER_BACKEND_SOURCES})
target_link_libraries(engine_render_backends PUBLIC engine_render)
# Private: the public headers only forward-declare SDL types, they include no SDL header.
target_link_libraries(engine_render_backends PRIVATE SDL3::SDL3)
render_warnings(engine_render_backends)

if(ENGINE_RENDERER_BGFX)
  include(${PROJECT_SOURCE_DIR}/cmake/Bgfx.cmake)

  # shaderc emits C headers at build time; as sources they rebuild on every .sc edit.
  set(RENDER_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated/shaders)
  bgfx_compile_shaders(TYPE VERTEX SHADERS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/vs_sprite.sc
    VARYING_DEF ${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc OUTPUT_DIR ${RENDER_SHADER_DIR}
    PROFILES ${ENGINE_BGFX_SHADER_PROFILES} AS_HEADERS OUT_FILES_VAR RENDER_VERTEX_SHADERS)
  bgfx_compile_shaders(TYPE FRAGMENT SHADERS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/fs_sprite.sc
    VARYING_DEF ${CMAKE_CURRENT_SOURCE_DIR}/shaders/varying.def.sc OUTPUT_DIR ${RENDER_SHADER_DIR}
    PROFILES ${ENGINE_BGFX_SHADER_PROFILES} AS_HEADERS OUT_FILES_VAR RENDER_FRAGMENT_SHADERS)
  target_sources(engine_render_backends PRIVATE ${RENDER_VERTEX_SHADERS} ${RENDER_FRAGMENT_SHADERS})
  target_include_directories(engine_render_backends PRIVATE ${CMAKE_CURRENT_BINARY_DIR}) # generated/shaders/<profile>/*.bin.h

  # Private: no bgfx type appears in the renderer's public headers.
  target_link_libraries(engine_render_backends PRIVATE bgfx bx bimg)
  # Public, and on the backends only: whoever links them (the editor, the
  # runtime's platform layer, the tests) compiles its bgfx parts only when it
  # is built. engine_render and engine_core never see it.
  target_compile_definitions(engine_render_backends PUBLIC ENGINE_RENDERER_BGFX=1)
endif()
