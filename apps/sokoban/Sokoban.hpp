#pragma once

#include "Engine/Engine.hpp"
#include "Engine/Game/GameCatalog.hpp"
#include "sokoban/Components.hpp"
#include "sokoban/Systems.hpp"
#include "sokoban/Terminal.hpp"

/**
 * @file
 * @brief The Sokoban game: its components and systems (included here), and how
 *        it prepares the Engine.
 *
 * Registered with E_GAME: a generic program (the runtime) finds it in the
 * GameCatalog and calls install() without naming the game. Compiled into the
 * program by Sokoban.cpp (the sokoban_game OBJECT library); a plugin will later
 * register the same way when its shared library is loaded.
 */
namespace sokoban {
    /** @brief Adds the Sokoban's services to the engine: the terminal it draws on and reads keys from. */
    inline void install(metrov::Engine& engine) {
        engine.addService<Terminal>();
    }
}

E_GAME(sokoban, sokoban::install)
