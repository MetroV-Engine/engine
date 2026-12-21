#include <boost/ut.hpp>

#include "Engine/Input/Input.hpp"

using namespace boost::ut;
using namespace metrov;

namespace {
    void press(Input& input, Key key) { input.apply(KeyInput{key, true}); }
    void release(Input& input, Key key) { input.apply(KeyInput{key, false}); }
    void press(Input& input, MouseButton button) { input.apply(MouseButtonInput{button, true}); }
    void release(Input& input, MouseButton button) { input.apply(MouseButtonInput{button, false}); }
}

void run_input_tests() {
    // ---- a new Input

    "a new Input has nothing down, pressed or released"_test = [] {
        const Input input;
        expect(!input.isDown(Key::A));
        expect(!input.wasPressed(Key::Space));
        expect(!input.wasReleased(Key::Escape));
        expect(!input.isDown(MouseButton::Left));
        expect(input.mousePosition().x == 0.0_f);
        expect(input.mousePosition().y == 0.0_f);
    };

    // ---- keys: apply

    "a press puts the key down and pressed this frame"_test = [] {
        Input input;
        press(input, Key::A);
        expect(input.isDown(Key::A));
        expect(input.wasPressed(Key::A));
        expect(!input.wasReleased(Key::A));
        expect(!input.isDown(Key::B));   // only that key
    };

    "a release puts the key up and released this frame"_test = [] {
        Input input;
        press(input, Key::A);
        input.beginFrame();
        release(input, Key::A);
        expect(!input.isDown(Key::A));
        expect(!input.wasPressed(Key::A));
        expect(input.wasReleased(Key::A));
    };

    "a key tapped within one frame is pressed and released, not down"_test = [] {
        Input input;
        press(input, Key::Space);
        release(input, Key::Space);
        expect(input.wasPressed(Key::Space));
        expect(input.wasReleased(Key::Space));
        expect(!input.isDown(Key::Space));
    };

    "a key released then pressed again within one frame is down, pressed and released"_test = [] {
        Input input;
        press(input, Key::A);
        input.beginFrame();
        release(input, Key::A);
        press(input, Key::A);
        expect(input.isDown(Key::A));
        expect(input.wasPressed(Key::A));
        expect(input.wasReleased(Key::A));
    };

    "a press of a key already down changes nothing"_test = [] {
        Input input;
        press(input, Key::A);
        input.beginFrame();
        press(input, Key::A);   // a repeat
        expect(input.isDown(Key::A));
        expect(!input.wasPressed(Key::A));
    };

    "a release of a key that is up changes nothing"_test = [] {
        Input input;
        release(input, Key::A);
        expect(!input.isDown(Key::A));
        expect(!input.wasReleased(Key::A));
    };

    "Key::Unknown and out-of-range keys are ignored and never down"_test = [] {
        Input input;
        press(input, Key::Unknown);
        press(input, Key::Count);
        press(input, static_cast<Key>(250));
        expect(!input.isDown(Key::Unknown));
        expect(!input.wasPressed(Key::Count));
        expect(!input.isDown(static_cast<Key>(250)));
        input.consume(Key::Count);   // no crash
        input.consume(Key::Unknown);
    };

    "every key of the enum can be held"_test = [] {
        Input input;
        press(input, Key::A);
        press(input, Key::RightAlt);   // the last key
        expect(input.isDown(Key::A));
        expect(input.isDown(Key::RightAlt));
    };

    // ---- beginFrame

    "beginFrame keeps a held key down and forgets its press"_test = [] {
        Input input;
        press(input, Key::D);
        input.beginFrame();
        expect(input.isDown(Key::D));
        expect(!input.wasPressed(Key::D));
        input.beginFrame();
        expect(input.isDown(Key::D));   // held across frames
    };

    "beginFrame forgets a release"_test = [] {
        Input input;
        press(input, Key::D);
        release(input, Key::D);
        input.beginFrame();
        expect(!input.wasReleased(Key::D));
        expect(!input.wasPressed(Key::D));
        expect(!input.isDown(Key::D));
    };

    "beginFrame keeps the mouse position"_test = [] {
        Input input;
        input.apply(MouseMoved{10.0f, 20.0f});
        input.beginFrame();
        expect(input.mousePosition().x == 10.0_f);
    };

    // ---- mouse

    "mouse buttons go down, up and tap like keys"_test = [] {
        Input input;
        press(input, MouseButton::Left);
        expect(input.isDown(MouseButton::Left));
        expect(input.wasPressed(MouseButton::Left));
        expect(!input.isDown(MouseButton::Right));
        input.beginFrame();
        release(input, MouseButton::Left);
        expect(input.wasReleased(MouseButton::Left));
        expect(!input.isDown(MouseButton::Left));
        press(input, MouseButton::X2);
        release(input, MouseButton::X2);
        expect(input.wasPressed(MouseButton::X2));
        expect(input.wasReleased(MouseButton::X2));
    };

    "a mouse button and a key are separate"_test = [] {
        Input input;
        press(input, MouseButton::Left);
        expect(!input.isDown(Key::A));   // Key::A and MouseButton::Left are not the same slot
    };

    "out-of-range mouse buttons are ignored"_test = [] {
        Input input;
        press(input, MouseButton::Count);
        press(input, static_cast<MouseButton>(200));
        expect(!input.isDown(MouseButton::Count));
        expect(!input.wasPressed(static_cast<MouseButton>(200)));
        input.consume(MouseButton::Count);   // no crash
    };

    "the mouse position is the last move"_test = [] {
        Input input;
        input.apply(MouseMoved{1.0f, 2.0f});
        input.apply(MouseMoved{-5.5f, 300.0f});   // outside the window: kept as is
        expect(input.mousePosition().x == -5.5_f);
        expect(input.mousePosition().y == 300.0_f);
    };

    // ---- consume

    "a consumed key is up for every read until it is pressed again"_test = [] {
        Input input;
        press(input, Key::Space);
        input.consume(Key::Space);
        expect(!input.isDown(Key::Space));
        expect(!input.wasPressed(Key::Space));
        input.beginFrame();
        expect(!input.isDown(Key::Space));   // still held, still hidden
        release(input, Key::Space);
        expect(!input.wasReleased(Key::Space));   // its release is hidden too
        input.beginFrame();
        press(input, Key::Space);
        expect(input.isDown(Key::Space));   // a new press shows it again
        expect(input.wasPressed(Key::Space));
    };

    "consume hides only that key"_test = [] {
        Input input;
        press(input, Key::A);
        press(input, Key::B);
        input.consume(Key::A);
        expect(!input.isDown(Key::A));
        expect(input.isDown(Key::B));
    };

    "a consumed mouse button is up until pressed again"_test = [] {
        Input input;
        press(input, MouseButton::Left);
        input.consume(MouseButton::Left);
        expect(!input.wasPressed(MouseButton::Left));
        expect(!input.isDown(MouseButton::Left));
        release(input, MouseButton::Left);
        input.beginFrame();
        press(input, MouseButton::Left);
        expect(input.wasPressed(MouseButton::Left));
    };

    "consume on a key that is up hides nothing after its next press"_test = [] {
        Input input;
        input.consume(Key::E);
        press(input, Key::E);
        expect(input.wasPressed(Key::E));
    };

    "consume after a tap hides the tap"_test = [] {
        Input input;
        press(input, Key::E);
        release(input, Key::E);
        input.consume(Key::E);
        expect(!input.wasPressed(Key::E));
        expect(!input.wasReleased(Key::E));
    };

    // ---- clear

    "clear releases everything without a release this frame"_test = [] {
        Input input;
        press(input, Key::A);
        press(input, MouseButton::Right);
        input.apply(MouseMoved{4.0f, 5.0f});
        input.clear();
        expect(!input.isDown(Key::A));
        expect(!input.wasPressed(Key::A));
        expect(!input.wasReleased(Key::A));
        expect(!input.isDown(MouseButton::Right));
        expect(input.mousePosition().x == 4.0_f);   // the mouse stays where it is
    };

    "clear forgets what was consumed"_test = [] {
        Input input;
        press(input, Key::A);
        input.consume(Key::A);
        input.clear();
        press(input, Key::A);
        expect(input.isDown(Key::A));
    };

    "clear on a new Input changes nothing"_test = [] {
        Input input;
        input.clear();
        expect(!input.isDown(Key::A));
    };
}
