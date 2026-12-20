#pragma once

#include <array>
#include <cstdint>

#include "Engine/Input/InputEvents.hpp"
#include "Engine/Input/Keys.hpp"
#include "Renderer/RendererTypes.hpp"

namespace metrov {
    /**
     * @brief The state of the keyboard and the mouse for the current frame:
     *        a service of every initialized Engine, read by the systems with
     *        getService<Input>(registry).
     *
     * Built from the raw input events (InputEvents.hpp): the Engine calls
     * beginFrame() then apply() for each new event at the start of every
     * step(). A host without an Engine (the editor's Viewport) does the same
     * itself.
     *
     * - isDown: held now. wasPressed / wasReleased: went down / up during this
     *   frame (both can be true for a key tapped within one frame).
     * - consume(): the key is seen as up by every read until it is pressed
     *   again, for example a HUD that takes a click so the game does not see it.
     *   Optional: nothing is hidden unless a system asks.
     * - Key::Unknown and values out of range are never down, and are ignored
     *   by apply().
     */
    class Input {
        public:
            /** @brief Held down now (false when consumed). */
            [[nodiscard]] bool isDown(Key key) const { return visible(keyState(key), Down); }
            /** @brief Went down during this frame (false when consumed). */
            [[nodiscard]] bool wasPressed(Key key) const { return visible(keyState(key), Pressed); }
            /** @brief Went up during this frame (false when consumed). */
            [[nodiscard]] bool wasReleased(Key key) const { return visible(keyState(key), Released); }

            /** @copydoc isDown(Key) const */
            [[nodiscard]] bool isDown(MouseButton button) const { return visible(buttonState(button), Down); }
            /** @copydoc wasPressed(Key) const */
            [[nodiscard]] bool wasPressed(MouseButton button) const { return visible(buttonState(button), Pressed); }
            /** @copydoc wasReleased(Key) const */
            [[nodiscard]] bool wasReleased(MouseButton button) const { return visible(buttonState(button), Released); }

            /** @brief Last position of the mouse, in pixels of the window (origin top left); (0, 0) before any move. */
            [[nodiscard]] gfx::Vec2 mousePosition() const { return _mouse; }

            /** @brief Hides the key from every read until it is pressed again. */
            void consume(Key key);
            /** @copydoc consume(Key) */
            void consume(MouseButton button);

            /** @brief Applies a raw event: a press of a key already down, or a release of a key up, changes nothing. */
            void apply(const KeyInput& event);
            /** @copydoc apply(const KeyInput&) */
            void apply(const MouseButtonInput& event);
            /** @brief Moves the mouse. */
            void apply(const MouseMoved& event) { _mouse = gfx::Vec2{event.x, event.y}; }

            /** @brief Starts a frame: forgets this frame's presses and releases; what is held stays held. */
            void beginFrame();

            /**
             * @brief Releases everything at once, without any release this frame,
             *        and forgets what was consumed. The mouse keeps its position.
             *
             * For a source that stops listening (the editor's Viewport losing
             * the focus): no key stays held.
             */
            void clear();

        private:
            enum : uint8_t { Down = 1, Pressed = 2, Released = 4, Consumed = 8 };

            static bool visible(uint8_t state, uint8_t flag) { return (state & Consumed) == 0 && (state & flag) != 0; }
            static void press(uint8_t& state);
            static void release(uint8_t& state);

            uint8_t keyState(Key key) const;
            uint8_t buttonState(MouseButton button) const;
            uint8_t* keySlot(Key key);
            uint8_t* buttonSlot(MouseButton button);

            std::array<uint8_t, KeyCount> _keys{};
            std::array<uint8_t, MouseButtonCount> _buttons{};
            gfx::Vec2 _mouse{};
    };
}
