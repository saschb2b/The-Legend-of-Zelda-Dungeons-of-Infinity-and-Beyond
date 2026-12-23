// Tries keys, mouse, fingers and the focus with events as SDL sends them.
#include "tests/system_devices.h"

#include <tuple>

using namespace beyond;

namespace {

void send_text(const char* text) {
    SDL_Event event{};
    event.type = SDL_TEXTINPUT;
    SDL_strlcpy(event.text.text, text, sizeof event.text.text);
    SDL_PushEvent(&event);
}

void check_keyboard(Program& program) {
    Keyboard& keys = program.input.keyboard;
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
    send_key(SDL_SCANCODE_Q, SDLK_a, true);  // a French keyboard
    program.step();
    check(keys.down('A') && !keys.down('Q'), "letters go by what is written on the key");
    send_key(SDL_SCANCODE_Q, SDLK_a, false);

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

void send_finger(Uint32 type, SDL_FingerID finger, float x, float y) {
    SDL_Event event{};
    event.type = type;
    event.tfinger.fingerId = finger;
    event.tfinger.x = x;
    event.tfinger.y = y;
    SDL_PushEvent(&event);
}

void send_mouse(Uint32 type, Uint8 button, int x, int y) {
    SDL_Event event{};
    event.type = type;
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
    SDL_Event event{};
    event.type = SDL_MOUSEWHEEL;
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
        check(pointers.pressed(0, number) && pointers.pressed(0, Pointers::kAny), name + " pressed");
        check(!pointers.down(0, Pointers::kNone), name + " is not nothing");
        check(pointers.button() == number && pointers.x(0) == static_cast<float>(10 * number), name + " where it is");
        send_mouse(SDL_MOUSEBUTTONUP, button, 10 * number, 20);
        program.step();
        check(pointers.released(0, number) && !pointers.down(0, Pointers::kAny), name + " released");
    }
    program.step();
    send_wheel(1);
    program.step();
    check(pointers.wheel_up() && !pointers.wheel_down(), "wheel up");
    send_wheel(-2);
    program.step();
    check(!pointers.wheel_up() && pointers.wheel_down(), "wheel down");
    program.step();
    check(!pointers.wheel_up() && !pointers.wheel_down(), "wheel at rest");
    send_key(SDL_SCANCODE_A, true);
    send_key(SDL_SCANCODE_A, false);
    program.step();
    check(!program.input.mouse_in_use(), "the hand is at the keyboard");

    // Fingers with any numbers. 1 is the far end of the window.
    send_finger(SDL_FINGERDOWN, 900, 0.5f, 0.25f);
    send_finger(SDL_FINGERDOWN, -7, 0.25f, 0.5f);
    program.step();
    check(at(0, 320, 120) && at(1, 160, 240), "two fingers");
    check(pointers.pressed(0, Pointers::kLeft) && pointers.pressed(1, Pointers::kLeft), "both touch");
    check(!pointers.down(2, Pointers::kLeft), "a third one does not");
    send_finger(SDL_FINGERUP, 900, 0.5f, 0.25f);
    send_finger(SDL_FINGERMOTION, -7, 0.75f, 0.5f);
    program.step();
    check(pointers.released(0, Pointers::kLeft) && pointers.down(1, Pointers::kLeft) && at(1, 480, 240), "one leaves, the other moves");
    send_finger(SDL_FINGERDOWN, 901, 0, 0);
    send_finger(SDL_FINGERUP, 901, 0, 0);
    program.step();
    check(pointers.pressed(0, Pointers::kLeft) && at(0, 0, 0), "a short touch with the next finger");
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

#if SDL_VERSION_ATLEAST(2, 24, 0)

void send_window(SDL_WindowEventID what) {
    SDL_Event event{};
    event.type = SDL_WINDOWEVENT;
    event.window.event = static_cast<Uint8>(what);
    SDL_PushEvent(&event);
}

void check_focus(Program& program) {
    const Input& input = program.input;
    const auto device = make_controller(1, "First");
    program.step();
    const int slot = program.find("First");
    if (slot < 0) return check(false, "no controller for the focus");
    device->button(0, true);
    device->axis(0, 32767);
    send_key(SDL_SCANCODE_A, true);
    send_mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 5, 5);
    program.step();
    check(input.focused() && !input.paused() && input.controllers.down(slot, 32769) && input.keyboard.down('A'), "everything is held");
    check(input.controllers.axis(slot, 32785) == 1, "the stick too");

    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    program.step();
    check(input.paused() && !input.focused(), "the focus is lost");
    check(!input.controllers.down(slot, 32769) && input.controllers.released(slot, 32769), "the button is released");
    check(input.controllers.axis(slot, 32785) == 0, "the stick is at rest");
    check(!input.keyboard.down('A') && input.keyboard.released('A') && !input.pointers.down(0, Pointers::kLeft), "key and mouse too");
    device->button(1, true);
    device->button(1, false);
    device->axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767);
    send_key(SDL_SCANCODE_B, true);
    program.step();
    check(!input.paused() && !input.focused(), "without the focus");
    check(!input.controllers.pressed(slot, 32770) && !input.controllers.down(slot, 32775) && !input.keyboard.down('B'), "nothing counts");

    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    program.step();
    check(!input.paused() && input.focused(), "the focus is back");
    check(input.controllers.axis(slot, 32785) == 1 && !input.controllers.down(slot, 32769), "a held button has to be pressed again");
    device->button(0, false);
    device->button(0, true);
    program.step();
    check(input.controllers.pressed(slot, 32769), "and then counts");

    // Lost and back within one step: the game still sees it.
    send_window(SDL_WINDOWEVENT_FOCUS_LOST);
    send_window(SDL_WINDOWEVENT_FOCUS_GAINED);
    program.step();
    check(input.paused() && !input.focused() && !input.controllers.down(slot, 32769), "a short loss of the focus");
    program.step();
    check(!input.paused() && !input.focused(), "window_has_focus is false for one more step");
    program.step();
    check(!input.paused() && input.focused(), "and then true");

    send_window(SDL_WINDOWEVENT_MINIMIZED);
    program.step();
    check(program.window.visible(), "a hidden window cannot be minimised");
    SDL_Event end{};
    end.type = SDL_QUIT;
    SDL_PushEvent(&end);
    program.step();
    check(program.window.closing(), "the player closes the window");
}

#endif

}  // namespace

int main(int, char**) {
    ignore_real_controllers();
    {
        Program program(true);
        check_keyboard(program);
        check_pointers(program);
#if SDL_VERSION_ATLEAST(2, 24, 0)
        check_focus(program);
#endif
    }
    SDL_Quit();
    return result();
}
