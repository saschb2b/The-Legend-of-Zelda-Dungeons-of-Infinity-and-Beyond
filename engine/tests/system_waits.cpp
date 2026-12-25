// Tries what a press does while the game waits for its next step (App::linger): the program sees it once, the game never does, and whatever was held
// down before goes on as if nothing had been.
#include <functional>

#include "tests/system_devices.h"

using namespace beyond;

namespace {

// As the program does it for each picture without a step. True if somebody has pressed something.
bool is_pressed(Program& program) {
    take_events(program.window, program.input);
    return program.input.take_press();
}

// One of the things that can be pressed, and what the game sees of it.
struct Thing {
    std::string name;
    std::function<void(bool)> press;
    std::function<bool()> down, pressed, released;
    bool taps = true;  // a quick tap between two pictures is seen, too
};

void check_thing(Program& program, const Thing& thing) {
    const auto say = [&](const char* what) { return thing.name + ": " + what; };
    const auto is_at_rest = [&] { return !thing.down() && !thing.pressed() && !thing.released(); };
    for (int i = 0; i < 3; i++) program.step();
    check(!is_pressed(program), say("nobody has touched it"));
    thing.press(true);
    check(is_pressed(program), say("a press is seen"));
    check(!is_pressed(program), say("only once"));
    bool is_quiet = true;
    for (int i = 0; i < 3; i++) program.step(), is_quiet = is_quiet && is_at_rest();
    thing.press(false);
    for (int i = 0; i < 3; i++) program.step(), is_quiet = is_quiet && is_at_rest();
    check(is_quiet, say("the game has none of it, however long it is held"));

    thing.press(true);
    program.step();
    const bool is_down = thing.down(), is_first_there = !thing.pressed();  // on this device, see Input::follow_hand
    program.step();
    check(is_down && thing.down() && thing.pressed() == is_first_there, say("the next press counts"));
    check(!is_pressed(program), say("what is held down before is no press"));
    program.step();
    check(thing.down() && !thing.pressed() && !thing.released(), say("and goes on"));
    thing.press(false);
    check(!is_pressed(program), say("nor is it one to let it go"));
    program.step();
    check(!thing.down() && thing.released(), say("which the game sees"));
    program.step();
    if (!thing.taps) return;

    thing.press(true);
    thing.press(false);
    check(is_pressed(program), say("a quick tap is seen, too"));
    program.step();
    check(is_at_rest(), say("and the game has none of it"));
    thing.press(true);
    program.step();
    program.step();
    thing.press(false);
    thing.press(true);
    check(is_pressed(program), say("to let go and press again is a press"));
    program.step();
    check(!thing.down() && !thing.pressed() && thing.released(), say("of which the game sees only that it was let go"));
    thing.press(false);
    program.step();
    check(is_at_rest(), say("at rest"));
}

Thing key(Program& program, SDL_Scancode place, int number) {
    const Keyboard& keys = program.input.keyboard;
    return {"key " + std::to_string(number), [=](bool down) { send_key(place, down); }, [&keys, number] { return keys.down(number); },
            [&keys, number] { return keys.pressed(number); }, [&keys, number] { return keys.released(number); }};
}

void send_mouse(bool down) {
    SDL_Event event{};
    event.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = event.button.y = 5;
    SDL_PushEvent(&event);
}

void check_keys_and_mouse(Program& program) {
    check_thing(program, key(program, SDL_SCANCODE_Z, 'Z'));
    const Pointers& pointers = program.input.pointers;
    check_thing(program, {"the mouse", send_mouse, [&] { return pointers.down(0, Pointers::kLeft); }, [&] { return pointers.pressed(0, Pointers::kLeft); },
                          [&] { return pointers.released(0, Pointers::kLeft); }});
    const Keyboard& keys = program.input.keyboard;
    send_key(SDL_SCANCODE_RIGHT, true);
    program.step();
    program.step();
    send_key(SDL_SCANCODE_Z, true);
    check(is_pressed(program), "one key beside another one");
    program.step();
    check(keys.down(39) && !keys.pressed(39) && !keys.released(39) && !keys.down('Z'), "the one that was held before goes on");
    send_key(SDL_SCANCODE_RIGHT, false);
    send_key(SDL_SCANCODE_Z, false);
    program.step();
    send_key(SDL_SCANCODE_AC_BACK, true);
    send_key(SDL_SCANCODE_AC_BACK, false);
    check(is_pressed(program), "a phone goes back");
    program.step();
    check(!keys.pressed(27) && !program.input.anything_pressed(), "and the game does not");
}

// The buttons on the touch screen, which the game sees as a controller.
void check_touch(Program& program) {
    Input& input = program.input;
    const Controllers& controllers = input.controllers;
    const auto send = [&](SDL_FingerID number, Uint32 type, float x, float y) {
        SDL_Event event{};
        event.type = type;
        event.tfinger.fingerId = number;
        event.tfinger.x = x / static_cast<float>(program.window.whole_width());
        event.tfinger.y = y / static_cast<float>(program.window.whole_height());
        SDL_PushEvent(&event);
    };
    const auto lay = [&](SDL_FingerID number, Uint32 type, TouchControls::Control control, float across = 0, float down = 0) {
        const TouchControls::Shape& shape = input.touch.shape(control);
        send(number, type, shape.x + shape.width * (0.5f + across), shape.y + shape.height * (0.5f + down));
    };
    input.touch.show();
    program.step();
    check_thing(program, {"a finger on A", [&](bool down) { lay(1, down ? SDL_FINGERDOWN : SDL_FINGERUP, TouchControls::kA); },
                          [&] { return controllers.down(0, 32770); }, [&] { return controllers.pressed(0, 32770); },
                          [&] { return controllers.released(0, 32770); }});

    lay(1, SDL_FINGERDOWN, TouchControls::kPad, 0.35f);
    program.step();
    program.step();
    check(controllers.down(0, 32784) && !controllers.down(0, 32782), "a thumb on the pad");
    lay(1, SDL_FINGERMOTION, TouchControls::kPad, 0.3f, 0.3f);
    check(!is_pressed(program), "to roll it is no press");
    program.step();
    check(controllers.down(0, 32784) && !controllers.pressed(0, 32784) && controllers.pressed(0, 32782), "and he goes down as well");
    lay(2, SDL_FINGERDOWN, TouchControls::kA);
    check(is_pressed(program), "another finger is one");
    lay(2, SDL_FINGERMOTION, TouchControls::kB);
    program.step();
    program.step();
    check(controllers.down(0, 32784) && controllers.down(0, 32782), "the thumb goes on");
    check(!controllers.down(0, 32770) && !controllers.down(0, 32769), "and that finger does nothing, wherever it slides");
    lay(2, SDL_FINGERUP, TouchControls::kB);
    lay(2, SDL_FINGERDOWN, TouchControls::kA);
    program.step();
    check(controllers.pressed(0, 32770), "until it comes again");
    lay(2, SDL_FINGERUP, TouchControls::kA);
    lay(1, SDL_FINGERUP, TouchControls::kPad);
    program.step();

    send(1, SDL_FINGERDOWN, 320, 240);
    check(is_pressed(program), "a finger beside the buttons");
    program.step();
    check(!input.tapped_beside_buttons() && !input.anything_pressed(), "which the game does not see");
    send(1, SDL_FINGERUP, 320, 240);
    program.step();
    input.touch.hide();
    program.step();
    send(1, SDL_FINGERDOWN, 320, 240);
    check(is_pressed(program) && input.touch.shown(), "the first finger brings the buttons, and is a press");
    send(1, SDL_FINGERUP, 320, 240);
    program.step();
    input.touch.hide();
    program.step();
}

void send_window(SDL_WindowEventID what) {
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.event = static_cast<Uint8>(what);
    SDL_PushEvent(&event);
}

void check_focus(Program& program) {
    const Input& input = program.input;
    send_key(SDL_SCANCODE_RIGHT, true);
    program.step();
    program.step();
    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    check(is_pressed(program), "another window comes to the front");
    program.step();
    check(input.paused() && !input.focused() && input.keyboard.released(39), "the game is told as always");
    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    send_key(SDL_SCANCODE_RIGHT, false);
    program.step();
    program.step();  // window_has_focus() is late by one
    check(!input.paused() && input.focused() && !is_pressed(program), "and back again");
}

#if SDL_VERSION_ATLEAST(2, 24, 0)

void check_controller(Program& program) {
    const Controllers& controllers = program.input.controllers;
    const auto device = make_controller(5, "Fifth");
    program.step();
    const int slot = program.find("Fifth");
    if (slot < 0) return check(false, "there is no controller");
    const auto button = [&](const std::string& name, int number, std::function<void(bool)> press, bool taps = true) {
        return Thing{name, std::move(press), [&controllers, slot, number] { return controllers.down(slot, number); },
                     [&controllers, slot, number] { return controllers.pressed(slot, number); },
                     [&controllers, slot, number] { return controllers.released(slot, number); }, taps};
    };
    const auto turn = [&](int axis, int value) { device->axis(axis, value); };
    check_thing(program, button("START", 32778, [&](bool down) { device->button(SDL_CONTROLLER_BUTTON_START, down); }));
    check_thing(program, button("the pad", 32784, [&](bool down) { device->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, down); }));
    check_thing(program, button("a trigger", 32775, [&](bool down) { turn(SDL_CONTROLLER_AXIS_TRIGGERLEFT, down ? 32767 : 0); }, false));

    // The game looks where a stick is and knows no press of it.
    const auto pushed = [&] { return controllers.axis(slot, 32785); };
    program.step();
    turn(SDL_CONTROLLER_AXIS_LEFTX, 32767);
    check(is_pressed(program), "a stick is pushed");
    check(!is_pressed(program), "once");
    program.step();
    program.step();
    check(pushed() == 0, "for the game it is in the middle");
    turn(SDL_CONTROLLER_AXIS_LEFTX, 0);
    program.step();
    turn(SDL_CONTROLLER_AXIS_LEFTX, 32767);
    program.step();
    check(pushed() == 1, "until it was there");
    turn(SDL_CONTROLLER_AXIS_LEFTY, 32767);
    check(!is_pressed(program), "a stick that is held may turn");
    program.step();
    check(pushed() > 0.5 && controllers.axis(slot, 32786) > 0.5, "and leads on");

    device->button(SDL_CONTROLLER_BUTTON_START, true);
    check(is_pressed(program), "a button beside it");
    program.step();
    check(pushed() > 0.5 && !controllers.down(slot, 32778), "of which the game sees only the stick");
    device->button(SDL_CONTROLLER_BUTTON_START, false);
    turn(SDL_CONTROLLER_AXIS_LEFTX, 0);
    turn(SDL_CONTROLLER_AXIS_LEFTY, 0);
    program.step();

    device->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, true);
    program.step();
    program.step();
    device->button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, true);
    check(!is_pressed(program), "a thumb that rolls over the pad presses nothing");
    device->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, false);
    check(!is_pressed(program), "wherever it goes");
    program.step();
    check(controllers.pressed(slot, 32782) && !controllers.down(slot, 32784), "and he turns with it");
    device->button(SDL_CONTROLLER_BUTTON_DPAD_DOWN, false);
    check(!is_pressed(program), "it leaves the pad");
    device->button(SDL_CONTROLLER_BUTTON_DPAD_UP, true);
    check(is_pressed(program), "and what it does then is a press");
    program.step();
    check(!controllers.down(slot, 32781) && controllers.released(slot, 32782), "that the game does not see");
    device->button(SDL_CONTROLLER_BUTTON_DPAD_UP, false);
    program.step();
}

#endif

// What a test plays belongs to the steps, so none of it is lost.
void check_script() {
    Program program(false);
    program.input.controllers.add_script({{3, 0, 5}});
    program.steps = 0;
    for (int64_t step = 0; step < 7; step++) {
        check(!is_pressed(program), "a scripted press ends nothing before step " + std::to_string(step));
        program.step();
        check(program.input.controllers.pressed(0, 32769) == (step == 4) && program.input.controllers.down(0, 32769) == (step == 3 || step == 4),
              "and comes in step " + std::to_string(step));
    }
}

}  // namespace

int main() {
    ignore_real_controllers();
    {
        Program program(true);
        check_keys_and_mouse(program);
        check_touch(program);
        check_focus(program);
#if SDL_VERSION_ATLEAST(2, 24, 0)
        check_controller(program);
#endif
    }
    check_script();
    SDL_Quit();
    return result();
}
