#pragma once

#include <curses.h>

#include "Engine/Input/Keys.hpp"

/**
 * @file
 * @brief The terminal, through curses: the Sokoban's only "renderer" and
 *        "input". A service, given by the runtime (sokoban::install).
 *
 * Systems only draw and read keys when this service is there, so the same
 * systems can run without a terminal (in the editor's Play, for example):
 * the game logic runs, nothing is drawn.
 *
 * curses starts on first use, not when the service is created, so the
 * messages printed while the level loads stay readable.
 */
namespace sokoban {
    class Terminal {
        public:
            Terminal() = default;
            ~Terminal() {
                if (_started)
                    endwin();   // gives the terminal back as it was
            }
            Terminal(const Terminal&) = delete;
            Terminal& operator=(const Terminal&) = delete;

            /** @brief Starts curses (once): keys read one by one without waiting, no echo, no cursor. */
            void start() {
                if (_started)
                    return;
                initscr();
                raw();                  // keys one by one; Ctrl+C is a key too (no SIGINT): the game quits itself
                set_escdelay(25);       // Esc is read at once, not after curses' default second
                noecho();
                keypad(stdscr, TRUE);   // arrow keys as KEY_UP...
                nodelay(stdscr, TRUE);  // getch() does not wait: the engine sets the pace
                curs_set(0);
                _started = true;
            }

            /** @brief The next key pressed, or ERR when there is none. */
            int readKey() {
                start();
                return getch();
            }

        private:
            bool _started = false;
    };

    /** @brief The engine's Key for a key read from the terminal (a letter, an arrow, Esc...); Key::Unknown otherwise. */
    inline metrov::Key keyFromTerminal(int typed) {
        if (typed >= 'a' && typed <= 'z')
            return static_cast<metrov::Key>(static_cast<int>(metrov::Key::A) + (typed - 'a'));
        if (typed >= 'A' && typed <= 'Z')
            return static_cast<metrov::Key>(static_cast<int>(metrov::Key::A) + (typed - 'A'));
        if (typed >= '0' && typed <= '9')
            return static_cast<metrov::Key>(static_cast<int>(metrov::Key::Num0) + (typed - '0'));
        switch (typed) {
            case KEY_UP: return metrov::Key::Up;
            case KEY_DOWN: return metrov::Key::Down;
            case KEY_LEFT: return metrov::Key::Left;
            case KEY_RIGHT: return metrov::Key::Right;
            case 27: return metrov::Key::Escape;
            case ' ': return metrov::Key::Space;
            case '\n': case KEY_ENTER: return metrov::Key::Enter;
            case '\t': return metrov::Key::Tab;
            case KEY_BACKSPACE: case 127: return metrov::Key::Backspace;
            default: return metrov::Key::Unknown;
        }
    }
}
