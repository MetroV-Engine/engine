#pragma once

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "ECS/ECS.hpp"
#include "Engine/Components/Transform.hpp"
#include "Engine/Events/EngineEvents.hpp"
#include "Engine/Events/Events.hpp"
#include "Engine/Input/Input.hpp"
#include "Engine/Input/InputEvents.hpp"
#include "Engine/Services/Services.hpp"
#include "sokoban/Components.hpp"
#include "sokoban/Terminal.hpp"

/**
 * @file
 * @brief The Sokoban's logic, as systems. A level file lists them by name,
 *        in this order: TerminalInputSystem, InputSystem, MoveSystem,
 *        ProgressSystem, RenderSystem.
 *
 * Registered with E_SYSTEM here, in the header: a system only chosen by its
 * name is referenced by no code, so its registration must be compiled into
 * the executable (see the ECS README).
 */
namespace sokoban {
    /** @brief Boxes on a goal, out of all the boxes (a resource, written by ProgressSystem). */
    struct Progress {
        int placed = 0;
        int total = 0;
        bool solved() const { return total > 0 && placed == total; }
    };

    /** @brief A cell of the grid: x to the right, y downwards. */
    struct Cell {
        int x = 0;
        int y = 0;
    };

    /** @brief The cell of a Transform: its position, one unit per cell, rounded. */
    inline Cell cellOf(const metrov::Transform& transform) {
        return Cell{static_cast<int>(std::lround(transform.position.x)), static_cast<int>(std::lround(transform.position.y))};
    }

    /** @brief Puts a Transform on a cell. */
    inline void moveTo(metrov::Transform& transform, Cell cell) {
        transform.position = gfx::Vec2{static_cast<float>(cell.x), static_cast<float>(cell.y)};
    }

    namespace detail {
        // The entity at a cell with component T, or an invalid one.
        template<typename T>
        ECS::Entity findAt(ECS::Registry& world, int x, int y) {
            for (auto [entity, tag, transform] : world.view<T, metrov::Transform>()) {
                (void)tag;
                const Cell cell = cellOf(transform);
                if (cell.x == x && cell.y == y)
                    return entity;
            }
            return ECS::Entity{};
        }

        template<typename T>
        bool isAt(ECS::Registry& world, int x, int y) {
            return world.isAlive(findAt<T>(world, x, y));
        }
    }

    /**
     * @brief The Sokoban's source of input: reads the keys typed in its terminal
     *        and sends them as the engine's raw input events, as a window's
     *        platform does. Ctrl+C sends WindowCloseRequested, as SDL does.
     *
     * A terminal only tells which key was typed, never when it goes up: each
     * key is sent as pressed then released, a tap. The engine folds the
     * events into its Input at the start of the next step.
     */
    class TerminalInputSystem : public ECS::ISystem {
        public:
            void update(ECS::Registry& world, double) override {
                if (!metrov::hasService<Terminal>(world) || !metrov::hasService<metrov::Events<metrov::KeyInput>>(world))
                    return;   // no terminal (editor's Play): no input
                Terminal& terminal = metrov::getService<Terminal>(world);
                auto& keys = metrov::getService<metrov::Events<metrov::KeyInput>>(world);
                for (int typed = terminal.readKey(); typed != ERR; typed = terminal.readKey()) {
                    if (typed == CtrlC) {
                        if (metrov::hasService<metrov::Events<metrov::WindowCloseRequested>>(world))
                            metrov::getService<metrov::Events<metrov::WindowCloseRequested>>(world).send({});
                        continue;
                    }
                    const metrov::Key key = keyFromTerminal(typed);
                    if (key == metrov::Key::Unknown)
                        continue;
                    keys.send({key, true});
                    keys.send({key, false});
                }
            }
            const std::string name() const override { return "sokoban::TerminalInputSystem"; }

        private:
            static constexpr int CtrlC = 3;   // read as a key: the terminal is in raw mode
    };

    /**
     * @brief Reads the engine's Input: the arrows, WASD or ZQSD write the
     *        player's MoveIntent; Esc asks the engine to quit (AppExit).
     */
    class InputSystem : public ECS::ISystem {
        public:
            void update(ECS::Registry& world, double) override {
                if (!metrov::hasService<metrov::Input>(world))
                    return;
                const metrov::Input& input = metrov::getService<metrov::Input>(world);
                using metrov::Key;
                const auto pressed = [&input](std::initializer_list<Key> keys) {
                    for (const Key key : keys)
                        if (input.wasPressed(key))
                            return true;
                    return false;
                };
                int dx = 0;
                int dy = 0;
                if (pressed({Key::Up, Key::W, Key::Z}))
                    dy = -1;
                else if (pressed({Key::Down, Key::S}))
                    dy = 1;
                else if (pressed({Key::Left, Key::A, Key::Q}))
                    dx = -1;
                else if (pressed({Key::Right, Key::D}))
                    dx = 1;
                if (input.wasPressed(Key::Escape) && metrov::hasService<metrov::Events<metrov::AppExit>>(world))
                    metrov::getService<metrov::Events<metrov::AppExit>>(world).send({});
                for (auto [entity, player, intent] : world.view<Player, MoveIntent>()) {
                    (void)entity;
                    (void)player;
                    intent = MoveIntent{dx, dy};
                }
            }
            const std::string name() const override { return "sokoban::InputSystem"; }
    };

    /** @brief Applies the MoveIntent: moves the player, pushes a box; a wall or a second box blocks. */
    class MoveSystem : public ECS::ISystem {
        public:
            void update(ECS::Registry& world, double) override {
                for (auto [entity, player, transform, intent] : world.view<Player, metrov::Transform, MoveIntent>()) {
                    (void)entity;
                    (void)player;
                    const int dx = intent.dx;
                    const int dy = intent.dy;
                    intent = MoveIntent{};
                    if (dx == 0 && dy == 0)
                        continue;
                    const Cell from = cellOf(transform);
                    const int x = from.x + dx;
                    const int y = from.y + dy;
                    if (detail::isAt<Wall>(world, x, y))
                        continue;
                    const ECS::Entity box = detail::findAt<Box>(world, x, y);
                    if (world.isAlive(box)) {
                        const int bx = x + dx;
                        const int by = y + dy;
                        if (detail::isAt<Wall>(world, bx, by) || detail::isAt<Box>(world, bx, by))
                            continue;   // the box cannot move: neither can the player
                        moveTo(world.getComponent<metrov::Transform>(box), Cell{bx, by});
                    }
                    moveTo(transform, Cell{x, y});
                }
            }
            const std::string name() const override { return "sokoban::MoveSystem"; }
    };

    /** @brief Counts the boxes on a goal into the Progress resource. */
    class ProgressSystem : public ECS::ISystem {
        public:
            void init(ECS::Registry& world) override { world.setResource<Progress>(); }
            void update(ECS::Registry& world, double) override {
                Progress progress;
                for (auto [entity, box, transform] : world.view<Box, metrov::Transform>()) {
                    (void)entity;
                    (void)box;
                    ++progress.total;
                    const Cell cell = cellOf(transform);
                    if (detail::isAt<Goal>(world, cell.x, cell.y))
                        ++progress.placed;
                }
                world.getResource<Progress>() = progress;
            }
            const std::string name() const override { return "sokoban::ProgressSystem"; }
    };

    /** @brief Draws the level and the progress in the terminal. */
    class RenderSystem : public ECS::ISystem {
        public:
            void update(ECS::Registry& world, double) override {
                if (!metrov::hasService<Terminal>(world))
                    return;   // no terminal: nothing to draw on
                metrov::getService<Terminal>(world).start();
                erase();
                // Drawn in this order, each one over the previous: goals, walls, boxes, player.
                draw<Goal>(world, '.');
                draw<Wall>(world, '#');
                for (auto [entity, box, transform] : world.view<Box, metrov::Transform>()) {
                    (void)entity;
                    (void)box;
                    const Cell cell = cellOf(transform);
                    put(cell, detail::isAt<Goal>(world, cell.x, cell.y) ? '*' : '$');
                }
                for (auto [entity, player, transform] : world.view<Player, metrov::Transform>()) {
                    (void)entity;
                    (void)player;
                    const Cell cell = cellOf(transform);
                    put(cell, detail::isAt<Goal>(world, cell.x, cell.y) ? '+' : '@');
                }
                int bottom = 0;
                for (auto [entity, transform] : world.view<metrov::Transform>()) {
                    (void)entity;
                    bottom = std::max(bottom, cellOf(transform).y);
                }
                const Progress progress = world.hasResource<Progress>() ? world.getResource<Progress>() : Progress{};
                mvprintw(bottom + 3, Left, "Boxes on goals: %d / %d", progress.placed, progress.total);
                mvprintw(bottom + 4, Left, "%s",
                         progress.solved() ? "Solved! Press Esc to quit."
                                           : "Arrows (or WASD / ZQSD) to move, Esc to quit.");
                refresh();
            }
            const std::string name() const override { return "sokoban::RenderSystem"; }

        private:
            static constexpr int Top = 1;
            static constexpr int Left = 2;

            static void put(Cell cell, char glyph) {
                mvaddch(Top + cell.y, Left + cell.x, static_cast<chtype>(glyph));
            }

            template<typename T>
            static void draw(ECS::Registry& world, char glyph) {
                for (auto [entity, tag, transform] : world.view<T, metrov::Transform>()) {
                    (void)entity;
                    (void)tag;
                    put(cellOf(transform), glyph);
                }
            }
    };
}

E_SYSTEM(sokoban::TerminalInputSystem)
E_SYSTEM(sokoban::InputSystem)
E_SYSTEM(sokoban::MoveSystem)
E_SYSTEM(sokoban::ProgressSystem)
E_SYSTEM(sokoban::RenderSystem)
