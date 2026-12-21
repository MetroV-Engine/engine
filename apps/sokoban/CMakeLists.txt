# sokoban_game: a small Sokoban in the terminal, to show how the engine runs a
# game made of data (a scene file) and systems. See README.md.
#
# curses is a prerequisite of the Sokoban only, not a dependency of the
# project: without it, the Sokoban is skipped and the rest builds.
find_package(Curses QUIET)
if(NOT CURSES_FOUND)
  message(STATUS "Sokoban skipped: curses not found (see apps/sokoban/README.md)")
  return()
endif()

# An OBJECT library: every object file is linked into the program that uses
# it, none is dropped. Sokoban.cpp compiles the game's registrations (E_REFLECT,
# E_SYSTEM, E_GAME), which nothing in that program references by name.
# Later, the same sources become a shared library loaded as a plugin.
add_library(sokoban_game OBJECT Sokoban.cpp)
# Includes are written from apps/: #include "sokoban/Sokoban.hpp".
target_include_directories(sokoban_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CURSES_INCLUDE_DIRS})
target_link_libraries(sokoban_game PUBLIC engine_core ${CURSES_LIBRARIES})
