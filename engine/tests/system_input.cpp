// Tries keys, mouse, fingers and the focus with events as SDL sends them.
#include "tests/system_devices.h"

#include <tuple>

using namespace beyond;

namespace {

constexpr int kB = 32769, kA = 32770;  // as the game calls gp_face1 and gp_face2. On a controller that nobody knows A is the lower button

void send_text(const char* text) {
    SDL_Event event = make_event(SDL_TEXTINPUT);
    SDL_strlcpy(event.text.text, text, sizeof event.text.text);
    SDL_PushEvent(&event);
}

// A key has two numbers, one by what is written on it and one for its place.
void check_places(Program& program) {
    Keyboard& keys = program.input.keyboard;
    constexpr int kPlaces = Keyboard::kPlaces;
    const auto check_key = [&](SDL_Scancode place, SDL_Keycode written, int number, int at, const std::string& name) {
        send_key(place, written, true);
        program.step();
        int down = 0;
        for (int key = 2; key < 2 * kPlaces; key++) down += (key < 16 || key > 18) && keys.down(key);
        check(keys.pressed(number) && keys.pressed(at) && down == (number == at ? 1 : 2) && keys.key() == number, name);
        send_key(place, written, false);
        program.step();
        check(!keys.down(number) && !keys.down(at), name + ", let go");
    };
    check_key(SDL_SCANCODE_W, SDLK_w, 'W', kPlaces + 'W', "W on an American keyboard");
    check_key(SDL_SCANCODE_W, SDLK_z, 'Z', kPlaces + 'W', "Z is there on a French one");
    check_key(SDL_SCANCODE_Z, SDLK_w, 'W', kPlaces + 'Z', "and W beside X");
    check_key(SDL_SCANCODE_W, 0x446, 'W', kPlaces + 'W', "a Russian letter counts as the American one");
    check_key(SDL_SCANCODE_W, SDLK_COMMA, kPlaces + 'W', kPlaces + 'W', "Dvorak's comma has only a place");
    check_key(SDL_SCANCODE_SEMICOLON, SDLK_m, 'M', kPlaces + 186, "a letter where Americans have a sign");
    check_key(SDL_SCANCODE_1, SDLK_AMPERSAND, '1', kPlaces + '1', "digits lie in the same places everywhere");
    check_key(SDL_SCANCODE_UP, SDLK_UP, 38, kPlaces + 38, "an arrow");

    // From then on SDL says of a key that is held what is written there now.
    send_key(SDL_SCANCODE_W, SDLK_w, true);
    program.step();
    send_key(SDL_SCANCODE_W, SDLK_z, true);
    program.step();
    check(keys.down('W') && !keys.down('Z') && keys.down(kPlaces + 'W'), "somebody changes over to a French keyboard while W is held");
    send_key(SDL_SCANCODE_W, SDLK_z, false);
    program.step();
    check(!keys.down('W') && keys.released('W') && !keys.down('Z') && !keys.down(kPlaces + 'W'), "and lets go of it");
    send_key(SDL_SCANCODE_W, SDLK_z, true);
    program.step();
    check(!keys.down('W') && keys.pressed('Z'), "the next time it is Z");
    program.input.set_focus(false);
    program.input.set_focus(true);
    send_key(SDL_SCANCODE_W, SDLK_w, true);
    program.step();
    check(keys.pressed('W') && !keys.down('Z'), "and W again when they come back from another window");
    send_key(SDL_SCANCODE_W, SDLK_w, false);
    program.step();

    keys.set('D', true);
    program.step();
    check(keys.down('D') && keys.down(kPlaces + 'D') && keys.key() == 'D', "a test presses both, too");
    keys.set('D', false);
    program.step();

    check(keys.key_at(kPlaces + 'W') == 'W' && keys.key_at(kPlaces + 186) == 186 && keys.key_at(kPlaces + 38) == 38, "the key at a place");
    check_same(keys.name_at(kPlaces + 'W') + keys.name_at(kPlaces + '7') + keys.name_at(kPlaces + 191) + keys.name_at(kPlaces + 38), "W7/", "what is written there");
    check(keys.key_at(0) == 0 && keys.key_at(-5) == -5 && keys.name_at(100000).empty(), "no such place");
}

void check_keyboard(Program& program) {
    Keyboard& keys = program.input.keyboard;
    send_key(SDL_SCANCODE_F9, true);  // the first press of all lasts longer, see check_other_device()
    send_key(SDL_SCANCODE_F9, false);
    for (int i = 0; i < 3; i++) program.step();
    constexpr std::pair<SDL_Scancode, int> kNumbers[] = {
        {SDL_SCANCODE_A, 65}, {SDL_SCANCODE_Z, 90}, {SDL_SCANCODE_0, 48}, {SDL_SCANCODE_9, 57}, {SDL_SCANCODE_RETURN, 13},
        {SDL_SCANCODE_ESCAPE, 27}, {SDL_SCANCODE_SPACE, 32}, {SDL_SCANCODE_LEFT, 37}, {SDL_SCANCODE_UP, 38}, {SDL_SCANCODE_RIGHT, 39},
        {SDL_SCANCODE_DOWN, 40}, {SDL_SCANCODE_F1, 112}, {SDL_SCANCODE_F12, 123}, {SDL_SCANCODE_KP_0, 96}, {SDL_SCANCODE_KP_9, 105},
        {SDL_SCANCODE_BACKSPACE, 8}, {SDL_SCANCODE_TAB, 9}, {SDL_SCANCODE_DELETE, 46}, {SDL_SCANCODE_PAGEUP, 33},
        {SDL_SCANCODE_COMMA, 188},
    };
    for (const auto [place, number] : kNumbers) {
        const std::string name = "key " + std::to_string(number);
        send_key(place, true);
        program.step();
        check(keys.down(number) && keys.pressed(number) && keys.down(Keyboard::kAnyKey) && !keys.down(Keyboard::kNoKey), name + " down");
        check(keys.key() == number && keys.last_key() == number, name + " is the last one");
        send_key(place, false);
        program.step();
        check(!keys.down(number) && keys.released(number) && keys.key() == 0 && keys.last_key() == number, name + " up");
        program.step();
        check(keys.down(Keyboard::kNoKey) && !keys.down(Keyboard::kAnyKey), name + " at rest");
    }
    check_places(program);

    // Either side, and both.
    constexpr std::tuple<SDL_Scancode, int, int> kSides[] = {
        {SDL_SCANCODE_LSHIFT, 160, 16}, {SDL_SCANCODE_RSHIFT, 161, 16}, {SDL_SCANCODE_RCTRL, 163, 17}, {SDL_SCANCODE_LALT, 164, 18}};
    for (const auto [place, number, both] : kSides) {
        const std::string name = "key " + std::to_string(number) + " is also " + std::to_string(both);
        send_key(place, true);
        program.step();
        check(keys.down(number) && keys.pressed(both) && keys.key() == both, name);
        send_key(place, false);
        program.step();
        check(!keys.down(both), "key " + std::to_string(both) + " up");
    }

    send_text("a");
    send_text("\xc3\xbc");
    program.step();
    check_same(keys.typed(), "a\xc3\xbc", "typed");
    check_same(keys.last_character(), "\xc3\xbc", "the last character");
    program.step();
    check(keys.typed().empty() && keys.last_character() == "\xc3\xbc", "typed only counts for one step");
    send_key(SDL_SCANCODE_BACKSPACE, true);
    send_key(SDL_SCANCODE_BACKSPACE, false);
    program.step();
    check(keys.typed() == "\b" && keys.pressed(8), "the backspace key is a character too");
    program.step();

    send_key(SDL_SCANCODE_E, true);
    program.step();
    keys.release('E');
    check(!keys.down('E') && keys.released('E'), "a script lets a key go");
    send_key(SDL_SCANCODE_E, true);  // SDL repeats keys that are held
    program.step();
    check(!keys.down('E'), "until it is really let go");
    send_key(SDL_SCANCODE_E, false);
    send_key(SDL_SCANCODE_E, true);
    program.step();
    check(keys.pressed('E'), "and pressed again");
    program.input.clear();
    check(!keys.down('E') && !keys.released('E') && keys.last_key() == 0, "io_clear");
    program.step();
    check(!keys.down('E'), "the key stays cleared");
    send_key(SDL_SCANCODE_E, false);
    program.step();
    check(!keys.released('E'), "and its end is not seen");
    for (const int number : {-1, 255, 256, 100000}) check(!keys.down(number), "no such key");
}

// In how many steps the title would hear that something was pressed: while these keys go down one after the other, and up again from the last one on.
int count_presses(Program& program, const std::vector<SDL_Scancode>& keys, bool at_once = false) {
    int found = 0;
    const auto look = [&] {
        program.step();
        found += program.input.anything_pressed();
    };
    for (const SDL_Scancode key : keys) {
        send_key(key, true);
        if (!at_once || key == keys.back()) look();
    }
    for (size_t i = keys.size(); i-- > 0;) {
        send_key(keys[i], false);
        look();
    }
    look();
    return found;
}

// The title goes on with any key, but not with those that belong to the system.
void check_any_key(Program& program) {
    count_presses(program, {SDL_SCANCODE_Q});
    for (const SDL_Scancode key : {SDL_SCANCODE_Q, SDL_SCANCODE_7, SDL_SCANCODE_F5, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_TAB,
                                   SDL_SCANCODE_CAPSLOCK, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RCTRL, SDL_SCANCODE_APPLICATION, SDL_SCANCODE_LALT}) {
        check_same(count_presses(program, {key}), 1, "any key: " + std::to_string(key));
    }
    for (const SDL_Scancode key : {SDL_SCANCODE_PRINTSCREEN, SDL_SCANCODE_LGUI, SDL_SCANCODE_RGUI, SDL_SCANCODE_VOLUMEUP, SDL_SCANCODE_MUTE}) {
        check_same(count_presses(program, {key}), 0, "a key of the system: " + std::to_string(key));
    }
    for (const SDL_Scancode with : {SDL_SCANCODE_TAB, SDL_SCANCODE_RETURN, SDL_SCANCODE_F4, SDL_SCANCODE_PRINTSCREEN, SDL_SCANCODE_LSHIFT}) {
        check_same(count_presses(program, {SDL_SCANCODE_LALT, with}), 0, "Alt with " + std::to_string(with));
    }
    check_same(count_presses(program, {SDL_SCANCODE_LGUI, SDL_SCANCODE_D}), 0, "the logo with D");
    check_same(count_presses(program, {SDL_SCANCODE_LCTRL, SDL_SCANCODE_RALT}, true), 1, "Alt Gr, which Windows reports as two");
    check_same(count_presses(program, {SDL_SCANCODE_LALT, SDL_SCANCODE_LALT}, true), 1, "Alt that SDL repeats");
    send_key(SDL_SCANCODE_LALT, true);
    send_key(SDL_SCANCODE_LALT, false);
    int found = 0;
    for (int i = 0; i < 4; i++) program.step(), found += program.input.anything_pressed();
    check_same(found, 1, "Alt within one step");
}

void send_finger(Uint32 type, SDL_FingerID finger, float x, float y) {
    SDL_Event event = make_event(type);
    event.tfinger.fingerId = finger;
    event.tfinger.x = x;
    event.tfinger.y = y;
    SDL_PushEvent(&event);
}

void send_mouse(Uint32 type, Uint8 button, int x, int y) {
    SDL_Event event = make_event(type);
    if (type == SDL_MOUSEMOTION) {
        event.motion.x = x;
        event.motion.y = y;
        event.motion.xrel = 1;
    } else {
        event.button.button = button;
        event.button.x = x;
        event.button.y = y;
    }
    SDL_PushEvent(&event);
}

void send_wheel(int turns) {
    SDL_Event event = make_event(SDL_MOUSEWHEEL);
    event.wheel.y = turns;
    SDL_PushEvent(&event);
}

void check_pointers(Program& program) {
    const Pointers& pointers = program.input.pointers;
    const auto at = [&](int pointer, float x, float y) { return pointers.x(pointer) == x && pointers.y(pointer) == y; };
    send_mouse(SDL_MOUSEMOTION, 0, 100, 50);
    program.step();
    check(at(0, 100, 50) && program.input.mouse_in_use(), "the mouse moves");
    check(pointers.down(0, Pointers::kNone) && !pointers.down(0, Pointers::kAny) && pointers.button() == 0, "no button");
    constexpr std::pair<Uint8, int> kButtons[] = {
        {SDL_BUTTON_LEFT, 1}, {SDL_BUTTON_RIGHT, 2}, {SDL_BUTTON_MIDDLE, 3}, {SDL_BUTTON_X1, 4}, {SDL_BUTTON_X2, 5}};
    for (const auto [button, number] : kButtons) {
        const std::string name = "mouse button " + std::to_string(number);
        send_mouse(SDL_MOUSEBUTTONDOWN, button, 10 * number, 20);
        program.step();
        check(pointers.pressed(0, number) && pointers.pressed(0, Pointers::kAny) && program.input.anything_pressed(), name + " pressed");
        check(!pointers.down(0, Pointers::kNone), name + " is not nothing");
        check(pointers.button() == number && pointers.x(0) == static_cast<float>(10 * number), name + " where it is");
        send_mouse(SDL_MOUSEBUTTONUP, button, 10 * number, 20);
        program.step();
        check(pointers.released(0, number) && !pointers.down(0, Pointers::kAny), name + " released");
    }
    check(program.input.clicks(), "a click was the last thing that somebody has pressed");
    program.step();
    send_wheel(1);
    program.step();
    check(pointers.wheel_up() && !pointers.wheel_down() && !program.input.anything_pressed(), "wheel up");
    send_wheel(-2);
    program.step();
    check(!pointers.wheel_up() && pointers.wheel_down(), "wheel down");
    program.step();
    check(!pointers.wheel_up() && !pointers.wheel_down(), "wheel at rest");
    send_key(SDL_SCANCODE_A, true);
    send_key(SDL_SCANCODE_A, false);
    program.step();
    check(!program.input.mouse_in_use() && !program.input.clicks(), "the hand is at the keyboard");

    // The first touch brings up the buttons for the screen and is nothing else. From then on the game has 640 x 360 pixels in the
    // middle of the window, and its places count from there.
    send_finger(SDL_FINGERDOWN, 5, 0.5f, 0.5f);
    program.step();
    check(program.input.touch.shown() && !pointers.down(0, Pointers::kLeft) && program.input.anything_pressed(), "the first touch");
    send_finger(SDL_FINGERUP, 5, 0.5f, 0.5f);
    program.step();
    check(!pointers.released(0, Pointers::kLeft) && program.window.width() == 640 && program.window.height() == 360, "the game's part");

    // Fingers with any numbers. 1 is the far end of the window.
    send_finger(SDL_FINGERDOWN, 900, 0.5f, 0.25f);
    send_finger(SDL_FINGERDOWN, -7, 0.25f, 0.5f);
    program.step();
    check(at(0, 320, 60) && at(1, 160, 180), "two fingers");
    check(pointers.pressed(0, Pointers::kLeft) && pointers.pressed(1, Pointers::kLeft), "both touch");
    check(!pointers.down(2, Pointers::kLeft), "a third one does not");
    send_finger(SDL_FINGERUP, 900, 0.5f, 0.25f);
    send_finger(SDL_FINGERMOTION, -7, 0.75f, 0.5f);
    program.step();
    check(pointers.released(0, Pointers::kLeft) && pointers.down(1, Pointers::kLeft) && at(1, 480, 180), "one leaves, the other moves");
    send_finger(SDL_FINGERDOWN, 901, 0, 0);
    send_finger(SDL_FINGERUP, 901, 0, 0);
    program.step();
    check(pointers.pressed(0, Pointers::kLeft) && at(0, 0, -60), "a short touch with the next finger");
    for (int finger = 0; finger < 20; finger++) send_finger(SDL_FINGERDOWN, 1000 + finger, 0.5f, 0.5f);
    program.step();
    int touching = 0;
    for (int i = 0; i < Pointers::kPointers; i++) touching += pointers.down(i, Pointers::kLeft);
    check_same(touching, Pointers::kPointers, "more fingers than there is room for");
    for (int finger = 0; finger < 20; finger++) send_finger(SDL_FINGERUP, 1000 + finger, 0.5f, 0.5f);
    send_finger(SDL_FINGERUP, -7, 0.5f, 0.5f);
    program.step();
    program.step();
    for (int i = -1; i <= Pointers::kPointers; i++) {
        check(!pointers.down(i, Pointers::kLeft) && pointers.down(i, Pointers::kNone), "all fingers are gone");
    }
}

// Fingers and clicks on what a page shows, which asks while it is drawn.
void check_taps(Program& program) {
    Pointers& pointers = program.input.pointers;
    const auto take = [&](double x, double y, double width, double height) { return pointers.take_tap(x, y, width, height); };
    send_key(SDL_SCANCODE_A, true);
    send_key(SDL_SCANCODE_A, false);
    program.step();
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 100, 50);
    send_mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 100, 50);
    program.step();
    check(take(0, 0, 640, 480) < 0 && program.input.mouse_in_use() && program.input.tapped_beside_buttons(), "a click while the pointer is hidden shows it");
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 100, 50);
    program.step();
    program.step();
    check(take(101, 0, 100, 100) < 0 && take(0, 0, 100, 100) < 0 && take(90, 51, 20, 20) < 0, "the next one, beside three things");
    check(take(90, 50, 40, 1) == 0.25, "a quarter of the way across the one it came to, a step later");
    check(take(0, 0, 640, 480) < 0, "nobody else gets it");
    program.step();
    check(take(0, 0, 640, 480) < 0, "nor does it come again while the button is held");
    send_mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 100, 50);
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 100, 50);
    program.step();
    check(take(0, 0, 640, 480) < 0, "the right button is none");
    send_mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 100, 50);
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 100, 50);
    program.step();
    pointers.end_picture();
    check(take(0, 0, 640, 480) < 0 && pointers.picture() == 1, "it goes with the picture");
    send_mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 100, 50);
    program.step();
    send_finger(SDL_FINGERDOWN, 5, 0.5f, 0.5f);
    send_finger(SDL_FINGERUP, 5, 0.5f, 0.5f);
    program.step();
    check(take(-1000, -1000, 9000, 9000) < 0, "a finger that brings the buttons of the screen");
    send_finger(SDL_FINGERDOWN, 5, 0.5f, 0.25f);
    send_finger(SDL_FINGERUP, 5, 0.5f, 0.25f);
    program.step();
    check(take(320, 60, 10, 10) == 0, "one beside them, in the game's part of the window");

    // A list that can be pulled wants to know where the finger goes.
    program.step();
    send_finger(SDL_FINGERDOWN, 5, 0.5f, 0.25f);
    program.step();
    check(pointers.catch_tap(0, 0, 100, 100) < 0, "none has come there");
    const int pointer = pointers.catch_tap(320, 60, 10, 10);
    check(pointer == 0 && take(-1000, -1000, 9000, 9000) < 0, "whoever follows it has it alone");
    send_finger(SDL_FINGERMOTION, 5, 0.5f, 0.3f);
    program.step();
    check(pointers.down(pointer, Pointers::kLeft) && pointers.y(pointer) == 84 && take(-1000, -1000, 9000, 9000) < 0, "it moves and is no tap");
    send_finger(SDL_FINGERUP, 5, 0.5f, 0.3f);
    program.step();
    pointers.give_tap(320, 60);
    check(!pointers.down(pointer, Pointers::kLeft) && take(320, 60, 10, 10) == 0, "it was one after all");
    program.input.touch.hide();
    program.step();
}

// A finger on one of the buttons, `across` and `down` from its middle.
void send_finger(const Program& program, Uint32 type, SDL_FingerID number, TouchControls::Control control, float across = 0, float down = 0) {
    const TouchControls::Shape& shape = program.input.touch.shape(control);
    const float x = shape.x + shape.width * (0.5f + across), y = shape.y + shape.height * (0.5f + down);
    const float width = static_cast<float>(program.window.whole_width()), height = static_cast<float>(program.window.whole_height());
    send_finger(type, number, x / width, y / height);
}

// The buttons on the touch screen, which the game sees as a controller.
void check_touch_controls(Program& program) {
    Input& input = program.input;
    const Controllers& controllers = input.controllers;
    const auto finger = [&](Uint32 type, SDL_FingerID number, TouchControls::Control control, float across = 0, float down = 0) {
        send_finger(program, type, number, control, across, down);
    };
    input.touch.hide();
    program.step();
    check(!controllers.connected(0) && program.window.height() == 480, "without a touch there is no such controller");
    finger(SDL_FINGERDOWN, 1, TouchControls::kA);
    finger(SDL_FINGERUP, 1, TouchControls::kA);
    program.step();
    check_same(controllers.name(0), "Touch", "its name");
    check(controllers.connected(0) && !controllers.down(0, 32770) && !controllers.pressed(0, 32770), "it comes with the first touch");
    check(input.tapped_beside_buttons(), "which has pressed none");
    program.step();
    check(!input.tapped_beside_buttons(), "that was a step ago");
    check(controllers.button_count(0) == 16 && controllers.axis_count(0) == 4 && controllers.hat_count(0) == 0, "its parts");

    constexpr std::pair<TouchControls::Control, int> kButtons[] = {
        {TouchControls::kA, 32770}, {TouchControls::kB, 32769}, {TouchControls::kX, 32771}, {TouchControls::kY, 32772},
        {TouchControls::kL, 32773}, {TouchControls::kR, 32774}, {TouchControls::kSelect, 32777}, {TouchControls::kStart, 32778},
        {TouchControls::kStatus, 32780}};
    finger(SDL_FINGERDOWN, 1, TouchControls::kA);  // the first press on them lasts longer, see check_other_device()
    finger(SDL_FINGERUP, 1, TouchControls::kA);
    for (int i = 0; i < 3; i++) program.step();
    for (const auto [control, button] : kButtons) {
        const std::string name = "button " + std::to_string(button);
        finger(SDL_FINGERDOWN, 1, control);
        program.step();
        check(controllers.pressed(0, button) && controllers.value(0, button) == 1, name + " pressed");
        check(input.anything_pressed() && !input.tapped_beside_buttons(), name + " is where the finger lies");
        check(!input.pointers.down(0, Pointers::kLeft), name + " is not a pointer");
        program.step();
        check(!controllers.pressed(0, button) && controllers.down(0, button), name + " held");
        finger(SDL_FINGERUP, 1, control);
        program.step();
        check(controllers.released(0, button) && !controllers.down(0, button), name + " released");
        finger(SDL_FINGERDOWN, 1, control);
        finger(SDL_FINGERUP, 1, control);
        program.step();
        check(controllers.pressed(0, button) && controllers.down(0, button), name + ", a short tap counts for one step");
        program.step();
        check(controllers.released(0, button) && !controllers.down(0, button), name + ", and is over in the next");
        program.step();
        check(!controllers.pressed(0, button) && !controllers.released(0, button), name + " at rest");
        check(controllers.has(0, button), name + " is one that it has");
    }
    for (const int missing : {32775, 32776, 32779, 32785, 32788}) check(!controllers.has(0, missing), "it has no " + std::to_string(missing));
    finger(SDL_FINGERDOWN, 1, TouchControls::kPad, 0.3f, 0.3f);
    program.step();
    check(controllers.down(0, 32784) && controllers.down(0, 32782), "right and down");
    check(!controllers.down(0, 32781) && !controllers.down(0, 32783), "but not left and up");
    check(controllers.axis(0, 32785) == 0, "it has no stick");
    input.controllers.rumble(0, 1, 1);  // nothing to shake here
    input.controllers.rumble(0, 0, 0);

    send_key(SDL_SCANCODE_VOLUMEUP, true);
    send_key(SDL_SCANCODE_VOLUMEUP, false);
    program.step();
    check(input.touch.shown() && controllers.down(0, 32784), "the phone's own keys change nothing");
    send_mouse(SDL_MOUSEMOTION, 0, 100, 50);
    program.step();
    check(input.touch.shown(), "nor does a mouse that only moves");
    send_key(SDL_SCANCODE_A, true);
    send_key(SDL_SCANCODE_A, false);
    program.step();
    check(!input.touch.shown() && !controllers.connected(0) && !controllers.down(0, 32784), "a key hides the buttons");
    check(program.window.height() == 480 && input.keyboard.down('A'), "the game has the whole window again, and the key");
    finger(SDL_FINGERUP, 1, TouchControls::kPad);
    finger(SDL_FINGERDOWN, 2, TouchControls::kA);
    finger(SDL_FINGERUP, 2, TouchControls::kA);
    program.step();
    check(input.touch.shown() && controllers.connected(0), "the next touch brings them back");
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 5, 5);
    send_mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 5, 5);
    program.step();
    check(!input.touch.shown() && !controllers.connected(0), "a click hides them too");

    // As a test puts them there.
    input.touch.show();
    const TouchControls::Shape& a = input.touch.shape(TouchControls::kA);
    const int x = static_cast<int>(a.x + a.width / 2), y = static_cast<int>(a.y + a.height / 2);
    input.add_fingers({{program.steps + 1, x, y, program.steps + 3}, {program.steps + 2, 320, 240, program.steps + 3}});
    program.step();
    check(!controllers.down(0, 32770), "a scripted finger is not there yet");
    program.step();
    check(controllers.down(0, 32770) && !controllers.pressed(0, 32770) && !input.tapped_beside_buttons(), "it is there");
    program.step();
    check(controllers.down(0, 32770) && controllers.pressed(0, 32770), "it stays, and counts now, because it is the first one there");
    check(input.tapped_beside_buttons(), "the other one lies on no button");
    program.step();
    check(controllers.released(0, 32770) && !controllers.down(0, 32770), "it is gone");
    input.add_fingers({{program.steps, 320, 240, program.steps + 4, 360, 200}});
    program.step();
    check(input.pointers.pressed(0, Pointers::kLeft) && input.pointers.x(0) == 320 && input.pointers.y(0) == 180, "one that slides, in the game's part of the window");
    program.step();
    program.step();
    check(input.pointers.down(0, Pointers::kLeft) && input.pointers.x(0) == 340 && input.pointers.y(0) == 160, "half of the way");
    program.step();
    program.step();
    check(input.pointers.released(0, Pointers::kLeft) && input.pointers.x(0) == 360 && input.pointers.y(0) == 140, "it leaves at the other end");
    input.add_fingers({{program.steps, 320, 240, program.steps + 2, 360, 200, {{program.steps + 4, 400, 240}}}});
    program.step();
    program.step();
    program.step();
    check(input.pointers.down(0, Pointers::kLeft) && input.pointers.x(0) == 360 && input.pointers.y(0) == 140, "one that goes on from there");
    program.step();
    program.step();
    check(input.pointers.released(0, Pointers::kLeft) && input.pointers.x(0) == 400 && input.pointers.y(0) == 180, "to a third place");
    // On a button, wherever it is, and with the stick as well.
    for (const bool stick : {false, true}) {
        input.touch.choose({stick, 1.5f, 0.5f});
        input.touch.set_use(TouchControls::kPlay);
        input.touch.pieces(0);
        ScriptedFinger on_b{program.steps, 0, 0, program.steps + 2}, up = on_b;
        on_b.control = TouchControls::kB, up.control = TouchControls::kPad, up.down = -1;
        input.add_fingers({on_b, up});
        program.step();
        check(controllers.down(0, 32769) && controllers.down(0, 32781) && !controllers.down(0, 32782), "scripted fingers that find B and the way up");
        program.step();
        program.step();
        check(!controllers.down(0, 32769) && !controllers.down(0, 32781), "they are gone");
    }
    input.touch.choose({});
    input.touch.pieces(1);
    check(input.touch.finger() == 44, "so high has to be what a finger is to meet");
    input.add_fingers({});
}

// For so many steps a tap is down. The first of them is the present one, and it counts as pressed in the last one only.
template <typename Down, typename Pressed>
int steps_of(Program& program, Down is_down, Pressed is_pressed) {
    int steps = 0;
    for (; is_down() && steps < 10; steps++) {
        const bool pressed = is_pressed();
        program.step();
        check(pressed != is_down(), "a tap is pressed once, in its last step");
    }
    return steps;
}

// The game's input library changes over to another device with the first press there, and reads its buttons from the next step on. So that
// press has to last, however quick the tap was, and scripts that ask for it themselves hear of it in that step, too. All others last as long as
// they do.
void check_other_device(Program& program) {
    Input& input = program.input;
    const Controllers& controllers = input.controllers;
    constexpr int kEscape = 27, kSelect = 32777;
    const auto tap_key = [&] {
        send_key(SDL_SCANCODE_Q, true);
        send_key(SDL_SCANCODE_Q, false);
        program.step();
        return steps_of(program, [&] { return input.keyboard.down('Q'); }, [&] { return input.keyboard.pressed('Q'); });
    };
    const auto tap_button = [&] {
        send_finger(program, SDL_FINGERDOWN, 1, TouchControls::kA);
        send_finger(program, SDL_FINGERUP, 1, TouchControls::kA);
        program.step();
        return steps_of(program, [&] { return controllers.down(0, kA); }, [&] { return controllers.pressed(0, kA); });
    };
    const auto bring_buttons = [&] {
        send_finger(SDL_FINGERDOWN, 1, 0.5f, 0.5f);
        send_finger(SDL_FINGERUP, 1, 0.5f, 0.5f);
        program.step();
        check(input.touch.shown() && controllers.connected(0), "the buttons are there");
    };
    tap_key();
    check_same(tap_key(), 1, "the player is at the keyboard");
    bring_buttons();
    check_same(tap_button(), 2, "the first tap on the screen");
    check_same(tap_button(), 1, "the second one");
    check_same(tap_key(), 2, "the first key after that");
    check_same(tap_key(), 1, "the second one");
    program.step();
    check(!input.keyboard.released('Q'), "it was let go only once");

    // The key of a phone that goes back is Escape and SELECT at once, for one step, however long it is held.
    bring_buttons();
    tap_button();
    send_key(SDL_SCANCODE_AC_BACK, true);
    program.step();
    check(input.keyboard.pressed(kEscape) && input.keyboard.key() == kEscape && input.back_pressed(), "the phone goes back");
    check(controllers.pressed(0, kSelect) && input.touch.shown(), "and the buttons stay in hand");
    program.step();
    check(!input.keyboard.down(kEscape) && input.keyboard.released(kEscape) && !controllers.down(0, kSelect), "only once");
    SDL_Event again = make_event(SDL_KEYDOWN);
    again.key.keysym.scancode = SDL_SCANCODE_AC_BACK;
    again.key.repeat = 1;
    SDL_PushEvent(&again);
    send_key(SDL_SCANCODE_AC_BACK, false);
    program.step();
    check(!input.keyboard.down(kEscape) && !input.keyboard.released(kEscape), "not as long as it is held");
    check_same(tap_button(), 1, "the next tap on the screen is not the first one there");
    tap_key();
    bring_buttons();
    send_key(SDL_SCANCODE_AC_BACK, true);
    send_key(SDL_SCANCODE_AC_BACK, false);
    program.step();
    check(input.keyboard.pressed(kEscape) && !controllers.down(0, kSelect), "after a key it is only Escape, because the game still looks there");
    check_same(tap_button(), 2, "then the screen is something else");

    // What a script clears or the system takes away does not last.
    tap_key();
    bring_buttons();
    send_finger(program, SDL_FINGERDOWN, 1, TouchControls::kA);
    send_finger(program, SDL_FINGERUP, 1, TouchControls::kA);
    program.step();
    input.set_focus(false);
    program.step();
    check(!controllers.down(0, kA) && controllers.released(0, kA), "another app comes to the front");
    input.set_focus(true);
    for (int i = 0; i < 3; i++) program.step();
    send_key(SDL_SCANCODE_Q, true);
    send_key(SDL_SCANCODE_Q, false);
    program.step();
    input.clear();
    program.step();
    check(!input.keyboard.down('Q') && !input.keyboard.released('Q'), "io_clear()");
}

#if SDL_VERSION_ATLEAST(2, 24, 0)

// The same with a controller.
void check_other_controller(Program& program) {
    Input& input = program.input;
    const Controllers& controllers = input.controllers;
    const auto device = make_controller(3, "Third");
    program.step();
    const int slot = program.find("Third");
    if (slot < 0) return check(false, "no controller to change over to");
    const auto tap = [&](int button) {
        device->button(button, true);
        device->button(button, false);
        program.step();
        const int wanted = button == 0 ? kA : kB;
        return steps_of(program, [&] { return controllers.down(slot, wanted); }, [&] { return controllers.pressed(slot, wanted); });
    };
    const auto tap_key = [&] {
        send_key(SDL_SCANCODE_Q, true);
        send_key(SDL_SCANCODE_Q, false);
        program.step();
        return steps_of(program, [&] { return input.keyboard.down('Q'); }, [&] { return input.keyboard.pressed('Q'); });
    };
    settle(program);
    tap_key();
    check_same(tap(0), 2, "the first button of a controller");
    check_same(tap(1), 1, "another one of the same");
    check_same(tap_key(), 2, "a key after it");
    device->axis(0, 32767);
    program.step();
    check_same(tap_key(), 2, "a key after a stick, which is still held");
    check_same(tap_key(), 1, "the second one");
    device->axis(0, 0);
    program.step();

    // The game's input library changes over to a stick that moves by more than a tenth in one step, however slowly it is pushed.
    const auto push = [&](int to) {
        device->axis(1, to);
        program.step();
        return controllers.axis(slot, 32786);
    };
    program.input.controllers.set_dead_zone(slot, 0);
    check(push(5000) > 0.1 && push(8000) > 0.2, "a stick that is pushed slowly");
    check(push(11000) == 0 && push(11200) > 0.3, "jumps when it begins to count");
    check(push(0) == 0 && push(11200) > 0.3, "but only on another device");
    push(0);
    tap(0);
    send_key(SDL_SCANCODE_AC_BACK, true);
    send_key(SDL_SCANCODE_AC_BACK, false);
    program.step();
    check(input.keyboard.pressed(27) && controllers.pressed(slot, 32777), "a phone goes back with a controller in hand");
    program.step();
    check_same(tap(0), 1, "which stays in hand");
}

// Any of its buttons leads on from the title, but not the two that belong to the system, nor a stick.
void check_any_button(Program& program) {
    const auto device = make_controller(5, "Fifth");
    settle(program);
    take_in_hand(program, *device);
    const auto count = [&](auto change) {
        int found = 0;
        for (const bool down : {true, false, false}) {
            change(down);
            program.step();
            found += program.input.anything_pressed();
        }
        return found;
    };
    for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) {
        const bool is_system = button == SDL_CONTROLLER_BUTTON_GUIDE || button == SDL_CONTROLLER_BUTTON_MISC1;
        check_same(count([&](bool down) { device->button(button, down); }), is_system ? 0 : 1, "any button: " + std::to_string(button));
    }
    for (int axis = 0; axis < SDL_CONTROLLER_AXIS_MAX; axis++) {
        const bool is_trigger = axis >= SDL_CONTROLLER_AXIS_TRIGGERLEFT;
        check_same(count([&](bool down) { device->axis(axis, down ? 32767 : 0); }), is_trigger ? 1 : 0, "any axis: " + std::to_string(axis));
    }
}

void tap(Program& program, Device& device) {
    device.button(0, true);
    device.button(0, false);
    program.step();
}

// Whose buttons the prompts show. A controller that is there from the start has its turn at once,
void check_controller_at_start() {
    Program program(true);
    const Input& input = program.input;
    check(!input.shows_controller(), "without a controller the prompts show keys");
    const auto device = make_controller(4, "Fourth");
    program.step();
    check(input.shows_controller(), "one is there from the start");
    for (int i = 0; i < 60; i++) {
        send_mouse(SDL_MOUSEMOTION, 0, 100 + i, 50);
        program.step();
    }
    check(input.mouse_in_use() && input.shows_controller(), "Steam moves the mouse, and it stays the controller's turn");
    send_key(SDL_SCANCODE_Q, true);
    program.step();
    check(!input.shows_controller(), "somebody types");
    send_key(SDL_SCANCODE_Q, false);
    program.step();
    tap(program, *device);
    check(input.shows_controller(), "a button of the controller");
    program.step();
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 5, 5);
    send_mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 5, 5);
    program.step();
    check(!input.shows_controller(), "a click");
    device->axis(0, 32767);
    program.step();
    check(input.shows_controller(), "its stick");
    device->axis(0, 0);
    send_wheel(1);
    program.step();
    check(!input.shows_controller(), "the wheel");
    tap(program, *device);
    send_finger(SDL_FINGERDOWN, 1, 0.5f, 0.5f);
    send_finger(SDL_FINGERUP, 1, 0.5f, 0.5f);
    program.step();
    check(input.shows_controller(), "a finger is no mouse");
}

// and one that comes later with its first button.
void check_later_controller() {
    Program program(true);
    const Input& input = program.input;
    for (int i = 0; i < 200; i++) program.step();
    auto device = make_controller(4, "Fourth");
    program.step();
    check(program.find("Fourth") >= 0 && !input.shows_controller(), "a controller comes later, and nobody has touched it");
    tap(program, *device);
    check(input.shows_controller(), "its first button");
    device.reset();
    program.step();
    check(input.shows_controller(), "it is gone");
    device = make_controller(4, "Fourth");
    program.step();
    check(input.shows_controller(), "and back");
    send_key(SDL_SCANCODE_Q, true);
    program.step();
    device.reset();
    program.step();
    device = make_controller(4, "Fourth");
    program.step();
    check(!input.shows_controller(), "it comes back while somebody types");
    send_key(SDL_SCANCODE_Q, false);
    program.step();
}

// The controller in the player's hands goes, and is missed until it is back or anything else has been used.
void check_loss() {
    Program program(true);
    const Input& input = program.input;
    auto mine = make_controller(5, "Mine"), other = make_controller(6, "Other");
    settle(program);
    const auto goes = [&](std::unique_ptr<Device>& device) {
        device.reset();
        program.step();
        return input.lost_controller();
    };
    const auto comes = [&](std::unique_ptr<Device>& device, Uint16 product, const char* name) {
        device = make_controller(product, name);
        program.step();
        return input.lost_controller();
    };
    const auto is_missed = [&] { return input.lost_controller() > 0 && input.shows_controller() && input.controller_in_hand() == Controllers::kMissing; };
    check_same(goes(mine), 0, "one that nobody has used is not missed");
    comes(mine, 5, "Mine");
    tap(program, *mine);
    check_same(goes(other), 0, "nor is the other one");
    check(input.controller_in_hand() == program.find("Mine"), "which nobody had in hand");
    check_same(goes(mine), 1, "the one in hand is gone");
    check(is_missed(), "and the prompts wait for it");
    for (int i = 0; i < 30; i++) {
        send_mouse(SDL_MOUSEMOTION, 0, 100 + i, 50);
        program.step();
    }
    check_same(input.lost_controller(), 1, "it is lost once, however long it takes, and a mouse that moves does not count");
    check_same(comes(other, 6, "Other"), 1, "another one comes, but nobody has used it");
    check(is_missed(), "the prompts still wait");
    check_same(comes(mine, 5, "Mine"), 0, "it is back");
    check(input.shows_controller() && input.controller_in_hand() == program.find("Mine"), "where it was");
    check_same(goes(mine), 2, "it goes again before anybody has pressed anything");
    tap(program, *other);
    check(input.lost_controller() == 0 && input.controller_in_hand() == program.find("Other"), "the other one is taken up");
    check_same(comes(mine, 5, "Mine"), 0, "the first one is only another one now");
    check_same(goes(mine), 0, "and nobody misses it");

    check_same(goes(other), 3, "the next loss");
    send_key(SDL_SCANCODE_Q, true);
    program.step();
    check(input.lost_controller() == 0 && !input.shows_controller(), "somebody goes on with keys");
    send_key(SDL_SCANCODE_Q, false);
    comes(other, 6, "Other");
    check(!input.shows_controller(), "and stays with them");
    check_same(goes(other), 0, "who plays with keys misses no controller");

    comes(other, 6, "Other");
    tap(program, *other);
    check_same(goes(other), 4, "one more loss");
    send_finger(SDL_FINGERDOWN, 1, 0.5f, 0.5f);
    send_finger(SDL_FINGERUP, 1, 0.5f, 0.5f);
    program.step();
    check(input.lost_controller() == 0 && !input.shows_controller(), "a finger goes on without it");
    for (int i = 0; i < 5; i++) program.step();
    check_same(input.lost_controller(), 0, "for good");

    // The same device in another way, as a Steam Controller that this program has begun to read.
    comes(mine, 5, "Mine");
    tap(program, *mine);
    mine.reset();
    check_same(comes(mine, 5, "Mine"), 0, "one that is back at once was never lost");
}

// A handheld that wakes up finds its controllers in any order, and two may be the same model.
void check_sleep() {
    Program program(true);
    const Input& input = program.input;
    auto first = make_controller(7, "Twin"), second = make_controller(7, "Twin");
    settle(program);
    tap(program, *second);
    const int slot = input.controller_in_hand();
    first.reset(), second.reset();
    program.step();
    check_same(input.lost_controller(), 1, "both are gone");
    second = make_controller(7, "Twin");
    settle(program);
    check(input.lost_controller() == 0 && input.shows_controller(), "one of them is back");
    first = make_controller(7, "Twin");
    settle(program);
    for (Device* device : {first.get(), second.get(), first.get()}) {
        device->button(0, true);
        device->button(0, false);
        program.step();
        const int hand = input.controller_in_hand();
        check(input.controllers.down(hand, kA), "whoever presses something has it in hand");
        program.step();
        check(input.controllers.pressed(hand, kA), "and the press counts when the game has changed over");
        program.step();
    }
    check(slot == 0 || slot == 1, "they have the first two slots");
    first.reset();
    program.step();
    check_same(input.lost_controller(), 2, "one of two twins is lost");
    settle(program);
    check_same(input.lost_controller(), 2, "though the other one is there");
}

// On a phone its own buttons come instead, in the first slot.
void check_loss_with_touch() {
    Program program(true);
    Input& input = program.input;
    auto device = make_controller(5, "Mine");
    settle(program);
    tap(program, *device);
    device.reset();
    program.step();
    input.touch.show();
    for (int i = 0; i < 12; i++) program.step();
    check(program.find("Touch") == 0 && input.lost_controller() == 1, "the buttons of the screen are there, and it is still missed");
    check_same(input.controller_in_hand(), Controllers::kMissing, "the prompts wait for it");
    device = make_controller(5, "Mine");
    program.step();
    const int slot = program.find("Mine");
    check(slot > 0 && input.lost_controller() == 0 && input.controller_in_hand() == slot, "it is back in another slot");
    device.reset();
    program.step();
    check_same(input.lost_controller(), 2, "and can go from there");
    input.touch.show();
    for (int i = 0; i < 12; i++) program.step();
    send_finger(program, SDL_FINGERDOWN, 1, TouchControls::kA);
    program.step();
    check(input.lost_controller() == 0 && input.controllers.down(0, kA) && input.controller_in_hand() == 0, "a finger on a button goes on");
    send_finger(program, SDL_FINGERUP, 1, TouchControls::kA);
    device = make_controller(5, "Mine");
    settle(program);
    check(!input.touch.shown() && input.lost_controller() == 0, "nobody misses the buttons of the screen");
    check(input.controller_in_hand() == program.find("Mine") && input.shows_controller(), "when a controller comes instead");
}

// They leave when a controller comes, and come back when it leaves.
void check_controller_and_touch(Program& program) {
    const Input& input = program.input;
    program.input.touch.show();
    for (int i = 0; i < 12; i++) program.step();
    check_same(input.controllers.name(0), "Touch", "the buttons at the beginning");
    {
        const auto device = make_controller(2, "Second");
        program.step();
        const int slot = program.find("Second");
        check(slot >= 0 && !input.touch.shown() && program.find("Touch") < 0, "a controller comes, the buttons leave");
        check(program.window.height() == 480, "it gets the whole window");
        send_finger(SDL_FINGERDOWN, 1, 0.5f, 0.5f);
        program.step();
        check(!input.touch.shown() && input.pointers.pressed(0, Pointers::kLeft), "a touch does not bring them back");
        check(input.tapped_beside_buttons(), "but it is one");
        send_finger(SDL_FINGERUP, 1, 0.5f, 0.5f);
        device->button(0, true);
        program.step();
        check(slot >= 0 && input.controllers.down(slot, kA), "the controller works");
    }
    int empty = 0;
    for (int i = 0; i < 30 && program.find("Touch") < 0; i++) {
        program.step();
        empty += program.find("Second") < 0 && program.find("Touch") < 0;
    }
    check(input.touch.shown() && program.find("Touch") == 0, "without it they are back");
    check(empty >= 5 && empty <= 15, "after a while in which the game sees that there is none: " + std::to_string(empty) + " steps");
    program.input.touch.hide();
    program.step();
}

void send_window(SDL_WindowEventID what) {
    SDL_Event event = make_event(SDL_WINDOWEVENT);
    event.window.event = static_cast<Uint8>(what);
    SDL_PushEvent(&event);
}

// The mouse turns the eye behind the player, for as long as a script asks for its way.
void check_mouse_look(Program& program) {
    Input& input = program.input;
    const auto move = [](int right, int down) {
        SDL_Event event{};
        event.type = SDL_MOUSEMOTION;
        event.motion.x = 300, event.motion.y = 200;
        event.motion.xrel = right, event.motion.yrel = down;
        SDL_PushEvent(&event);
    };
    const auto goes = [&](double right, double down) {
        const MouseLook::Way way = input.look.take();
        return way.x == right && way.y == down;
    };
    move(5, 7);
    program.step();
    check(!input.look.catches() && goes(0, 0) && input.pointers.x(0) == 300, "a mouse that nobody has asked for is a pointer");
    program.step();
    check(input.look.catches() && goes(0, 0), "asked once it is caught in the next step, and what it did before does not count");
    move(5, 7);
    move(-2, 1);
    program.step();
    check(goes(3, 8) && goes(3, 8), "all of its way in a step, for everybody who asks");
    program.step();
    check(goes(0, 0), "once");
    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    program.step();
    check(!input.look.catches(), "it is free when the window loses the focus");
    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    program.step();
    input.look.take();
    program.step();
    check(input.look.catches(), "and caught again");
    program.step();
    move(9, 9);
    program.step();
    check(!input.look.catches() && goes(0, 0), "a page does not ask, and has it back at once");
    program.step();
    program.step();
}

void check_focus(Program& program) {
    const Input& input = program.input;
    program.input.touch.show();
    program.step();
    const TouchControls::Shape& b = input.touch.shape(TouchControls::kB);
    send_finger(SDL_FINGERDOWN, 1, (b.x + b.width / 2) / 640, (b.y + b.height / 2) / 480);
    program.step();
    check(input.controllers.down(0, 32769), "a finger on B");
    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    program.step();
    check(!input.controllers.down(0, 32769), "another app comes to the front, and nobody says where the finger goes");
    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    for (int i = 0; i < 3; i++) program.step();
    check(!input.controllers.down(0, 32769) && input.touch.shown(), "back again, the buttons are there and at rest");
    program.input.touch.hide();
    program.step();

    const auto device = make_controller(1, "First");
    settle(program);
    const int slot = program.find("First");
    if (slot < 0) return check(false, "no controller for the focus");
    device->button(0, true);
    device->axis(0, 32767);
    send_key(SDL_SCANCODE_A, true);
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 5, 5);
    program.step();
    program.step();
    check(input.focused() && !input.paused() && input.controllers.down(slot, kA) && input.keyboard.down('A'), "everything is held");
    check(input.controllers.axis(slot, 32785) == 1, "the stick too");

    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    program.step();
    check(input.paused() && !input.focused(), "the focus is lost");
    check(!input.controllers.down(slot, kA) && input.controllers.released(slot, kA), "the button is released");
    check(input.controllers.axis(slot, 32785) == 0, "the stick is at rest");
    check(!input.keyboard.down('A') && input.keyboard.released('A') && !input.pointers.down(0, Pointers::kLeft), "key and mouse too");
    device->button(1, true);
    device->button(1, false);
    device->axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767);
    send_key(SDL_SCANCODE_B, true);
    program.step();
    check(!input.paused() && !input.focused(), "without the focus");
    check(!input.controllers.pressed(slot, kB) && !input.controllers.down(slot, 32775) && !input.keyboard.down('B'), "nothing counts");

    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    program.step();
    check(!input.paused() && input.focused(), "the focus is back");
    check(input.controllers.axis(slot, 32785) == 1 && !input.controllers.down(slot, kA), "a held button has to be pressed again");
    device->button(0, false);
    device->button(0, true);
    program.step();
    check(input.controllers.pressed(slot, kA), "and then counts");

    // Lost and back within one step: the game still sees it.
    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    program.step();
    check(input.paused() && !input.focused() && !input.controllers.down(slot, kA), "a short loss of the focus");
    program.step();
    check(!input.paused() && !input.focused(), "window_has_focus is false for one more step");
    program.step();
    check(!input.paused() && input.focused(), "and then true");

    send_key(SDL_SCANCODE_LALT, true);
    program.step();
    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    program.step();
    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    for (int i = 0; i < 3; i++) program.step();
    send_key(SDL_SCANCODE_LALT, false);
    program.step();
    check(!input.anything_pressed(), "Alt that took the focus away is the system's");

    send_window(SDL_WINDOWEVENT_MINIMIZED);
    program.step();
    check(program.window.visible(), "a hidden window cannot be minimised");
    SDL_Event end = make_event(SDL_QUIT);
    SDL_PushEvent(&end);
    program.step();
    check(program.window.closing(), "the program has to end");
}

#endif

// The same on a phone, which takes the focus away for a moment whenever it is turned.
void check_phone() {
    Window window;
    Input input;
    WindowSettings settings;
    settings.title = "test";
    settings.width = 640;
    settings.height = 360;
    settings.hidden = settings.pretends = true;
    std::string error;
    if (!window.open(settings, error)) return check(false, "a window: " + error);
    const auto happens = [&](Uint32 type, SDL_WindowEventID what = SDL_WINDOWEVENT_NONE) {
        SDL_Event event = make_event(type);
        event.window.event = static_cast<Uint8>(what);
        SDL_PushEvent(&event);
    };
    const auto step = [&] {
        take_events(window, input);
        input.begin_step(0);
        return input.focused() && !input.paused();
    };
    check(step(), "a phone");
    happens(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_LOST);
    check(step(), "that is turned, which takes a moment");
    happens(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_GAINED);
    check(step(), "goes on");
    happens(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_LOST);
    step();
    SDL_Delay(520);
    check(!step() && input.paused(), "what lies over the game for longer takes the focus away");
    happens(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_GAINED);
    for (int i = 0; i < 2; i++) step();
    check(step(), "and gives it back");
    happens(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_LOST);
    happens(SDL_APP_WILLENTERBACKGROUND);
    check(!step() && input.paused(), "an app that leaves the display loses it at once");
    happens(SDL_APP_DIDENTERFOREGROUND);
    happens(SDL_WINDOWEVENT, SDL_WINDOWEVENT_FOCUS_GAINED);
    for (int i = 0; i < 2; i++) step();
    check(step(), "until it is back");
    window.close();
}

// A test goes on with a key, with a second controller and with the first one again. Each is held for as long as it says, and for the game each is
// one press.
void check_played_change() {
    Program program(false);
    Input& input = program.input;
    const Controllers& pads = input.controllers;
    input.controllers.add_script({{2, 0, 8}, {30, 0, 33}, {36, 0, 38}});
    input.controllers.add_script({{20, 1, 23}}, ControllerKind::kPlayStation5, false, 1);
    input.add_keys({{10, 27, 13}});
    program.steps = 0;
    for (int64_t step = 0; step < 40; step++) {
        program.step();
        const std::string name = "step " + std::to_string(step) + " with several devices: ";
        check(input.keyboard.down(27) == (step >= 10 && step < 13) && input.keyboard.pressed(27) == (step == 11), name + "Escape");
        check(pads.down(1, kA) == (step >= 20 && step < 23) && pads.pressed(1, kA) == (step == 21), name + "the second controller");
        check(pads.down(0, kB) == ((step >= 2 && step < 8) || (step >= 30 && step < 33) || step == 36 || step == 37), name + "the first one");
        check(pads.pressed(0, kB) == (step == 3 || step == 31 || step == 36), name + "what is pressed on the first one");
        check_same(input.controller_in_hand(), step >= 20 && step < 30 ? 1 : 0, name + "whose buttons are shown");
    }
}

// Each of two heroes has a device of his own. For ten steps the buttons of both come over a wire: no script of theirs feels this device then, but whoever listens
// to it feels all of it. Before and after that everything is as it is on one couch.
void check_apart() {
    Program program(false);
    Input& input = program.input;
    input.controllers.add_script({{2, 0, 40}});
    input.controllers.add_script({{4, 1, 40}}, ControllerKind::kPlayStation5, false, 1);
    input.add_keys({{12, 27, 40}});
    program.steps = 0;
    const auto held_by = [](int hero, int64_t step) {
        Input::Held held;
        held.down = hero == 0 ? 1u << 4 : step < 15 ? 1u << 1 : (1u << 1 | 1u << 5);
        held.x = static_cast<int16_t>(hero == 0 ? -Input::kMostPush : 100);
        return held;
    };
    for (int64_t step = 0; step < 30; step++) {
        const std::string name = "step " + std::to_string(step) + " with two devices: ";
        const bool apart = step >= 10 && step < 20;
        if (step == 20) input.play_here(1);
        check(step < 11 || step > 20 || input.plays_apart(), name + "one of them is enough");
        if (step == 20) input.play_here(0);
        for (int hero = 0; apart && hero < 2; hero++) input.play(hero, held_by(hero, step));
        program.step();
        check(input.plays_apart() == apart && input.is_played(0) == apart && input.is_played(1) == apart && !input.is_played(2), name + "who plays over the wire");
        check(!input.is_played(-1) && !input.is_played(Seats::kMost), name + "nobody else");
        for (int hero = 0; hero < 2; hero++) {
            const bool feels = !apart && hero == 0;
            check(input.feels(hero, 0) == feels && input.feels(hero, Seats::kKeys) == feels && input.points(hero) == feels, name + "whose this device is");
            if (!apart) continue;
            check(input.held(hero) == held_by(hero, step), name + "what each of them holds");
            check(input.anything_pressed(hero) == (step == 10 || (hero == 1 && step == 15)), name + "what is new");
            check(input.shows_controller(hero) == input.shows_controller(0) && input.controller_in_hand(hero) == input.controller_in_hand(0), name + "both see the signs of this device");
        }
        input.listen(apart);
        for (int hero = 0; apart && hero < 2; hero++) {
            check(input.feels(hero, 0) && input.feels(hero, 1) && input.feels(hero, Seats::kKeys) && input.points(hero), name + "whoever listens feels all of it");
        }
        input.listen(false);
        input.hold(held_by(1, step));
        check(input.held_here() == held_by(1, step), name + "what goes out");
        check_same(input.seats.newcomer(), Seats::kNone, name + "nobody comes in with something that lies here");
    }
    input.play(5, {});
    check(!input.plays_apart(), "there are not so many");
}

}  // namespace

int main(int, char**) {
    ignore_real_controllers();
    {
        Program program(true);
        check_keyboard(program);
        check_any_key(program);
        check_mouse_look(program);
        check_pointers(program);
        check_taps(program);
        check_touch_controls(program);
        check_other_device(program);
#if SDL_VERSION_ATLEAST(2, 24, 0)
        check_other_controller(program);
        check_any_button(program);
        check_controller_and_touch(program);
        check_focus(program);
#endif
    }
#if SDL_VERSION_ATLEAST(2, 24, 0)
    check_controller_at_start();
    check_later_controller();
    check_loss();
    check_sleep();
    check_loss_with_touch();
#endif
    check_phone();
    check_played_change();
    check_apart();
    SDL_Quit();
    return result();
}
