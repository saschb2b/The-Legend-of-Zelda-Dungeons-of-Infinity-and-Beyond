// A phone with a controller is one player's device. The pads and fingers here only exist inside SDL.
#include "tests/system_devices.h"

using namespace beyond;

#if SDL_VERSION_ATLEAST(2, 24, 0)
namespace {

using Touch = TouchControls;
constexpr int kNone = Seats::kNone;

struct Phone {
    Program program{true};
    Input& input = program.input;
    Seats& seats = input.seats;
    Controllers& pads = input.controllers;
    int joined = kNone, offered = kNone;
    bool knocked = false;

    explicit Phone(bool android = true, bool keys = false) {
        input.touch.show();
        if (keys) input.touch.show_never();
        else if (android) pads.share_touch();
    }

    void step(int count = 1, Touch::Use use = Touch::kPlay) {
        while (count-- > 0) {
            input.touch.set_use(use);
            seats.open(false, true);
            program.step();
            if (seats.newcomer() != kNone) joined = seats.newcomer();
            if (seats.invitation() != kNone) offered = seats.invitation();
            knocked |= seats.knocks();
        }
    }

    void finger(Uint32 type, Touch::Control control = Touch::kB, int id = 1) {
        const auto shape = input.touch.shape(control);
        SDL_Event event = make_event(type);
        event.tfinger.fingerId = id;
        event.tfinger.x = (shape.x + shape.width / 2) / 640;
        event.tfinger.y = (shape.y + shape.height / 2) / 480;
        SDL_PushEvent(&event);
    }

    void tap(Touch::Control control = Touch::kB) {
        finger(SDL_FINGERDOWN, control);
        finger(SDL_FINGERUP, control);
    }
};

void check_change(int idle) {
    Phone phone;
    const auto pad = make_controller(1, "First");
    settle(phone.program);
    const int first = phone.program.find("First");
    const std::string when = idle ? " after a rest" : " while walking";
    pad->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, true);
    phone.step(12);
    if (idle) {
        pad->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, false);
        phone.step(idle);
    }
    check(!phone.input.touch.shown() && phone.input.controller_in_hand() == first, "playing with the controller" + when);
    const int glass = phone.program.find("Touch");
    check(glass >= 0 && phone.pads.count_down(glass) == 0, "the game already knows the quiet screen" + when);
    phone.tap();
    phone.step(3);
    check_same(phone.program.find("Touch"), glass, "the first action needs no new controller" + when);
    check(phone.input.touch.shown() && glass >= 0 && !phone.pads.down(glass, Controllers::kFirstButton), "the first touch only shows the buttons" + when);
    phone.tap();
    int strikes = 0;
    for (int i = 0; i < 8; i++) {
        phone.step();
        if (phone.input.feels(0, glass) && phone.pads.pressed(glass, Controllers::kFirstButton)) strikes++;
    }
    check_same(strikes, 1, "the first player's B counts exactly once" + when);
    check_same(phone.joined, kNone, "a quick tap on B never joins" + when);
    check_same(phone.input.controller_in_hand(), glass, "the first player takes B" + when);
    pad->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, false);
    phone.step();
    check(phone.input.touch.shown(), "letting go leaves the buttons up" + when);
    pad->button(SDL_CONTROLLER_BUTTON_X, true);
    phone.step();
    check(!phone.input.touch.shown(), "a button returns to the controller at once" + when);
    pad->button(SDL_CONTROLLER_BUTTON_X, false);
    int presses = 0;
    for (int i = 0; i < 8; i++) {
        phone.step();
        if (phone.input.feels(0, first) && phone.pads.pressed(first, Controllers::kFirstButton + 2)) presses++;
    }
    check_same(presses, 1, "the first player's X counts exactly once" + when);
    check_same(phone.input.controller_in_hand(), first, "the controller is his again" + when);
    check_same(phone.joined, kNone, "neither direction joins" + when);
    check_same(phone.offered, kNone, "neither direction invites" + when);
}

void check_title(bool keys) {
    Phone phone(true, keys);
    const auto pad = make_controller(1, "First");
    settle(phone.program);
    take_in_hand(phone.program, *pad);
    // The title opens the seats but has not yet told the phone of a picture.
    phone.seats.open();
    phone.program.step();
    phone.tap();
    phone.seats.open();
    phone.program.step();
    check(phone.input.anything_pressed(), "the first touch still starts the adventure");
    check(phone.input.touch.shown() == !keys, "only a phone without letter keys brings up the buttons");
    if (keys) {
        phone.step(4);
        phone.tap();
        phone.step(2);
        check(!phone.input.touch.shown() && phone.program.find("Touch") < 0, "letter keys keep the whole screen");
    }
}

void check_other_screens() {
    Phone phone(false);
    const auto pad = make_controller(1, "First");
    settle(phone.program);
    pad->button(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, true);
    phone.step(12);
    phone.tap();
    phone.step(3);
    phone.tap();
    phone.step(8);
    const int glass = phone.program.find("Touch");
    check(glass >= 0 && phone.joined == glass, "other touch screens keep the local join with a busy controller");
}

void check_alternating() {
    Phone phone;
    phone.step(10);
    check(phone.input.touch.shown(), "a phone starts with buttons");
    check_same(phone.program.find("Touch"), 0, "on its own the phone keeps the first slot");
    phone.tap(Touch::kY);
    phone.step(4);
    const auto pad = make_controller(1, "First");
    phone.step(23);
    const int first = phone.program.find("First");
    check(phone.input.touch.shown() && phone.offered == kNone, "plugging in a controller leaves the phone alone");
    for (int i = 0; i < 3; i++) {
        phone.finger(SDL_FINGERDOWN);
        phone.step();
        const int glass = phone.program.find("Touch");
        check(phone.pads.down(glass, Controllers::kFirstButton) && phone.input.feels(0, glass), "B is held on the glass");
        pad->button(SDL_CONTROLLER_BUTTON_DPAD_UP, true);
        phone.step();
        check(!phone.input.touch.shown() && phone.pads.count_down(glass) == 0 && !phone.pads.begun(glass) && phone.input.controller_in_hand() == first, "a new direction takes over from a held finger");
        phone.finger(SDL_FINGERMOTION);
        phone.finger(SDL_FINGERUP);
        phone.step();
        check(!phone.input.touch.shown() && !phone.input.pointers.down(0, Pointers::kLeft), "an old finger neither taps nor brings the buttons back");
        phone.tap();
        phone.step();
        pad->button(SDL_CONTROLLER_BUTTON_DPAD_UP, false);
        phone.step();
        check(phone.input.touch.shown(), "a held direction and its release leave touch in charge");
    }
    pad->axis(SDL_CONTROLLER_AXIS_LEFTX, 4500);
    phone.step(4);
    check(phone.input.touch.shown(), "a stick near the middle is at rest");
    pad->axis(SDL_CONTROLLER_AXIS_LEFTX, 25000);
    phone.step();
    check(!phone.input.touch.shown() && phone.input.controller_in_hand() == first, "pushing a stick goes back to the controller");
    phone.tap();
    phone.step();
    phone.tap();
    phone.step(3);
    check(phone.input.touch.shown() && phone.pads.axis(first, Controllers::kFirstAxis) == 0, "a stick already held does not move the hero again");
    pad->axis(SDL_CONTROLLER_AXIS_LEFTX, 0);
    phone.step();
    phone.finger(SDL_FINGERDOWN);
    pad->button(SDL_CONTROLLER_BUTTON_X, true);
    phone.step();
    check(!phone.input.touch.shown() && phone.pads.count_down(phone.program.find("Touch")) == 0, "simultaneous input leaves only the controller");
    phone.finger(SDL_FINGERUP);
    pad->button(SDL_CONTROLLER_BUTTON_X, false);
    phone.tap();
    phone.step(8);
    check(phone.input.touch.shown(), "the extra step of a press is not a second press");
    check(phone.joined == kNone && phone.offered == kNone && !phone.knocked, "only one player in either direction");
}

void check_friends() {
    Phone phone;
    const auto first = make_controller(1, "First");
    auto second = make_controller(2, "Second");
    settle(phone.program);
    const int one = phone.program.find("First"), two = phone.program.find("Second");
    for (int i = 0; i < 3; i++) {
        first->button(SDL_CONTROLLER_BUTTON_A, true);
        phone.step();
        first->button(SDL_CONTROLLER_BUTTON_A, false);
        phone.step(8);
    }
    check_same(phone.seats.invitation(), two, "a separate controller can still be invited");
    phone.tap();
    phone.step();
    phone.tap();
    phone.step(6);
    check(phone.joined == kNone && phone.seats.invitation() == two, "playing by touch keeps that invitation for the second pad");
    second->button(SDL_CONTROLLER_BUTTON_START, true);
    phone.step();
    check_same(phone.seats.newcomer(), two, "Start on the other controller answers");
    phone.seats.give(1, two);
    phone.joined = kNone;
    second->button(SDL_CONTROLLER_BUTTON_START, false);
    phone.step(3);
    second->button(SDL_CONTROLLER_BUTTON_X, true);
    phone.step();
    check(phone.input.touch.shown() && phone.input.anything_pressed(1) && !phone.input.anything_pressed(), "the guest does not hide the first player's buttons");
    first->button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, true);
    phone.step(2);
    check(!phone.input.touch.shown() && phone.input.controller_in_hand() == one && phone.input.controller_in_hand(1) == two, "both play with their controllers");
    check(phone.input.feels(0, one) && !phone.input.feels(1, one) && phone.input.feels(1, two) && !phone.input.feels(0, two), "independent controls");
    second.reset();
    phone.step(12);
    phone.tap();
    phone.step();
    phone.tap();
    phone.step(8);
    const int glass = phone.program.find("Touch");
    check(glass >= 0 && glass != two && phone.input.feels(0, glass) && !phone.input.feels(1, glass), "the glass cannot take a sleeping guest's seat");
    second = make_controller(2, "Second");
    phone.step(22);
    check(phone.program.find("Second") == two && phone.input.touch.shown(), "the guest comes back to the same seat");
    first->button(SDL_CONTROLLER_BUTTON_DPAD_LEFT, false);
    first->button(SDL_CONTROLLER_BUTTON_A, true);
    phone.step(8);
    check(phone.input.controller_in_hand() == one && phone.joined == kNone && !phone.knocked, "the owner keeps the first controller beside a guest");
}

void check_pages() {
    Phone phone;
    const auto pad = make_controller(1, "First");
    settle(phone.program);
    take_in_hand(phone.program, *pad);
    phone.step(5);
    for (const auto use : {Touch::kPage, Touch::kMessage, Touch::kShow}) {
        phone.step(2, use);
        phone.tap();
        phone.step(1, use);
        check(!phone.input.touch.shown() && phone.input.pointers.pressed(0, Pointers::kLeft), "a tap on a page goes to what lies there");
    }
    phone.step(2);
    phone.tap();
    phone.step(2);
    phone.tap(Touch::kY);
    phone.step(2);
    const int glass = phone.program.find("Touch");
    check(phone.pads.pressed(glass, Controllers::kFirstButton + 3), "Y still means the map");
    phone.step(3, Touch::kPage);
    check(phone.input.touch.shown(), "opening the map keeps the buttons");
    pad->button(SDL_CONTROLLER_BUTTON_B, true);
    phone.step(1, Touch::kPage);
    check(!phone.input.touch.shown(), "a button on a page still goes back to the pad");
    pad->button(SDL_CONTROLLER_BUTTON_B, false);
    phone.step(4, Touch::kPage);
    check(phone.joined == kNone && phone.offered == kNone, "a page offers no place for touch");
}

void check_resume() {
    Phone phone;
    auto first = make_controller(1, "First");
    settle(phone.program);
    take_in_hand(phone.program, *first);
    phone.step(8);
    first.reset();
    phone.step(15);
    check(phone.input.touch.shown(), "after disconnecting, the screen is available");
    phone.tap();
    phone.step(3);
    first = make_controller(1, "First");
    phone.step(22);
    check(phone.input.touch.shown() && phone.input.lost_controller() == 0, "an idle controller coming back leaves the screen alone");
    first->axis(SDL_CONTROLLER_AXIS_LEFTX, 24000);
    phone.step();
    phone.tap();
    phone.step(3);
    phone.finger(SDL_FINGERDOWN);
    phone.step(2);
    phone.input.set_focus(false);
    phone.input.begin_step(phone.program.steps++);
    phone.input.set_focus(true);
    phone.step(6);
    check(phone.input.touch.shown() && !phone.pads.down(phone.program.find("Touch"), Controllers::kFirstButton), "resuming is neither a stick push nor a held finger");
    first->axis(SDL_CONTROLLER_AXIS_LEFTX, 0);
    phone.step();
    first->button(SDL_CONTROLLER_BUTTON_A, true);
    phone.step(3);
    check(!phone.input.touch.shown(), "a fresh press still works after resuming");
    check(phone.joined == kNone && phone.offered == kNone, "neither reconnect nor resume adds a player");
}

void check_events() {
    Phone phone;
    const auto pad = make_controller(1, "First");
    settle(phone.program);
    take_in_hand(phone.program, *pad);
    phone.step(4);
    SDL_Event finger = make_event(SDL_FINGERDOWN);
    finger.tfinger.touchId = SDL_MOUSE_TOUCHID;
    SDL_PushEvent(&finger);
    phone.step();
    check(!phone.input.touch.shown() && !phone.input.anything_pressed(), "a finger made from a mouse is no touch");
    phone.tap();
    phone.step();
    check(!phone.input.pointers.pressed(0, Pointers::kLeft) && !phone.input.tapped_beside_buttons(), "showing the buttons does not click through them");
    SDL_Event click = make_event(SDL_MOUSEBUTTONDOWN);
    click.button.which = SDL_TOUCH_MOUSEID;
    click.button.button = SDL_BUTTON_LEFT;
    SDL_PushEvent(&click);
    phone.step();
    check(phone.input.touch.shown() && !phone.input.pointers.down(0, Pointers::kLeft), "a mouse made from a finger does not hide the buttons");
    send_key(SDL_SCANCODE_AC_BACK, true);
    send_key(SDL_SCANCODE_AC_BACK, false);
    phone.step(3);
    check(phone.input.touch.shown() && phone.joined == kNone, "the phone's Back key does not count as a press on a controller");
}

void check_online() {
    Phone phone;
    const auto pad = make_controller(1, "First");
    settle(phone.program);
    take_in_hand(phone.program, *pad);
    phone.input.play(1, {1});
    phone.step(6);
    phone.tap();
    phone.step(6);
    check(phone.joined == kNone && phone.offered == kNone && !phone.input.touch.shown(), "a network game has no local join or overlay beside a pad");
    check(phone.input.held(1).down == 1 && !phone.input.feels(1, phone.program.find("First")), "the remote hero still hears only the wire");
    phone.input.play_here(1);
    phone.step(2);
    phone.tap();
    phone.step();
    check(phone.input.touch.shown(), "back home a tap works again");
}

}  // namespace
#endif

int main() {
#if SDL_VERSION_ATLEAST(2, 24, 0)
    ignore_real_controllers();
    check_change(0);
    check_change(70);
    check_title(false);
    check_title(true);
    check_other_screens();
    check_alternating();
    check_friends();
    check_pages();
    check_resume();
    check_events();
    check_online();
    SDL_Quit();
#else
    printf("this version of SDL cannot make controllers\n");
#endif
    return result();
}
