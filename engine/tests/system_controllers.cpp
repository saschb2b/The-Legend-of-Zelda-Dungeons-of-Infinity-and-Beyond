// Tries controllers that only exist inside SDL: buttons, sticks, coming and going, unknown ones, rumble, and the scripted one.
#include "tests/system_devices.h"

#include <cmath>

#include "system/platform.h"

using namespace beyond;

#if SDL_VERSION_ATLEAST(2, 24, 0)

namespace {

constexpr int kB = 32769, kA = 32770, kX = 32771, kY = 32772;  // gp_face1 to gp_face4, as the game calls them

void check_buttons(Program& program) {
    const Controllers& pads = program.input.controllers;
    const auto device = make_controller(1, "First");
    check(device->there(), "SDL makes a controller");
    program.step();
    const int slot = program.find("First");
    check(slot >= 0 && pads.connected(slot), "it is connected at the next step");
    if (slot < 0) return;
    check(pads.mapping(slot).find("leftx:") != std::string::npos, "it has a mapping: " + pads.mapping(slot));
    check_same<int>(pads.button_count(slot), SDL_CONTROLLER_BUTTON_MAX, "buttons");
    check_same<int>(pads.axis_count(slot), SDL_CONTROLLER_AXIS_MAX, "axes");

    // SDL's buttons in SDL's order. The lower button is the A of a controller that nobody knows, and the right one its B.
    constexpr int kNumbers[] = {32770, 32769, 32771, 32772, 32777, 32799, 32778, 32779, 32780, 32773, 32774,
                                32781, 32782, 32783, 32784, 32800, 32804, 32805, 32806, 32807, 32808};
    static_assert(SDL_arraysize(kNumbers) == SDL_CONTROLLER_BUTTON_MAX);
    SDL_GameControllerAddMapping((pads.mapping(slot) + ",touchpad:b20,").c_str());  // SDL leaves that one out
    take_in_hand(program, *device);
    for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) {
        const std::string name = "button " + std::to_string(kNumbers[button]);
        device->button(button, true);
        program.step();
        for (const int number : kNumbers) {
            check(pads.down(slot, number) == (number == kNumbers[button]), name + " down, " + std::to_string(number));
        }
        check(pads.pressed(slot, kNumbers[button]) && !pads.released(slot, kNumbers[button]), name + " pressed");
        check(pads.value(slot, kNumbers[button]) == 1, name + " value");
        check(pads.down(slot, button) && pads.pressed(slot, button), name + " by the device's own number");
        program.step();
        check(pads.down(slot, kNumbers[button]) && !pads.pressed(slot, kNumbers[button]), name + " held");
        if (button == SDL_CONTROLLER_BUTTON_GUIDE) SDL_Delay(300);  // SDL never reports a shorter press for this one
        device->button(button, false);
        program.step();
        check(!pads.down(slot, kNumbers[button]) && pads.released(slot, kNumbers[button]), name + " released");
        program.step();
        check(!pads.released(slot, kNumbers[button]), name + " at rest");
    }

    // Between two steps.
    device->button(0, true);
    device->button(0, false);
    program.step();
    check(pads.down(slot, kA) && pads.pressed(slot, kA) && !pads.released(slot, kA), "a short press counts for one step");
    program.step();
    check(!pads.down(slot, kA) && !pads.pressed(slot, kA) && pads.released(slot, kA), "and ends in the next one");
    device->button(0, true);
    program.step();
    device->button(0, false);
    device->button(0, true);
    program.step();
    check(pads.down(slot, kA) && pads.pressed(slot, kA) && pads.released(slot, kA), "let go and pressed again in one step");
    device->button(0, false);
    program.step();

    for (const int other : {-1, Controllers::kSlots, 1000}) {
        check(!pads.connected(other) && pads.name(other).empty(), "no such slot");
        check(!pads.down(other, kA) && pads.axis(other, 32785) == 0, "nobody presses anything there");
        check(pads.button_count(other) == 0 && pads.hat(other, 0) == 0, "nothing in it");
    }
    for (const int other : {-1, 21, 32768, 32785, 32798, 32809}) check(!pads.down(slot, other), "no such button");
}

// A small one without shoulders, triggers and sticks.
void check_missing_buttons(Program& program) {
    Controllers& pads = program.input.controllers;
    auto device = make_controller(21, "Small");  // a number of its own: some versions of SDL give the name in its list to all with the same one
    program.step();
    const int slot = program.find("Small");
    if (slot < 0) return check(false, "no controller for the missing buttons");
    for (int button = kB; button <= Controllers::kLastButton; button++) check(pads.has(slot, button), "it has button " + std::to_string(button));
    SDL_GameControllerAddMapping((pads.mapping(slot).substr(0, 32) + ",Small,a:b0,b:b1,back:b4,start:b6,dpup:b11,").c_str());
    check(pads.has(slot, kB) && pads.has(slot, kA) && pads.has(slot, Controllers::kSelect), "buttons that its list names");
    for (const int button : {kY, 32773, 32774, Controllers::kLeftTrigger, Controllers::kRightTrigger, Controllers::kLeftStick, Controllers::kRightStick}) {
        check(!pads.has(slot, button), "and one that it doesn't, " + std::to_string(button));
    }
    SDL_GameControllerAddMapping((pads.mapping(slot).substr(0, 32) + ",Small,a:b0,b:b1,leftx:a0,lefty:a1,righttrigger:b7,").c_str());
    for (int axis = 0; axis < 4; axis++) check(pads.has(slot, Controllers::kFirstAxis + axis) == (axis < 2), "one stick, axis " + std::to_string(axis));
    check(!pads.has(slot, Controllers::kLeftStick) && pads.has(slot, Controllers::kRightTrigger), "which cannot be pressed, and a trigger that is a button");
    check(pads.has(-1, Controllers::kRightStick), "nobody knows what no controller has");

    // One that has gone is still known for what it was.
    check(!pads.miss(slot) && !pads.miss(-1) && !pads.miss(Controllers::kMissing) && !pads.miss(Controllers::kSlots), "nobody is missing");
    device.reset();
    program.step();
    check(pads.miss(slot) && pads.find_missing() == Controllers::kMissing && !pads.connected(Controllers::kMissing), "it is gone");
    check(pads.has(Controllers::kMissing, kA) && pads.has(Controllers::kMissing, Controllers::kRightTrigger), "it had these buttons");
    for (const int button : {kX, Controllers::kSelect, Controllers::kLeftStick, Controllers::kLastAxis}) {
        check(!pads.has(Controllers::kMissing, button), "and none like " + std::to_string(button));
    }
    check(pads.has(Controllers::kMissing, 0) && pads.has(Controllers::kMissing, Controllers::kGuide), "of others nobody knows");
    device = make_controller(21, "Small");
    program.step();
    check_same(pads.find_missing(), slot, "it is back");
}

// Handhelds, whose lists name sticks that some of them do not have.
void check_missing_sticks() {
    Program program(false);
    Controllers& pads = program.input.controllers;
    const auto sticks = [&pads] { return pads.has(0, Controllers::kLeftStick) + pads.has(0, Controllers::kRightStick); };
    pads.add_script({}, ControllerKind::kHandheld);
    check_same(sticks(), 2, "sticks of a handheld, if nobody says how many");
    for (const int number : {0, 1, 2}) {
        set_environment("ANALOG_STICKS", std::to_string(number));
        check_same(sticks(), number, "sticks of a handheld");
        check(pads.has(0, Controllers::kFirstAxis) == (number > 0) && pads.has(0, Controllers::kLastAxis) == (number > 1), "that can be pushed");
        check(pads.has(0, kB) && pads.has(0, Controllers::kLeftTrigger), "it has everything else");
    }
    set_environment("ANALOG_STICKS", "0");
    pads.add_script({}, ControllerKind::kNintendo);
    check_same(sticks(), 2, "sticks of a controller that is connected to a handheld");
    set_environment("ANALOG_STICKS", "");
    pads.add_script({}, ControllerKind::kNintendo, true);
    check(sticks() == 0 && !pads.has(0, Controllers::kFirstAxis) && !pads.has(0, Controllers::kLeftTrigger), "a small one has neither sticks nor lower shoulders");
    check(pads.has(0, kY) && pads.has(0, 32774) && pads.has(0, 32784), "but everything else");
}

void check_axes(Program& program) {
    Controllers& pads = program.input.controllers;
    const auto device = make_controller(1, "First");
    settle(program);
    const int slot = program.find("First");
    if (slot < 0) return check(false, "no controller for the axes");
    const auto close = [](double a, double b) { return std::fabs(a - b) < 0.0001; };

    pads.set_dead_zone(slot, 0);
    device->axis(0, -32768);
    program.step();
    check(pads.axis(slot, 32785) == 0, "the first push of another device shows one step later, see system_input.cpp");
    for (int axis = 0; axis < 4; axis++) {
        const std::string name = "axis " + std::to_string(32785 + axis);
        for (const int value : {-32768, -16384, 0, 16384, 32767}) {
            device->axis(axis, value);
            program.step();
            check(close(pads.axis(slot, 32785 + axis), std::max(-1.0, value / 32767.0)), name + " at " + std::to_string(value));
            check(close(pads.axis(slot, axis), std::max(-1.0, value / 32767.0)), name + " by the device's own number");
        }
        device->axis(axis, 0);
    }
    pads.set_dead_zone(slot, 0.2);
    check(pads.dead_zone(slot) == 0.2, "dead zone");
    // 0.5 and 0.9 are the examples in GameMaker's manual.
    constexpr std::pair<double, double> kPlaces[] = {{0.1, 0},  {0.2, 0},  {0.5, 0.375},   {0.9, 0.875},
                                                     {1, 1},    {-0.1, 0}, {-0.5, -0.375}, {-1, -1}};
    for (const auto [value, expected] : kPlaces) {
        device->axis(0, static_cast<int>(std::lround(value * 32767)));
        program.step();
        check(close(pads.axis(slot, 32785), expected), "dead zone at " + std::to_string(value));
    }
    device->axis(0, 0);

    // A trigger rests at one end.
    for (const int trigger : {0, 1}) {
        const int number = 32775 + trigger;
        const std::string name = "trigger " + std::to_string(number);
        check(!pads.down(slot, number) && pads.value(slot, number) == 0, name + " at rest");
        const auto pull = [&](double part) {
            device->axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT + trigger, static_cast<int>(std::lround(part * 65535)) - 32768);
        };
        pull(0.3);
        program.step();
        check(!pads.down(slot, number) && close(pads.value(slot, number), 0.3), name + " pulled a little");
        pull(0.7);
        program.step();
        check(pads.pressed(slot, number) && close(pads.value(slot, number), 0.7), name + " pulled");
        pull(1);
        program.step();
        check(pads.down(slot, number) && !pads.pressed(slot, number) && close(pads.value(slot, number), 1), name + " to the end");
        pull(0);
        program.step();
        check(pads.released(slot, number) && pads.value(slot, number) == 0, name + " let go");
        pull(1);
        pull(0);
        program.step();
        check(pads.pressed(slot, number), name + " for a short time");
        program.step();
    }
}

// Some remote controls are controllers, too.
void check_silent_triggers(Program& program) {
    const Controllers& pads = program.input.controllers;
    const auto device = make_controller(22, "Remote");
    device->axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 0);
    settle(program);
    const int slot = program.find("Remote");
    check(slot >= 0 && pads.value(slot, 32775) == 0 && !pads.down(slot, 32775), "a trigger that says nothing is not pressed");
    device->axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, -32768);
    program.step();
    device->axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 32767);
    program.step();
    check(pads.value(slot, 32775) == 1 && pads.down(slot, 32775), "and from then on it counts");
}

void check_coming_and_going(Program& program) {
    const Controllers& pads = program.input.controllers;
    auto first = make_controller(1, "First");
    auto second = make_controller(2, "Second");
    program.step();
    const int slot = program.find("First"), other = program.find("Second");
    check(slot >= 0 && other >= 0 && slot != other, "two controllers");
    if (slot < 0 || other < 0) return;
    first->button(0, true);
    second->button(0, true);
    program.step();
    first.reset();
    program.step();
    check(!pads.connected(slot) && !pads.down(slot, kA) && pads.name(slot).empty(), "one is gone");
    check_same(pads.mapping(slot), "no mapping", "the mapping of an empty slot");
    check(pads.connected(other) && pads.down(other, kA), "the other one stays where it is");

    const auto third = make_controller(3, "Third");
    program.step();
    check(program.find("Third") >= 0 && program.find("Third") != slot, "another one does not take the free slot at once");
    first = make_controller(1, "First");
    program.step();
    check_same(program.find("First"), slot, "the first one gets its slot back");
    check(!pads.down(slot, kA), "with its buttons at rest");

    // More than there is room for.
    std::vector<std::unique_ptr<Device>> many;
    for (Uint16 i = 4; i < 14; i++) many.push_back(make_controller(i, ("Number " + std::to_string(i)).c_str()));
    program.step();
    int connected = 0;
    for (int i = 0; i < Controllers::kSlots; i++) connected += pads.connected(i);
    check_same(connected, Controllers::kSlots, "all slots are taken");
    check(program.find("First") == slot && program.find("Second") == other, "the first ones stay");
    many.clear();
    program.step();
    check(program.find("Number 4") < 0 && program.find("Third") >= 0, "the others are gone");
    const auto late = make_controller(20, "Late");
    program.step();
    check(program.find("Late") >= 0, "a new one finds a slot that others had");
}

void check_unknown_joysticks(Program& program) {
    const Controllers& pads = program.input.controllers;
    const Device joystick(SDL_JOYSTICK_TYPE_UNKNOWN, 12, 4, 1, 14, "Unknown");
    const Device sensor(SDL_JOYSTICK_TYPE_UNKNOWN, 0, 3, 0, 15, "Sensor");
    program.step();
    const int slot = program.find("Unknown");
    check(slot >= 0, "a joystick that SDL does not know counts as a controller");
    check(program.find("Sensor") < 0, "something without buttons does not");
    if (slot < 0) return;
    check_same(pads.hat_count(slot), 1, "hats");
    Device& device = const_cast<Device&>(joystick);
    constexpr std::pair<int, int> kButtons[] = {{0, kA}, {1, kB}, {4, 32773}, {6, 32775},
                                                {7, 32776}, {8, 32777}, {9, 32778}, {11, 32780}};
    take_in_hand(program, device);
    for (const auto [button, number] : kButtons) {
        device.button(button, true);
        program.step();
        check(pads.pressed(slot, number), "button " + std::to_string(button) + " is " + std::to_string(number));
        check(pads.value(slot, number) == 1, "and its value is 1");
        device.button(button, false);
        program.step();
        check(!pads.down(slot, number), "button " + std::to_string(button) + " let go");
    }
    constexpr std::pair<Uint8, int> kPlaces[] = {
        {SDL_HAT_UP, 32781}, {SDL_HAT_DOWN, 32782}, {SDL_HAT_LEFT, 32783}, {SDL_HAT_RIGHT, 32784}};
    for (const auto [place, number] : kPlaces) {
        device.hat(0, place);
        program.step();
        check(pads.pressed(slot, number) && pads.hat(slot, 0) == place, "hat " + std::to_string(number));
    }
    device.hat(0, SDL_HAT_CENTERED);

    Device ten(SDL_JOYSTICK_TYPE_UNKNOWN, 10, 2, 0, 17, "Unknown with ten");
    program.step();
    const int middle = program.find("Unknown with ten");
    take_in_hand(program, ten);
    for (const auto [button, number] : {std::pair{6, 32775}, {7, 32776}, {8, 32777}, {9, 32778}}) {
        ten.button(button, true);
        program.step();
        check(pads.pressed(middle, number), "of ten buttons, number " + std::to_string(button) + " is " + std::to_string(number));
        ten.button(button, false);
    }
    check(!pads.has(middle, Controllers::kRightStick), "and no stick can be pressed");

    const Device small(SDL_JOYSTICK_TYPE_UNKNOWN, 8, 2, 0, 16, "Unknown and small");
    program.step();
    const int other = program.find("Unknown and small");
    check(other >= 0 && pads.has(other, 32774) && pads.has(other, Controllers::kSelect), "a small one that nobody knows");
    check(!pads.has(other, Controllers::kRightStick) && !pads.has(other, Controllers::kLeftTrigger), "has no stick to press and no triggers");
}

void check_rumble(Program& program) {
    Controllers& pads = program.input.controllers;
    const auto device = make_controller(1, "First");
    program.step();
    const int slot = program.find("First");
    if (slot < 0) return check(false, "no controller for the rumble");
    std::vector<Rumble>& felt = device->rumbles;
    const auto wait = [&](double length) {
        for (const double end = seconds() + length; seconds() < end; SDL_Delay(4)) program.step();
    };

    pads.rumble(slot, 0.5, 1, 0.15);
    wait(0.4);
    check_same<size_t>(felt.size(), 2, "rumble begins and ends");
    if (felt.size() == 2) {
        check(felt[0].left == 32768 && felt[0].right == 65535 && felt[1].left == 0 && felt[1].right == 0, "with its strength");
        // Not less than asked for. It may be a little more, because it ends at a step.
        check(felt[1].time - felt[0].time > 0.14 && felt[1].time - felt[0].time < 0.35, "and its length");
    }

    felt.clear();
    pads.rumble(slot, 2, -1);
    wait(1.3);
    check(felt.size() == 1 && felt[0].left == 65535 && felt[0].right == 0, "rumble without an end goes on without a gap");
    program.input.set_focus(false);
    program.step();
    check(felt.size() == 2 && felt[1].left == 0, "it rests without the focus");
    program.input.set_focus(true);
    program.step();
    check(felt.size() == 3 && felt[2].left == 65535, "and goes on");
    pads.rumble(slot, 0, 0);
    program.step();
    check(felt.size() == 4 && felt[3].left == 0, "until it is stopped");
}

// The Switch only says that a controller is there, and no word of the joystick that it is for SDL.
void check_silent_joystick() {
    Program program(true);
    SDL_EventState(SDL_JOYDEVICEADDED, SDL_DISABLE);
    const auto device = make_controller(1, "First");
    SDL_EventState(SDL_JOYDEVICEADDED, SDL_ENABLE);
    SDL_Event event = make_event(SDL_CONTROLLERDEVICEADDED);
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (std::string(SDL_JoystickNameForIndex(i)) == "First") event.cdevice.which = i;
    }
    SDL_PushEvent(&event);
    program.step();
    const int slot = program.find("First");
    check(slot >= 0 && program.input.controllers.connected(slot), "a controller that SDL does not call a joystick");
    device->button(0, true);
    program.step();
    check(program.input.controllers.down(slot, kA), "and its button");
}

void check_script() {
    Program program(false);
    Controllers& pads = program.input.controllers;
    pads.add_script({{3, 0, 5}, {4, 15, 6}, {4, 6, 5}, {5, 0, 6}, {2, 99, 9}});
    program.steps = 0;
    const auto device = make_controller(1, "First");
    program.step();
    check(pads.connected(0) && pads.name(0) == "Script" && !pads.connected(1), "only the script is connected, from the first step on");
    check_same(pads.button_count(0), 16, "its buttons");
    send_key(SDL_SCANCODE_A, true);
    for (int64_t step = 1; step < 8; step++) {
        program.step();
        const std::string name = "script in step " + std::to_string(step);
        check(pads.down(0, 32769) == (step >= 3 && step < 6), name + ", first button");
        check(pads.pressed(0, 32769) == (step == 4) && pads.released(0, 32769) == (step == 6), name + ", first button changes");  // Controllers::take_up
        check(pads.down(0, 32784) == (step == 4 || step == 5), name + ", last button");
        check(pads.value(0, 32775) == (step == 4) && pads.axis(0, 32785) == 0, name + ", trigger and stick");
        check(!program.input.keyboard.down('A'), name + ", keys do not count");
    }
}

// A gamepad of which Android only gives the keys. It is there from the first one on, until somebody touches the glass.
void check_keys() {
    Program program(true);
    Input& input = program.input;
    Controllers& pads = input.controllers;
    check(!pads.any(), "nobody is there");
    pads.press_key(-96);
    pads.press_key(24);
    program.step();
    check(!pads.any(), "neither a key that is let go nor one for the volume brings one");
    pads.press_key(96);
    pads.press_key(-96);
    program.step();
    const int slot = program.find("Gamepad");
    check(slot >= 0 && pads.any(), "the first button brings one");
    if (slot < 0) return;
    int waits = 0;
    for (; waits < 40 && pads.down(slot, kA) && !pads.pressed(slot, kA); waits++) program.step();
    check(pads.pressed(slot, kA) && waits > 15, "and counts, however short it was, as soon as the game's library listens to a new one: after " + std::to_string(waits) + " steps");
    check(input.controller_in_hand() == slot && input.shows_controller(), "and the prompts show it");
    program.step();
    check(!pads.down(slot, kA) && pads.released(slot, kA), "once");
    pads.press_key(96);
    program.step();
    check(pads.pressed(slot, kA), "the next one counts at once");
    pads.press_key(-96);
    program.step();
    check(!pads.down(slot, kA) && pads.released(slot, kA), "until it is let go");
    constexpr std::pair<int, int> kKeys[] = {{96, kA}, {97, kB}, {99, kX}, {100, kY}, {102, 32773}, {103, 32774}, {104, 32775}, {105, 32776}, {109, 32777}, {108, 32778},
                                             {106, 32779}, {107, 32780}, {19, 32781}, {20, 32782}, {21, 32783}, {22, 32784}, {110, Controllers::kGuide}};
    for (const auto [key, number] : kKeys) {
        const std::string name = "key " + std::to_string(key);
        program.step();
        pads.press_key(key);
        program.step();
        for (const auto [any, other] : kKeys) check(pads.down(slot, other) == (other == number), name + " is not " + std::to_string(other));
        check(pads.pressed(slot, number) && pads.value(slot, number) == 1, name + " is " + std::to_string(number));
        pads.press_key(-key);
        program.step();
        check(!pads.down(slot, number) && pads.value(slot, number) == 0, name + " is let go");
    }
    pads.press_key(97);
    pads.press_key(-97);
    program.step();
    check(pads.pressed(slot, kB), "a short press counts as well");
    program.step();
    check(!pads.down(slot, kB), "for one step");
    check(!pads.has(slot, Controllers::kLeftStick) && pads.has(slot, Controllers::kLeftTrigger) && pads.kind(slot) == ControllerKind::kXbox, "it has no sticks");
    pads.rumble(slot, 1, 1);
    pads.press_key(96);
    check(pads.take_press(true) && !pads.down(slot, kA), "somebody else can take a press");
    pads.press_key(-96);
    program.step();

    SDL_Event finger{};
    finger.type = SDL_FINGERDOWN;
    finger.tfinger.x = finger.tfinger.y = 0.5f;
    SDL_PushEvent(&finger);
    program.step();
    check(!pads.any() && input.lost_controller() == 0, "it is gone when somebody touches the glass, and nobody misses it");
    program.step();
    check(input.touch.shown(), "the buttons on the glass are there again");
    pads.press_key(100);
    program.step();
    program.step();
    check(program.find("Gamepad") >= 0 && !input.touch.shown(), "the next one brings it back");
}

// It is switched off and on again.
void check_script_that_goes() {
    Program program(false);
    const Input& input = program.input;
    const Controllers& pads = input.controllers;
    program.input.controllers.add_script({{1, 0, 9}, {5, ScriptedPress::kOff, 8}, {10, 1, 11}}, ControllerKind::kXbox, true);
    program.steps = 0;
    for (int64_t step = 0; step < 12; step++) {
        program.step();
        const std::string name = "script in step " + std::to_string(step);
        const bool is_off = step >= 5 && step < 8;
        check(pads.connected(0) == !is_off && pads.any() == !is_off, name + ", it is there");
        check(pads.down(0, kB) == (!is_off && step >= 1 && step < 9), name + ", what is held");
        check_same(input.lost_controller(), is_off ? 1 : 0, name + ", it is missed");
        const int hand = input.controller_in_hand();
        check_same(hand, is_off ? Controllers::kMissing : 0, name + ", the prompts");
        check(pads.kind(hand) == ControllerKind::kXbox && !pads.has(hand, Controllers::kLeftStick) && pads.has(hand, kA), name + ", what stands on it");
    }
}

}  // namespace

int main(int, char**) {
    ignore_real_controllers();
    {
        Program program(true);
        check_buttons(program);
        check_missing_buttons(program);
        check_axes(program);
        check_silent_triggers(program);
        check_coming_and_going(program);
        check_unknown_joysticks(program);
        check_rumble(program);
    }
    check_silent_joystick();
    check_script();
    check_script_that_goes();
    check_keys();
    check_missing_sticks();
    SDL_Quit();
    return result();
}

#else

int main(int, char**) {
    printf("this version of SDL cannot make controllers\n");
    return 0;
}

#endif
