# runtime: runs a game (folder or project.json) or a scene file with the engine, without the editor.
#   ./build/<preset>/runtime <game folder | project.json | scene file> [--fps N] [--backend=bgfx|sdl] [--size WxH]
# Its main names no game: it installs the game the project names, found in the
# GameCatalog (the games linked below); a scene file alone installs none.

# What the runtime is made of, apart from main (tested in tests/Runtime): its
# command line. Its window comes from the SDL3 platform layer (engine_platform_sdl).
add_library(runtime_host STATIC Options.cpp)
target_include_directories(runtime_host PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(runtime_host PUBLIC engine_platform_sdl)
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
foreach(game sokoban_game playground_game)
  if(TARGET ${game})
    target_link_libraries(runtime PRIVATE ${game})
    get_target_property(assets ${game} METROV_ASSETS_DIR)
    if(assets)
      add_custom_command(TARGET runtime POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${assets} $<TARGET_FILE_DIR:runtime>/assets)
    endif()
  endif()
endforeach()
