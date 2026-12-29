// Tries who plays with which controller when several people share one screen, with controllers that only exist inside SDL.
#include "system/seats.h"

#include <algorithm>
#include <array>
#include <map>

#include "tests/system_devices.h"

using namespace beyond;

#if SDL_VERSION_ATLEAST(2, 24, 0)

namespace {

constexpr int kNone = Seats::kNone;

// Two of the same kind: some versions of SDL call the second one like the first one, so these ask the device itself.
std::string own_name(SDL_GameController* device) { return SDL_JoystickName(SDL_GameControllerGetJoystick(device)); }
int find_own(const Program& program, const std::string& name) {
    for (int slot = 0; slot < Controllers::kSlots; slot++) {
        if (program.input.controllers.about(slot).rfind(name + " ", 0) == 0) return slot;
    }
    return -1;
}

// Somebody may come in, so the scripts say that in every step. Returns the controller on which somebody has shown that he is there.
int step_open(Program& program, int steps = 1) {
    int came = kNone;
    for (int i = 0; i < steps; i++) {
        program.input.seats.open();
        program.step();
        if (program.input.seats.newcomer() != kNone) came = program.input.seats.newcomer();
    }
    return came;
}
int press_open(Program& program, Device& device, int button) {
    device.button(button, true);
    int came = step_open(program);
    device.button(button, false);
    came = std::max(came, step_open(program));
    return std::max(came, step_open(program, 8));
}

void check_alone(Program& program, Device& first, Device& second, int one, int two) {
    const Seats& seats = program.input.seats;
    check(seats.player_of(one) == 0 && seats.player_of(two) == 0 && seats.player_of(kNone) == 0, "all of them are the first one's");
    check(seats.feels(0, one) && seats.feels(0, two) && !seats.feels(1, two), "and he feels each");
    take_in_hand(program, first);
    second.button(0, true);
    program.step();
    program.step();
    check(program.input.controller_in_hand() == two && seats.newcomer() == kNone, "he may change over to another one");
    second.button(0, false);
    program.step();
    take_in_hand(program, first);
    check(program.input.controller_in_hand() == one, "and back");
}

void check_newcomer(Program& program, Device& first, Device& second, int one, int two) {
    Seats& seats = program.input.seats;
    step_open(program, 3);
    check(seats.feels(0, one) && !seats.feels(0, two), "while somebody may come in, a further one is nobody's");
    second.button(0, true);
    int came = kNone, steps = 0;
    for (; came == kNone && steps < 20; steps++) {
        came = step_open(program);
        check(!program.input.anything_pressed(1), "nobody else plays yet");
    }
    check_same(came, two, "a button there says who came");
    check(steps > 1 && steps < 10, "after a moment, in which an echo would show itself: " + std::to_string(steps));
    check(program.input.controller_in_hand() == one, "the first one keeps his");
    check_same(step_open(program, 30), kNone, "somebody comes once and not in every step in which he holds the button");
    second.button(0, false);
    step_open(program, 3);

    // One device that the system shows twice.
    first.button(1, true);
    second.button(1, true);
    check_same(step_open(program, 10), kNone, "the same button on both at once is one device");
    first.button(1, false);
    second.button(1, false);
    step_open(program, 3);
    second.button(1, true);
    step_open(program);
    first.button(1, true);
    check_same(step_open(program, 10), kNone, "also if the first one's comes a step later");
    first.button(1, false);
    second.button(1, false);
    step_open(program, 5);
    first.button(0, true);
    step_open(program);
    second.button(1, true);
    check_same(step_open(program, 10), kNone, "and if one of the two has another letter there");
    first.button(0, false);
    second.button(1, false);
    step_open(program, 5);
    first.button(1, true);
    step_open(program, 5);
    check_same(press_open(program, second, 2), two, "a button while the first one holds one of his down is somebody");
    first.button(1, false);
    step_open(program, 3);

    // Whoever had asked for somebody no longer does.
    program.step();
    program.step();
    check(seats.feels(0, two), "nobody can come in any more: it is the first one's again");
}

void check_seat(Program& program, Device& first, Device& second, int one, int two) {
    Seats& seats = program.input.seats;
    seats.give(1, two);
    program.step();
    check(seats.slot_of(1) == two && seats.player_of(two) == 1 && seats.player_of(one) == 0, "the second one has it");
    check(seats.feels(1, two) && !seats.feels(0, two) && seats.feels(0, one) && !seats.feels(1, one), "each feels his own");
    check(program.input.controller_in_hand(1) == two && program.input.shows_controller(1), "and sees its buttons");
    second.button(0, true);
    program.step();
    check(program.input.anything_pressed(1) && !program.input.anything_pressed(0), "what one presses is not the other one's");
    program.step();
    program.step();
    check(program.input.controller_in_hand() == one, "and the first one still has his in his hands");
    second.button(0, false);
    first.button(0, true);
    program.step();
    check(program.input.anything_pressed(0) && !program.input.anything_pressed(1), "nor the other way round");
    first.button(0, false);
    program.step();
    for (const Uint32 type : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
        SDL_Event click = make_event(type);
        click.button.button = SDL_BUTTON_LEFT;
        SDL_PushEvent(&click);
        program.step();
        check(program.input.shows_controller() && program.input.controller_in_hand() == one, "a click may come of the second one's, and takes nothing from the first one");
    }
    check_same(step_open(program, 5), kNone, "nobody comes on a controller that has somebody");
    check_same(press_open(program, second, 3), kNone, "whatever he presses");

    seats.give(1, kNone);
    program.step();
    check(seats.slot_of(1) == kNone && seats.feels(0, two), "he has gone, and it is the first one's again");
    seats.give(0, two);
    seats.give(Seats::kMost, two);
    check(seats.player_of(two) == 0 && seats.slot_of(0) == kNone && seats.slot_of(Seats::kMost) == kNone && seats.slot_of(-1) == kNone,
          "there are no such seats");
}

// One more while two play. It may be the second one's, which the system shows twice, or a child's.
void check_further(Program& program, std::unique_ptr<Device>& first, Device& second, Device& third, int one, int two, int three) {
    Input& input = program.input;
    const Seats& seats = input.seats;
    const auto steps = [&](int count) {
        for (int i = 0; i < count; i++) program.step();
    };
    int knocks = 0;
    const auto press = [&](std::initializer_list<Device*> devices, int button) {
        for (Device* device : devices) device->button(button, true);
        knocks = 0;
        for (int i = 0; i < 8; i++) {
            program.step();
            knocks += seats.knocks();
        }
        const bool felt = input.anything_pressed(0) || seats.feels(0, three) || seats.newcomer() != kNone;
        for (Device* device : devices) device->button(button, false);
        steps(3);
        return felt;
    };
    take_in_hand(program, *first);
    input.seats.give(1, two);
    program.step();
    check(!seats.feels(0, three) && !seats.feels(1, three), "once somebody has come, nobody feels a third one");
    check(!press({&second, &third}, 0) && input.controller_in_hand() == one, "the same controller in another slot moves nobody");
    check(knocks == 0, "and nobody has knocked");
    third.button(2, true);
    program.step();
    check(!input.anything_pressed(0) && !input.anything_pressed(1), "nor does anybody else's");
    third.button(2, false);
    check(!press({&third}, 2) && input.controller_in_hand() == one, "however long");
    check(knocks == 1, "but it says once that somebody would like to play");

    // His own goes, and he takes up another one. The second one's does not count for that.
    first.reset();
    program.step();
    check(input.lost_controller() > 0, "the first one's is off");
    check(!press({&second, &third}, 1) && input.lost_controller() > 0, "what the second one presses is not him, though it comes in two slots");
    press({&third}, 2);
    check(input.lost_controller() == 0 && input.controller_in_hand() == three && seats.feels(0, three), "a third one is, when nothing else is pressed");
    first = make_controller(1, "First");
    settle(program);
    check(program.find("First") == one && !seats.feels(0, one), "now his old one is further");

    // It goes and comes back: a push of its stick is enough.
    first.reset();
    settle(program);
    input.seats.give(1, kNone);
    first = make_controller(1, "First");
    settle(program);
    take_in_hand(program, *first);
    input.seats.give(1, two);
    program.step();
    first.reset();
    program.step();
    first = make_controller(1, "First");
    settle(program);
    check(input.lost_controller() == 0 && seats.feels(0, one) && !seats.feels(0, three), "one that is back is still his");

    // With keys in his hands he takes one up in the same way.
    send_key(SDL_SCANCODE_A, true);
    send_key(SDL_SCANCODE_A, false);
    steps(3);
    check(!input.shows_controller(), "he goes on with keys");
    check(!press({&second, &third}, 0) && !input.shows_controller(), "and the second one plays with his");
    press({first.get()}, 0);
    check(input.shows_controller() && input.controller_in_hand() == one, "until he takes his up again");
    input.seats.give(1, kNone);
    program.step();
}

// Both have two of the same kind, and a break lasts so long that they fall asleep. Whichever is switched on first goes back to whoever held it.
void check_break(Program& program) {
    Input& input = program.input;
    const auto make = [&](const char* name) {
        auto device = make_controller(4, name);
        settle(program);
        return device;
    };
    auto his = make("Twin 1"), hers = make("Twin 2");
    const int one = find_own(program, "Twin 1"), two = find_own(program, "Twin 2");
    take_in_hand(program, *his);
    input.seats.give(1, two);
    program.step();
    for (const bool is_hers_first : {true, false}) {
        his.reset();
        program.step();
        hers.reset();
        settle(program);
        check(input.lost_controller() > 0 && !input.controllers.connected(two), "both are off");
        (is_hers_first ? hers : his) = make(is_hers_first ? "Twin 2" : "Twin 1");
        check(find_own(program, "Twin 2") == (is_hers_first ? two : -1) && find_own(program, "Twin 1") == (is_hers_first ? -1 : one), "one is back in its old place");
        check((input.lost_controller() > 0) == is_hers_first, "and nobody takes it for the other one's");
        (is_hers_first ? his : hers) = make(is_hers_first ? "Twin 1" : "Twin 2");
        check(find_own(program, "Twin 1") == one && find_own(program, "Twin 2") == two && input.lost_controller() == 0, "and so is the other one");
        take_in_hand(program, *his);
        check(input.controller_in_hand() == one && input.controller_in_hand(1) == two, "each has his own");
    }
    // One like them that nobody knows stands in for the one that is missing.
    his.reset();
    settle(program);
    his = make("Twin 3");
    check(find_own(program, "Twin 3") == one && input.lost_controller() == 0, "a new one of the same kind does as well");
    input.seats.give(1, kNone);
    program.step();
}

// Four of the same kind. One after the other comes in, a fifth finds no place, and after a break each of them has his own again, whichever wakes up first.
void check_four(Program& program) {
    Input& input = program.input;
    const Seats& seats = input.seats;
    std::array<std::unique_ptr<Device>, Seats::kMost> pads;
    std::array<int, Seats::kMost> slots{};
    const auto name = [](size_t who) { return "Four " + std::to_string(who); };
    const auto wake = [&](size_t who) {
        pads[who] = make_controller(6, name(who).c_str());
        settle(program);
    };
    const auto check_own = [&](const char* when) {
        for (size_t who = 0; who < pads.size(); who++) {
            check_same(find_own(program, name(who)), slots[who], std::string(when) + ": it is in its place");
            pads[who]->button(0, true);
            program.step();
            for (int other = 0; other < Seats::kMost; other++) {
                check(input.anything_pressed(other) == (other == static_cast<int>(who)), std::string(when) + ": what one presses is his alone");
            }
            pads[who]->button(0, false);
            settle(program);
            check_same(input.controller_in_hand(static_cast<int>(who)), slots[who], std::string(when) + ": he has it in his hands");
        }
    };
    for (size_t who = 0; who < pads.size(); who++) {
        wake(who);
        slots[who] = find_own(program, name(who));
    }
    take_in_hand(program, *pads[0]);
    step_open(program, 3);
    for (const size_t who : {2, 1, 3}) {  // whoever presses first comes first
        check_same(press_open(program, *pads[who], 0), slots[who], "one more has shown that he is there");
        input.seats.give(static_cast<int>(who), slots[who]);
        step_open(program, 3);
    }
    check_own("all four");

    // While there is room for one more, the first one may touch the keys and go on with his controller, however long that takes him.
    const int kept = seats.slot_of(3);
    input.seats.give(3, kNone);
    const auto type = [&](SDL_Scancode key) {
        send_key(key, true);
        const int came = step_open(program, 2);
        send_key(key, false);
        return std::max(came, step_open(program, 8));
    };
    for (const SDL_Scancode key : {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_M, SDL_SCANCODE_DOWN}) {
        for (const int pause : {10, 300}) {
            step_open(program, 601);
            check_same(type(key), kNone, "a key beside two friends");
            check(!input.shows_controller(), "the first one has the keys now");
            step_open(program, pause);
            check_same(press_open(program, *pads[0], 0), kNone, "his controller brings nobody");
            check(input.controller_in_hand() == slots[0], "and is his again");
        }
    }
    type(SDL_SCANCODE_ESCAPE);
    check_same(press_open(program, *pads[3], 0), kept, "but one that he never had is somebody else's");
    press_open(program, *pads[0], 0);
    step_open(program, 30);
    check_same(type(SDL_SCANCODE_K), Seats::kKeys, "and so are keys while he plays with it");
    input.seats.give(3, kept);
    step_open(program, 700);
    press_open(program, *pads[0], 0);
    check_own("all four again");

    auto fifth = make_controller(7, "Fifth");
    settle(program);
    const int five = program.find("Fifth");
    int knocks = 0;
    fifth->button(0, true);
    for (int i = 0; i < 8; i++) {
        program.step();
        knocks += seats.knocks();
        for (int who = 0; who < Seats::kMost; who++) check(!seats.feels(who, five) && !input.anything_pressed(who), "nobody feels a fifth one");
    }
    check(knocks == 1, "but it says once that somebody would like to play");
    fifth.reset();
    settle(program);

    for (const std::array<size_t, Seats::kMost>& order : {std::array<size_t, Seats::kMost>{0, 1, 2, 3}, {3, 2, 1, 0}, {2, 0, 3, 1}}) {
        for (auto& pad : pads) {
            pad.reset();
            program.step();
        }
        settle(program);
        check(input.lost_controller() > 0, "all of them sleep");
        for (const size_t who : order) wake(who);
        check(input.lost_controller() == 0, "nobody misses his any more");
        take_in_hand(program, *pads[0]);
        check_own("after a break");
    }

    // One of them goes home, and his place is free for whoever comes next.
    input.seats.give(2, kNone);
    step_open(program, 3);
    check(seats.slot_of(1) == slots[1] && seats.slot_of(2) == kNone && seats.slot_of(3) == slots[3], "the others keep theirs");
    check_same(press_open(program, *pads[2], 1), slots[2], "and he may come in again");
    for (int who = 1; who < Seats::kMost; who++) input.seats.give(who, kNone);
    program.step();
}

#if SDL_VERSION_ATLEAST(2, 30, 0)

// Steam's gamepads are all alike and take the first number that is free, and only a moment later it is known which controller each of them stands for.
std::map<std::string, std::string> stands_for;

void check_steam(Program& program) {
    Input& input = program.input;
    const auto make = [&](const char* name, const char* known) {
        stands_for[name] = known;
        auto device = make_controller(5, name);
        settle(program);
        return device;
    };
    const auto tell = [&](const char* name, const char* controller) {
        stands_for[name] = controller;
        for (int i = 0; i < SDL_NumJoysticks(); i++) {
            SDL_Event event = make_event(SDL_CONTROLLERSTEAMHANDLEUPDATED);
            event.cdevice.which = SDL_JoystickGetDeviceInstanceID(i);
            SDL_PushEvent(&event);
        }
        settle(program);
    };
    auto first = make("Pad 0", "his"), second = make("Pad 1", "hers");
    const int one = find_own(program, "Pad 0"), two = find_own(program, "Pad 1");
    take_in_hand(program, *first);
    input.seats.give(1, two);
    program.step();
    const auto sleep = [&] {
        first.reset();
        program.step();
        second.reset();
        settle(program);
        check(input.lost_controller() > 0 && !input.controllers.connected(one) && !input.controllers.connected(two), "both sleep");
    };
    for (const char* at_first : {"", "his"}) {
        sleep();
        first = make("Pad 0", at_first);  // hers has woken up, and Steam gives it the first number
        check(find_own(program, "Pad 0") == one, "nobody knows yet that it is hers");
        tell("Pad 0", "hers");
        check(find_own(program, "Pad 0") == two && input.lost_controller() > 0, "it goes to its place, and his is still missed");
        first->button(0, true);
        program.step();
        check(input.anything_pressed(1) && !input.anything_pressed(0), "what she presses is hers");
        first->button(0, false);
        settle(program);
        second = make("Pad 1", at_first);
        check(find_own(program, "Pad 1") == one && input.lost_controller() == 0, "the other one is his");
        tell("Pad 1", "his");
        take_in_hand(program, *second);
        check(find_own(program, "Pad 1") == one && input.controller_in_hand() == one && input.controller_in_hand(1) == two, "and so it stays");
        // They change their numbers in Steam while both are awake: then they want to change places.
        tell("Pad 0", "his");
        tell("Pad 1", "hers");
        check(find_own(program, "Pad 0") == two && find_own(program, "Pad 1") == one, "nobody moves who is there");
        tell("Pad 0", "hers");
        tell("Pad 1", "his");
        sleep();
        first = make("Pad 0", "his");
        second = make("Pad 1", "hers");
        check(find_own(program, "Pad 0") == one && find_own(program, "Pad 1") == two && input.lost_controller() == 0, "whoever is known at once goes to his place at once");
        take_in_hand(program, *first);
    }
    input.seats.give(1, kNone);
    program.step();
}

#endif

// Keys and one controller are enough for two. But whoever is alone changes from one to the other, too.
void check_keys(Program& program, Device& first, int one) {
    Input& input = program.input;
    Seats& seats = input.seats;
    constexpr int kKeys = Seats::kKeys, kWhile = 601;  // steps
    const auto type = [&](SDL_Scancode key, int steps = 2) {
        send_key(key, true);
        const int came = step_open(program, steps);
        send_key(key, false);
        return std::max(came, step_open(program, 8));
    };

    send_key(SDL_SCANCODE_RETURN, true);
    send_key(SDL_SCANCODE_RETURN, false);
    for (int i = 0; i < 70; i++) program.step();
    check(!input.shows_controller(), "in the menu he has used keys");
    step_open(program, 2);
    check(seats.feels(0, one), "which do not hold him");
    check_same(press_open(program, first, 0), kNone, "so a controller is his");
    check(input.shows_controller() && input.controller_in_hand() == one, "and he has taken it up");

    // Somebody else has the keys.
    send_key(SDL_SCANCODE_K, true);
    step_open(program);
    check(!seats.feels(0, kKeys) && !input.anything_pressed(0) && !input.anything_pressed(1), "a key beside it moves nobody");
    send_key(SDL_SCANCODE_K, false);
    check_same(step_open(program, 8), kKeys, "it is somebody else");
    check(input.shows_controller() && input.controller_in_hand() == one, "and the first one keeps what he has");
    seats.give(1, kKeys);
    program.step();
    check(seats.feels(1, kKeys) && !seats.feels(0, kKeys) && seats.player_of(kKeys) == 1 && seats.several(), "that one has them");
    check(!input.shows_controller(1) && input.controller_in_hand(1) == kNone && seats.slot_of(1) == kKeys, "and sees keys");
    for (const SDL_Scancode key : {SDL_SCANCODE_K, SDL_SCANCODE_ESCAPE}) {
        send_key(key, true);
        program.step();
        check(input.anything_pressed(1) && !input.anything_pressed(0) && input.shows_controller(), "what is pressed there is his alone");
        input.clear();
        check(input.keyboard.down(Keyboard::kAnyKey), "and the first one cannot take it from him");
        send_key(key, false);
        program.step();
    }
    first.button(1, true);
    program.step();
    check(input.anything_pressed(0) && !input.anything_pressed(1), "nor the other way round");
    first.button(1, false);
    program.step();
    seats.give(1, kNone);
    program.step();
    check(seats.feels(0, kKeys), "he has gone, and they are the first one's again");

    // Now that one plays with keys, and somebody else has the controller.
    check_same(type(SDL_SCANCODE_W), kNone, "he goes on with them at once");
    check(!input.shows_controller() && !seats.feels(0, one), "and a controller beside them is nobody's");
    check_same(press_open(program, first, 0), one, "a button there is somebody else, also when no key is down");
    send_key(SDL_SCANCODE_W, true);
    step_open(program, 30);
    check_same(press_open(program, first, 0), one, "and when he walks");
    send_key(SDL_SCANCODE_W, false);
    check(!input.shows_controller(), "he keeps his keys");

    // After a while he may have put them away himself. If a key comes all the same nobody can have both.
    const auto check_taken = [&](const char* name) {
        check(input.shows_controller() && input.controller_in_hand() == one, std::string(name) + ": he has taken up the controller");
        check_same(type(SDL_SCANCODE_K), one, std::string(name) + ": but if a key comes all the same, whoever has the controller is somebody else");
        check(!input.shows_controller() && seats.feels(0, kKeys) && !seats.feels(0, one), std::string(name) + ": and the hero belongs to whoever had him first");
    };
    step_open(program, kWhile);
    check_same(press_open(program, first, 0), kNone, "nobody has touched the keys for a while, so a button is his");
    check_taken("a button after a while");
    step_open(program, 60);
    first.axis(0, 32000);
    check_same(step_open(program, 8), kNone, "whoever walks at once is he himself");
    first.axis(0, 0);
    step_open(program, 3);
    check_taken("a stick after a moment");
    send_key(SDL_SCANCODE_W, true);
    step_open(program, 5);
    first.axis(0, 32000);
    check_same(step_open(program, 8), kNone, "while he walks with keys a stick is nobody");
    check(!input.shows_controller() && !seats.feels(0, one), "and moves nobody");
    first.axis(0, 0);
    step_open(program, 3);
    check_same(press_open(program, first, 11), one, "but the cross is somebody else");
    send_key(SDL_SCANCODE_W, false);
    step_open(program, kWhile);
    press_open(program, first, 0);
    step_open(program, 300);
    check_same(type(SDL_SCANCODE_W), kNone, "and the other way round: he walks at once with keys");
    check(!input.shows_controller(), "which he has taken up");
    check_same(press_open(program, first, 0), kKeys, "unless he presses something on the controller soon");
    check(input.shows_controller() && input.controller_in_hand() == one, "which he has kept, then");

    // What nobody plays with brings nobody.
    step_open(program, kWhile);
    press_open(program, first, 0);
    step_open(program, kWhile);
    press_open(program, first, 0);
    for (const SDL_Scancode key : {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F1, SDL_SCANCODE_TAB}) {
        check_same(type(key), kNone, "a key that is for a page or for the system");
        check_same(press_open(program, first, 0), kNone, "and his controller is still his");
        check(input.controller_in_hand() == one && input.shows_controller(), "at once");
    }
    for (const Uint32 kind : {SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP}) {
        SDL_Event click = make_event(kind);
        click.button.button = SDL_BUTTON_LEFT;
        SDL_PushEvent(&click);
        step_open(program);
    }
    check_same(press_open(program, first, 0), kNone, "nor does a click");

    // The page where the game waits for him.
    const auto in_page = [&](auto press) {
        press();
        int came = kNone;
        for (int i = 0; i < 8; i++) {
            seats.open(true);
            program.step();
            came = std::max(came, seats.newcomer());
        }
        return came;
    };
    check_same(in_page([] { send_key(SDL_SCANCODE_DOWN, true); }), kNone, "there he may use both");
    check(!input.shows_controller(), "one after the other");
    check_same(in_page([&] { send_key(SDL_SCANCODE_DOWN, false), first.button(0, true); }), kNone, "as he likes");
    first.button(0, false);
    step_open(program, 3);
    check(input.shows_controller(), "and goes on with what he has used last");

    // A system that makes keys of a controller. They come at the same time as a button, and at any place on the way of a stick.
    first.button(1, true);
    check_same(type(SDL_SCANCODE_X), kNone, "a key that comes of a button");
    first.button(1, false);
    step_open(program, 5);
    int came = kNone;
    for (int i = 1; i <= 20; i++) {
        first.axis(0, i * 1600);
        if (i == 14) send_key(SDL_SCANCODE_D, true);
        came = std::max(came, step_open(program));
    }
    check_same(std::max(came, step_open(program, 8)), kNone, "or of a stick that somebody pushes slowly");
    check(input.shows_controller() && input.controller_in_hand() == one, "is his");
    check_same(press_open(program, first, 0), kNone, "like every button there");
    check_same(type(SDL_SCANCODE_K), kKeys, "but one that comes while the stick rests is somebody");
    send_key(SDL_SCANCODE_D, false);
    first.axis(0, 0);
    step_open(program, 3);
}

// In a quiet room, where a light may ask for a friend.
struct Quiet {
    Program& program;
    int step(int steps) {
        int came = kNone;
        for (int i = 0; i < steps; i++) {
            program.input.seats.open(false, true);
            program.step();
            came = std::max(came, program.input.seats.newcomer());
        }
        return came;
    }
    int type(SDL_Scancode key) {
        send_key(key, true);
        const int came = step(4);
        send_key(key, false);
        return std::max(came, step(8));
    }
    int press(Device& pad, int button) {
        pad.button(button, true);
        const int came = step(4);
        pad.button(button, false);
        return std::max(came, step(8));
    }
};

// Somebody alone goes back and forth between a controller and the keys, soon and after a while. Nobody comes, and no light asks.
void check_back_and_forth(Program& program) {
    Input& input = program.input;
    const auto pad = make_controller(1, "First");
    settle(program);
    take_in_hand(program, *pad);
    const int one = program.find("First");
    Quiet quiet{program};
    quiet.step(30);
    quiet.press(*pad, 0);
    for (const SDL_Scancode key : {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_M, SDL_SCANCODE_RETURN}) {
        for (const int pause : {70, 240, 900}) {
            const std::string when = " " + std::to_string(pause) + " steps later, key " + std::to_string(key);
            quiet.step(pause);
            check_same(quiet.type(key), kNone, "he takes the keys" + when);
            check(!input.shows_controller() && input.seats.invitation() == kNone, "and no light asks who has them" + when);
            check_same(quiet.type(SDL_SCANCODE_RETURN), kNone, "nor is Enter an answer" + when);
            quiet.step(pause);
            for (int i = 0; i < 3; i++) check_same(quiet.press(*pad, SDL_CONTROLLER_BUTTON_START), kNone, "Start on his controller brings nobody" + when);
            check(input.controller_in_hand() == one && input.seats.invitation() == kNone, "and it is his" + when);
        }
    }
}

// Two people with the keys and one controller. She presses once while he walks, or while he stands still and then goes on.
void check_couple(Program& program, int rest, int answer) {
    Input& input = program.input;
    const auto pad = make_controller(1, "First");
    settle(program);
    const int one = program.find("First");
    const std::string when = " after " + std::to_string(rest) + " steps";
    Quiet quiet{program};
    quiet.step(70);
    quiet.type(SDL_SCANCODE_W);
    check(!input.shows_controller(), "he plays with the keys");
    quiet.step(rest);
    int came = quiet.press(*pad, 0);
    if (answer) {
        check(came == kNone && input.controller_in_hand() == one, "she presses once, and nobody knows yet who it is" + when);
        quiet.step(answer);
        came = quiet.type(SDL_SCANCODE_W);
    }
    check_same(came, one, "she is in" + when);
    check(!input.shows_controller() && input.seats.feels(0, Seats::kKeys), "and he has his hero" + when);
}

// The light asks on a controller that nobody has touched, and Start there is the answer.
void check_answer(Program& program) {
    const auto pad = make_controller(1, "First");
    settle(program);
    const int one = program.find("First");
    Quiet quiet{program};
    quiet.step(70);
    quiet.type(SDL_SCANCODE_W);
    quiet.step(300);
    check_same(program.input.seats.invitation(), one, "a light asks on a controller that nobody has touched");
    check_same(quiet.press(*pad, SDL_CONTROLLER_BUTTON_START), one, "and Start there is the answer");
    check(!program.input.shows_controller(), "he keeps the keys");
}

// Whether the buttons on the glass are there after a finger. In each step there are as many pictures as heroes who are apart, and each of them says what it is.
bool brings(Program& program, std::initializer_list<TouchControls::Use> pictures) {
    const auto play = [&](int steps) {
        for (int i = 0; i < steps; i++) {
            step_open(program);
            for (const TouchControls::Use use : pictures) program.input.touch.set_use(use);
        }
    };
    const auto send = [](Uint32 type) {
        SDL_Event event = make_event(type);
        event.tfinger.fingerId = 5;
        event.tfinger.x = event.tfinger.y = 0.5f;
        SDL_PushEvent(&event);
    };
    play(3);
    send(SDL_FINGERDOWN);
    play(2);
    send(SDL_FINGERUP);
    play(2);
    return program.input.touch.shown();
}

// A finger beside a real controller brings up no buttons on a page, a question or a message. They are there to be touched.
void check_finger(Program& program) {
    using Touch = TouchControls;
    const auto first = make_controller(1, "First"), second = make_controller(2, "Second");
    settle(program);
    take_in_hand(program, *first);
    const int one = program.find("First"), two = program.find("Second");
    step_open(program, 3);
    check(!program.input.touch.shown(), "beside a controller there are no buttons on the glass");
    check(!brings(program, {Touch::kPage}), "a finger on a page brings up none");
    check(!brings(program, {Touch::kMessage}) && !brings(program, {Touch::kShow}), "nor does one on a message");
    check(!brings(program, {Touch::kPage, Touch::kPlay}) && !brings(program, {Touch::kPlay, Touch::kPage}), "nor does one while one of two has a page open");
    check(program.input.controller_in_hand() == one, "he keeps his controller");
    check_same(press_open(program, *second, 0), two, "and somebody may come in with another one, whatever is open");
    check(brings(program, {Touch::kPlay}), "a finger on the game brings them up");
    check(brings(program, {Touch::kPage}), "and they stay when a page opens");
}

// Before the first adventure nobody says what a picture is, and whoever touches the title plays on the glass.
void check_finger_on_title(Program& program) {
    const auto first = make_controller(1, "First");
    settle(program);
    take_in_hand(program, *first);
    step_open(program, 3);
    check(!program.input.touch.shown() && brings(program, {}), "a finger on the title brings up the buttons");
}

}  // namespace

int main() {
    ignore_real_controllers();
    {
        Program program(true);
        auto first = make_controller(1, "First");
        const auto second = make_controller(2, "Second");
        settle(program);
        const int one = program.find("First"), two = program.find("Second");
        check(one >= 0 && two >= 0 && one != two, "two controllers");
        if (one >= 0 && two >= 0) {
            check_alone(program, *first, *second, one, two);
            check_newcomer(program, *first, *second, one, two);
            check_seat(program, *first, *second, one, two);
            {
                const auto third = make_controller(3, "Third");
                settle(program);
                check_further(program, first, *second, *third, one, two, program.find("Third"));
            }
            settle(program);
            check_keys(program, *first, one);
        }
    }
    {
        Program program(true);
        program.input.controllers.tell_apart_by([](SDL_GameController* device) { return own_name(device); });
        settle(program);
        check_break(program);
    }
    {
        Program program(true);
        program.input.controllers.tell_apart_by([](SDL_GameController* device) { return own_name(device); });
        settle(program);
        check_four(program);
    }
    {
        Program program(true);
        check_back_and_forth(program);
    }
    {
        Program program(true);
        check_answer(program);
    }
    for (const auto& [rest, answer] : {std::pair{0, 0}, {30, 0}, {300, 60}, {300, 200}}) {
        Program program(true);
        check_couple(program, rest, answer);
    }
    {
        Program program(true);
        check_finger(program);
    }
    {
        Program program(true);
        check_finger_on_title(program);
    }
#if SDL_VERSION_ATLEAST(2, 30, 0)
    {
        Program program(true);
        program.input.controllers.tell_apart_by([](SDL_GameController* device) { return stands_for[own_name(device)]; });
        settle(program);
        check_steam(program);
    }
#endif
    SDL_Quit();
    return result();
}

#else

int main() {
    printf("this version of SDL cannot make controllers\n");
    return 0;
}

#endif
