# engine_platform_sdl: the SDL3 platform layer, the only place where SDL3
# meets the engine. It implements the engine's interfaces for a host that
# opens a window: the window and its events (SdlPlatform, an IPlatform), and
# the path of the executable (BasePath). The SDL side of input and audio
# comes here next. The engine (engine_core) never links it; a host does
# (the runtime, the playground executable).
find_package(SDL3 CONFIG REQUIRED)

file(GLOB_RECURSE PLATFORM_SDL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
add_library(engine_platform_sdl STATIC ${PLATFORM_SDL_SOURCES})
# Includes are written from src/: #include "Platform/Sdl/SdlPlatform.hpp".
target_include_directories(engine_platform_sdl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../..)
# Public: a host also creates the renderer that draws in the window (makeRenderer).
target_link_libraries(engine_platform_sdl PUBLIC engine_core engine_render_backends PRIVATE SDL3::SDL3)
if(MSVC)
  target_compile_options(engine_platform_sdl PRIVATE /W4)
else()
  target_compile_options(engine_platform_sdl PRIVATE -Wall -Wextra -Wpedantic)
endif()
