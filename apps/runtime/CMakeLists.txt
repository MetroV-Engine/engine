# runtime: runs a scene file with the engine, without the editor.
#   ./build/<preset>/runtime <scene file> [--fps N] [--backend=sdl|bgfx] [--size WxH]
# Its main names no game: it installs every game of the GameCatalog.

# What the runtime is made of, apart from main (tested in tests/Runtime):
# its command line and its window (the engine's IPlatform, with SDL3).
find_package(SDL3 CONFIG REQUIRED)
add_library(runtime_host STATIC Options.cpp SdlPlatform.cpp)
target_include_directories(runtime_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(runtime_host PUBLIC engine_core engine_render_backends PRIVATE SDL3::SDL3)
if(MSVC)
  target_compile_options(runtime_host PRIVATE /W4)
else()
  target_compile_options(runtime_host PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(runtime main.cpp)
target_link_libraries(runtime PRIVATE runtime_host)

# Which games the runtime contains is chosen here only. Until plugins exist,
# a game is linked into the executable (its registrations run before main);
# a plugin loader will later load it at run time instead. A game's assets
# (its METROV_ASSETS_DIR property) are copied into assets/ next to the runtime.
foreach(game demo_game playground_game)
  if(TARGET ${game})
    target_link_libraries(runtime PRIVATE ${game})
    get_target_property(assets ${game} METROV_ASSETS_DIR)
    if(assets)
      add_custom_command(TARGET runtime POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${assets} $<TARGET_FILE_DIR:runtime>/assets)
    endif()
  endif()
endforeach()
