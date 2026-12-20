# The playground game: a level (scenes/level.json) of ECS components, run by
# systems and drawn by draw systems found by name (E_SYSTEM, E_DRAW_SYSTEM).
#  - playground_game: the game itself (components, systems, draw systems,
#    E_GAME), with no editor, no ImGui and no SDL; the runtime links it too;
#  - playground: the executable opening the editor on the level (GUI only).
file(GLOB_RECURSE PLAYGROUND_GAME_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Components/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Input/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Systems/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Rendering/*.cpp)

# An OBJECT library, like demo_game: every object file is linked into the
# program that uses it. With a STATIC library the linker would drop the
# registrations, which nothing references by name.
add_library(playground_game OBJECT Playground.cpp ${PLAYGROUND_GAME_SOURCES})
target_include_directories(playground_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(playground_game PUBLIC engine_core)
# Where its assets are: a program that runs the game (the runtime) copies them next to itself.
set_property(TARGET playground_game PROPERTY METROV_ASSETS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/assets)

function(playground_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()
playground_warnings(playground_game)

# The executable needs the editor: built with ENGINE_BUILD_GUI.
if(ENGINE_BUILD_GUI)
  add_executable(playground main.cpp GameView/GameView.cpp)
  target_link_libraries(playground PRIVATE playground_game engine_editor engine_platform_sdl)
  playground_warnings(playground)
  # Assets and the level live next to the binary: the code resolves them from there, never from the working directory.
  add_custom_command(TARGET playground POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/assets $<TARGET_FILE_DIR:playground>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/scenes $<TARGET_FILE_DIR:playground>/scenes)
endif()
