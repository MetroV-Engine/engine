#include "Engine/Input/Input.hpp"

#include <cstddef>

namespace metrov {
    void Input::press(uint8_t& state) {
        if (state & Down)
            return;   // already held: a repeat, not a new press
        state = static_cast<uint8_t>((state & Released) | Down | Pressed);   // a new press shows the key again
    }

    void Input::release(uint8_t& state) {
        if ((state & Down) == 0)
            return;
        state = static_cast<uint8_t>((state & ~Down) | Released);   // stays consumed until pressed again
    }

    uint8_t Input::keyState(Key key) const {
        const auto index = static_cast<std::size_t>(key);
        return key == Key::Unknown || index >= KeyCount ? 0 : _keys[index];
    }

    uint8_t Input::buttonState(MouseButton button) const {
        const auto index = static_cast<std::size_t>(button);
        return index >= MouseButtonCount ? 0 : _buttons[index];
    }

    uint8_t* Input::keySlot(Key key) {
        const auto index = static_cast<std::size_t>(key);
        return key == Key::Unknown || index >= KeyCount ? nullptr : &_keys[index];
    }

    uint8_t* Input::buttonSlot(MouseButton button) {
        const auto index = static_cast<std::size_t>(button);
        return index >= MouseButtonCount ? nullptr : &_buttons[index];
    }

    void Input::consume(Key key) {
        if (uint8_t* state = keySlot(key))
            *state |= Consumed;
    }

    void Input::consume(MouseButton button) {
        if (uint8_t* state = buttonSlot(button))
            *state |= Consumed;
    }

    void Input::apply(const KeyInput& event) {
        if (uint8_t* state = keySlot(event.key))
            event.pressed ? press(*state) : release(*state);
    }

    void Input::apply(const MouseButtonInput& event) {
        if (uint8_t* state = buttonSlot(event.button))
            event.pressed ? press(*state) : release(*state);
    }

    void Input::beginFrame() {
        for (uint8_t& state : _keys)
            state &= static_cast<uint8_t>(Down | Consumed);
        for (uint8_t& state : _buttons)
            state &= static_cast<uint8_t>(Down | Consumed);
    }

    void Input::clear() {
        _keys.fill(0);
        _buttons.fill(0);
    }
}
