#pragma once

#include <cstddef>
#include <exception>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "Engine/Rendering/IDrawSystem.hpp"

namespace metrov {
    /**
     * @brief Process-wide list of the draw systems that can be created from
     *        their name: the draw counterpart of ECS::SystemCatalog.
     *
     * A scene file lists its draw systems by name (the "drawSystems" block); the
     * code defines which ones exist. Draw systems are added by E_DRAW_SYSTEM
     * (automatically, before main) or by add().
     *
     * A draw system's registered name and its IDrawSystem::name() must be the
     * same string: create() refuses a draw system whose name() differs.
     *
     * Automatic registration relies on static initialisation, like E_SYSTEM: put
     * E_DRAW_SYSTEM in the draw system's header and include that header from a
     * .cpp of the executable, or link a static library with WHOLE_ARCHIVE.
     *
     * Not thread-safe: registrations happen before main, on one thread.
     */
    class DrawSystemCatalog {
        public:
            /** @brief Creates a new draw system; may return nullptr. */
            using Factory = std::function<std::unique_ptr<IDrawSystem>()>;

            DrawSystemCatalog(const DrawSystemCatalog&) = delete;
            DrawSystemCatalog& operator=(const DrawSystemCatalog&) = delete;

            /** @brief Returns the process-wide catalog. */
            [[nodiscard]] static DrawSystemCatalog& instance() {
                static DrawSystemCatalog catalog;
                return catalog;
            }

            /**
             * @brief Registers a factory under a name.
             * @return false (nothing registered) when the name is empty, the
             *         factory is empty or the name is already taken.
             */
            bool add(std::string name, Factory factory) {
                if (name.empty() || !factory || has(name))
                    return false;
                _factories.emplace(std::move(name), std::move(factory));
                return true;
            }

            /**
             * @brief Registers DrawSystem under a name, created with its default constructor.
             * @return false (nothing registered) when the name is empty or already taken.
             */
            template<typename DrawSystem>
            bool add(std::string name) {
                static_assert(std::is_base_of_v<IDrawSystem, DrawSystem>,
                    "DrawSystemCatalog::add: DrawSystem must derive from IDrawSystem");
                static_assert(std::is_default_constructible_v<DrawSystem>,
                    "DrawSystemCatalog::add: a draw system created from its name needs a default constructor");
                return add(std::move(name), [] { return std::make_unique<DrawSystem>(); });
            }

            /** @brief Checks whether a draw system is registered under this name. */
            [[nodiscard]] bool has(std::string_view name) const {
                return _factories.find(name) != _factories.end();
            }

            /**
             * @brief Creates the draw system registered under this name.
             * @return nullptr when the name is unknown, the factory returned
             *         nothing, or the draw system's name() differs (recorded in
             *         errors()). Exceptions of the factory propagate.
             */
            [[nodiscard]] std::unique_ptr<IDrawSystem> create(std::string_view name) const {
                const auto it = _factories.find(name);
                if (it == _factories.end())
                    return nullptr;
                std::unique_ptr<IDrawSystem> system = it->second();
                if (system && system->name() != name) {
                    appendError(name, "name() returns '" + system->name() + "'");
                    return nullptr;
                }
                return system;
            }

            /** @brief Every registered name, sorted (for the editor's list). */
            [[nodiscard]] std::vector<std::string> names() const {
                std::vector<std::string> result;
                result.reserve(_factories.size());
                for (const auto& [name, factory] : _factories)
                    result.push_back(name);
                return result;
            }

            /** @brief Number of registered draw systems. */
            [[nodiscard]] std::size_t size() const noexcept { return _factories.size(); }

            /**
             * @brief Failures of the automatic registration (E_DRAW_SYSTEM) and
             *        draw systems refused by create() because their name()
             *        differs, as "<Name>: <what>", in the order they happened.
             *        Each one was also written to std::cerr.
             */
            [[nodiscard]] const std::vector<std::string>& errors() const noexcept { return _errors; }

            /** @brief Records a failure and reports it on std::cerr, as "[draw systems] <Name>: <what>". */
            void recordError(std::string_view name, std::string_view what) { appendError(name, what); }

        private:
            DrawSystemCatalog() = default;

            // const: create() records a refused draw system; the error list is
            // diagnostics, not catalog state.
            void appendError(std::string_view name, std::string_view what) const {
                std::string message = std::string(name) + ": " + std::string(what);
                // Through std::cerr until the engine has a logger; <iostream>
                // makes it usable during static initialisation.
                std::cerr << "[draw systems] " << message << '\n';
                _errors.push_back(std::move(message));
            }

            std::map<std::string, Factory, std::less<>> _factories;
            mutable std::vector<std::string> _errors;
    };

    namespace draw_detail {
        /** @brief Specialized by E_DRAW_SYSTEM(T); holds the variable whose initialisation registers T. */
        template<typename T>
        struct DrawSystemRegistration;

        // Called by every E_DRAW_SYSTEM before main. Exceptions cannot leave:
        // they would abort the program before main.
        template<typename DrawSystem>
        bool registerDrawSystem(std::string_view name) noexcept {
            try {
                if (name.empty()) {
                    DrawSystemCatalog::instance().recordError(name, "a draw system needs a non-empty name");
                    return false;
                }
                if (!DrawSystemCatalog::instance().add<DrawSystem>(std::string(name))) {
                    DrawSystemCatalog::instance().recordError(name, "the name is already taken by another draw system");
                    return false;
                }
                return true;
            } catch (const std::exception& error) {
                DrawSystemCatalog::instance().recordError(name, error.what());
            } catch (...) {
                DrawSystemCatalog::instance().recordError(name, "unknown error");
            }
            return false;
        }
    }
}

/**
 * @brief Registers a draw system in the DrawSystemCatalog under its name,
 *        before main.
 *
 * Usage, at global scope, in the draw system's header, after the class:
 * @code
 * namespace game { class SpriteDraw : public metrov::IDrawSystem { ... }; }
 * E_DRAW_SYSTEM(game::SpriteDraw)
 * @endcode
 *
 * The name is the macro argument as written (see E_SYSTEM for the spelling
 * rules): write it exactly as IDrawSystem::name() returns it, qualified,
 * with no leading "::" and no spaces. The draw system must derive from
 * IDrawSystem and have a default constructor. A name taken twice is recorded
 * in DrawSystemCatalog::errors(), not thrown.
 */
#define E_DRAW_SYSTEM(...)                                                    \
    template<> struct metrov::draw_detail::DrawSystemRegistration<__VA_ARGS__> { \
        static inline const bool registered_ =                                \
            ::metrov::draw_detail::registerDrawSystem<__VA_ARGS__>(#__VA_ARGS__); \
    };
