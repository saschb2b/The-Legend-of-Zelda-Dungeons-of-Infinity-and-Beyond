// Tries the Steam Controller of 2026 without one: what its reports mean, a device that only exists here and is read as the real one is, how it takes the
// place of the system's own gamepad, the keys that it types, and the list of such devices on Linux.
#include "tests/system_devices.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <utility>
#if defined(__linux__)
#include <unistd.h>
#endif

#include "system/clock.h"
#include "system/raw_devices.h"
#include "system/real_files.h"
#include "system/steam_reports.h"
#include "tests/steam_devices.h"

using namespace beyond;

namespace {

SteamReport heard(const Report& report) { return read_steam_report(report.data(), report.size()); }

void check_reports() {
    struct Button {
        uint32_t bit;
        SDL_GameControllerButton is;
    };
    constexpr Button kButtons[] = {
        {0x1, SDL_CONTROLLER_BUTTON_A}, {0x2, SDL_CONTROLLER_BUTTON_B}, {0x4, SDL_CONTROLLER_BUTTON_X}, {0x8, SDL_CONTROLLER_BUTTON_Y},
        {0x10, SDL_CONTROLLER_BUTTON_MISC1}, {0x20, SDL_CONTROLLER_BUTTON_RIGHTSTICK}, {0x40, SDL_CONTROLLER_BUTTON_START},
        {0x80, SDL_CONTROLLER_BUTTON_PADDLE1}, {0x100, SDL_CONTROLLER_BUTTON_PADDLE3}, {0x200, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER},
        {0x400, SDL_CONTROLLER_BUTTON_DPAD_DOWN}, {0x800, SDL_CONTROLLER_BUTTON_DPAD_RIGHT}, {0x1000, SDL_CONTROLLER_BUTTON_DPAD_LEFT},
        {0x2000, SDL_CONTROLLER_BUTTON_DPAD_UP}, {0x4000, SDL_CONTROLLER_BUTTON_BACK}, {0x8000, SDL_CONTROLLER_BUTTON_LEFTSTICK},
        {0x10000, SDL_CONTROLLER_BUTTON_GUIDE}, {0x20000, SDL_CONTROLLER_BUTTON_PADDLE2}, {0x40000, SDL_CONTROLLER_BUTTON_PADDLE4},
        {0x80000, SDL_CONTROLLER_BUTTON_LEFTSHOULDER}, {0x400000, SDL_CONTROLLER_BUTTON_TOUCHPAD}, {0x4000000, SDL_CONTROLLER_BUTTON_TOUCHPAD},
    };
    for (const uint8_t number : {0x42, 0x45, 0x47}) {
        for (const Button& button : kButtons) {
            const SteamReport report = heard(state(button.bit, {0, 0, 0, 0}, 0, 0, number));
            check(report.what == SteamReport::kState, "a state");
            check_same<uint32_t>(report.buttons, 1u << button.is, "bit " + std::to_string(button.bit));
        }
    }
    check(heard(state(0x30b00000)).buttons == 0, "fingers on sticks, pads and grips press nothing");
    check(heard(state(0x200000)).is_touched && heard(state(0x2000000)).is_touched && !heard(state(0x31100000)).is_touched, "a thumb on a pad");

    const SteamReport moved = heard(state(0, {1000, 2000, -32768, -32768}, 0, 32767));
    check(moved.axes == std::array<int16_t, 6>{1000, -2000, -32768, 32767, -32768, 32766}, "sticks and triggers");

    for (size_t count = 0; count < 18; count++) {
        const Report whole = state(0xffffffff);
        check(read_steam_report(whole.data(), count).what == SteamReport::kOther, "a report that ends after " + std::to_string(count) + " bytes");
    }
    check(heard({0x79, 1}).what == SteamReport::kLost && heard({0x79, 2}).what == SteamReport::kFound, "lost and found");
    check(heard({0x46, 1}).what == SteamReport::kLost && heard({0x46, 2}).what == SteamReport::kFound, "with the other number, too");
    check(heard({0x79, 3}).what == SteamReport::kOther && heard({0x43, 1, 50, 0}).what == SteamReport::kOther, "pairing and battery");

    const Report silence = steam_silence(), rumble = steam_rumble(0x1234, 0xfedc);
    check(silence.size() == 64 && Report(silence.begin(), silence.begin() + 6) == Report{1, 0x87, 3, 9, 0, 0}, "what makes it quiet");
    check(rumble == Report{0x80, 0, 0, 0, 0x34, 0x12, 0, 0xdc, 0xfe, 0}, "what makes it rumble");
}

#if SDL_VERSION_ATLEAST(2, 24, 0)

constexpr int kB = 32769, kA = 32770;  // gp_face1 and gp_face2, as the game calls them

const char* const kName = "Steam Controller";

// The thread that reads needs a moment.
template <typename Condition>
bool wait(Program& program, Condition condition) {
    for (int i = 0; i < 1000; i++) {
        program.step();
        if (condition()) return true;
        SDL_Delay(5);
    }
    return false;
}

void check_cable() {
    Plugs plugs;
    plugs.places = {{"cable", 0x1302, 2, true}};
    Pretended& pad = plugs.pads["cable"];
    Program program(true);
    Controllers& all = program.input.controllers;
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    check(wait(program, [&] { return program.find(kName) >= 0; }), "one on a cable is there before anybody touches it");
    const int slot = program.find(kName);
    if (slot < 0) return;
    check(all.kind(slot) == ControllerKind::kSteam2026, "it is known for what it is");
    check(all.about(slot).find("28de:1302") != std::string::npos, "with its numbers: " + all.about(slot));
    check(program.input.shows_controller(), "the prompts show its buttons at once");

    pad.send(state(0x1));
    check(wait(program, [&] { return all.pressed(slot, kA); }), "its A");
    check(all.down(slot, kA) && !all.down(slot, kB), "and nothing else");
    program.step();
    check(all.down(slot, kA) && !all.pressed(slot, kA), "is held");
    pad.send(state(0));
    check(wait(program, [&] { return all.released(slot, kA); }), "and let go");

    pad.send(state(0x2));
    pad.send(state(0));
    SDL_Delay(50);
    int presses = 0;
    for (int i = 0; i < 5; i++) {
        program.step();
        presses += all.pressed(slot, kB);
    }
    check_same(presses, 1, "a press that was over before anybody looked");
    check(!all.down(slot, kB), "is over then");

    pad.send(state(0, {-32768, 16000, 0, 0}, 0, 32767));
    check(wait(program, [&] { return all.axis(slot, 32785) < -0.9; }), "its left stick");
    all.set_dead_zone(slot, 0);
    check(all.axis(slot, 32786) < -0.4 && all.axis(slot, 32786) > -0.6, "up is negative");
    check(all.down(slot, Controllers::kRightTrigger) && !all.down(slot, Controllers::kLeftTrigger), "its right trigger");
    pad.send(state(0));
    check(wait(program, [&] { return all.axis(slot, 32785) == 0 && !all.down(slot, Controllers::kRightTrigger); }), "both at rest");

    const auto told = [&](const Report& what) {
        const std::vector<Report> all_told = pad.told();
        return std::count(all_told.begin(), all_told.end(), what);
    };
    check(told(steam_silence()) == 1, "it was told to type no keys");
    all.rumble(slot, 1, 0.5, 0.2);
    check(wait(program, [&] { return told(steam_rumble(65535, 32768)) >= 3; }), "it rumbles, and is told so again and again");
    check(wait(program, [&] { return told(steam_rumble(0, 0)) == 1; }), "until it is over");

    pad.pull_out();
    plugs.places.clear();
    check(wait(program, [&] { return !all.connected(slot); }), "it is pulled out");
    check(wait(program, [&] { return pad.opened() == 0; }), "and closed");
}

// Every button of it, by the number that the game knows.
void check_buttons() {
    Plugs plugs;
    plugs.places = {{"radio", 0x1303, -1, true}};
    Pretended& pad = plugs.pads["radio"];
    Program program(true);
    Controllers& all = program.input.controllers;
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    if (!wait(program, [&] { return program.find(kName) >= 0; })) return check(false, "no controller for its buttons");
    const int slot = program.find(kName);
    constexpr std::pair<uint32_t, int> kButtons[] = {
        {0x1, kA}, {0x2, kB}, {0x4, 32771}, {0x8, 32772}, {0x2000, 32781}, {0x400, 32782}, {0x1000, 32783}, {0x800, 32784},  // letters and cross
        {0x80000, 32773}, {0x200, 32774}, {0x4000, 32777}, {0x40, 32778}, {0x8000, 32779}, {0x20, 32780},                    // shoulders, select, start, sticks
        {0x10000, 32799}, {0x10, 32800}, {0x20000, 32805}, {0x40000, 32807}, {0x80, 32804}, {0x100, 32806},                  // guide, three dots, the back
        {0x400000, 32808}, {0x4000000, 32808},                                                                               // the pads
    };
    for (const auto& [bit, number] : kButtons) {
        const std::string name = "the game's button " + std::to_string(number) + " for bit " + std::to_string(bit);
        pad.send(state(bit, {0, 0, 0, 0}, 0, 0, 0x45));
        check(wait(program, [&, wanted = number] { return all.pressed(slot, wanted); }), name);
        for (int other = Controllers::kFirstButton; other <= Controllers::kLastExtra; other++) check(all.down(slot, other) == (other == number), name + " alone");
        pad.send(state(0));
        check(wait(program, [&, wanted = number] { return !all.down(slot, wanted); }), name + " is let go");
    }
}

// By radio it takes a while until one has heard what it was told. Meanwhile it says what is pressed.
void check_radio() {
    Plugs plugs;
    plugs.places = {{"radio", 0x1303, -1, true}};
    Pretended& pad = plugs.pads["radio"];
    pad.slowness = 1500;
    Program program(true);
    Controllers& all = program.input.controllers;
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    check(wait(program, [&] { return program.find(kName) >= 0; }), "one by radio is there at once");
    const int slot = program.find(kName);
    pad.send(state(0x1, {0, 0, 0, 0}, 0, 0, 0x45));
    check(wait(program, [&] { return all.pressed(slot, kA); }), "its A");
    check(pad.told().empty(), "while it is still being told to type no keys");
    check(wait(program, [&] { return pad.told().size() == 1; }), "which it hears in the end");
    pad.pull_out();
    check(wait(program, [&] { return !all.connected(slot); }), "it is gone");
}

void check_receiver() {
    Plugs plugs;
    for (int part = 0; part < 7; part++) plugs.places.push_back({"part " + std::to_string(part), 0x1304, part, true});
    Program program(true);
    Controllers& all = program.input.controllers;
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    const auto opened = [&](int part) { return plugs.pads["part " + std::to_string(part)].opened(); };
    check(wait(program, [&] { return opened(2) + opened(3) + opened(4) + opened(5) == 4; }), "four parts of a receiver are for controllers");
    check(opened(0) + opened(1) + opened(6) == 0, "and the others are left alone");
    check(program.find(kName) < 0, "it is no controller by itself");

    Pretended& pad = plugs.pads["part 3"];
    pad.send({0x79, 2});
    check(wait(program, [&] { return program.find(kName) >= 0; }), "it has found one");
    const int slot = program.find(kName);
    pad.send(state(0x2));
    check(wait(program, [&] { return all.pressed(slot, kB); }), "which works");
    pad.send({0x79, 1});
    check(wait(program, [&] { return program.find(kName) < 0; }), "it has lost it");
    check(!all.down(slot, kB), "and with it what was held");
    pad.send({0x79, 2});
    check(wait(program, [&] { return program.find(kName) == slot; }), "it is back in its old place");
    for (int i = 0; i < 5; i++) program.step();
    check(!all.down(slot, kB), "and nobody holds anything");
    pad.send({0x79, 1});
    wait(program, [&] { return program.find(kName) < 0; });
    const size_t told = pad.told().size();
    pad.send(state(0x1));
    check(wait(program, [&] { return program.find(kName) >= 0; }), "it wakes up with a button");
    const double woken = Clock::now();
    check(wait(program, [&] { return pad.told().size() > told; }) && Clock::now() - woken < 1, "is told at once to type no keys");
    check_same(program.find(kName), slot, "in its old place");
    check(wait(program, [&] { return all.down(program.find(kName), kA); }), "and the button counts");
}

const char* const kOther = "Steam Ctrl";  // as Linux calls its own gamepad of it

// The system has a gamepad of it, of which nothing comes. It goes as soon as somebody opens the controller itself. The game only ever sees one.
void check_the_system() {
    Plugs plugs;
    plugs.places = {{"radio", 0x1303, -1, true}};
    Pretended& pad = plugs.pads["radio"];
    Program program(true);
    Controllers& all = program.input.controllers;
    auto system = make_controller(0x1303, kOther, kValve);
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    check(wait(program, [&] { return pad.opened() == 1; }), "it is read here, though the system has a gamepad of it");
    check(!all.any(), "which the game does not get");
    pad.send(state(0x1));
    system.reset();
    check(wait(program, [&] { return program.find(kName) >= 0; }), "the system's is gone, and ours comes");
    const int slot = program.find(kName);
    check_same(slot, 0, "to the first place");
    check(wait(program, [&] { return all.pressed(slot, kA); }), "what was pressed meanwhile counts");
    system = make_controller(0x1303, kOther, kValve);
    for (int i = 0; i < 10; i++) program.step();
    check(program.find(kName) == slot && program.find(kOther) < 0 && pad.opened() == 1, "it stays, whatever the system does");
    system.reset();
    program.step();
    check(program.find(kName) == slot, "and nobody notices that this one goes again");
    auto steam = make_controller(0x11ff, "Steam Virtual Gamepad", kValve);
    check(wait(program, [&] { return program.find("Steam Virtual Gamepad") >= 0 && program.find(kName) < 0; }), "but it goes for that of Steam");
    check(wait(program, [&] { return pad.opened() == 0; }), "and closes the device");
}

// It is switched off in the middle of everything and on again, with a button. The system is faster: it has a gamepad of it before anybody can open the
// device, and until somebody does the controller types.
void check_return() {
    Plugs plugs;
    plugs.places = {{"radio", 0x1303, -1, true}};
    Program program(true);
    Controllers& all = program.input.controllers;
    const Keyboard& keyboard = program.input.keyboard;
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    wait(program, [&] { return program.find(kName) >= 0; });
    const int slot = program.find(kName);
    for (const std::string now : {"first", "second"}) {
        const std::string before = plugs.places[0].path;
        settle(program);
        plugs.pads[before].send(state(0x2, {30000, 0, 0, 0}, 0, 0, 0x45));
        check(wait(program, [&] { return all.down(slot, kB) && all.axis(slot, 32785) > 0.5; }), now + ": a stick and a button are held");
        plugs.pads[before].pull_out();
        plugs.places.clear();
        check(wait(program, [&] { return !all.any(); }), "it is gone");
        check(!all.down(slot, kB) && all.axis(slot, 32785) == 0, "and nothing hangs");
        check(program.input.lost_controller() > 0 && program.input.shows_controller(), "but the player misses it");

        auto system = make_controller(0x1303, kOther, kValve);
        send_key(SDL_SCANCODE_RETURN, true);
        program.step();
        check(!all.any() && !keyboard.down(13), "it is back, and what it types counts for nothing");
        check(program.input.lost_controller() > 0, "nobody has taken up anything else");
        plugs.places = {{now, 0x1303, -1, false}};
        program.step();
        plugs.places[0].is_free = true;
        program.step();
        Pretended& pad = plugs.pads[now];
        for (int i = 0; i < 2000 && pad.opened() == 0; i++) SDL_Delay(1);  // by a thread of its own, which may have to wait for that on a busy PC
        check(pad.opened() == 1, "it is opened in the step in which that is allowed");
        pad.send(state(0x1, {0, 0, 0, 0}, 0, 0, 0x45));
        system.reset();
        check(wait(program, [&] { return all.pressed(slot, kA); }), "in its old place the button counts that has woken it up");
        check(all.name(slot) == kName && !keyboard.down(13) && program.input.shows_controller(), "as a button and not as a key");
        check_same(program.input.lost_controller(), 0, "and it is missed no more");
        send_key(SDL_SCANCODE_RETURN, false);
        pad.send(state(0));
        check(wait(program, [&] { return !all.down(slot, kA); }), "it is let go");
        pad.send(state(0x2, {0, 0, 0, 0}, 0, 0, 0x45));
        check(wait(program, [&] { return all.pressed(slot, kB); }), "and so does the next one");
        pad.send(state(0));
        wait(program, [&] { return !all.down(slot, kB); });
        SDL_Delay(300);
        send_key(SDL_SCANCODE_RETURN, true);
        program.step();
        check(keyboard.down(13), "a real keyboard counts again");
        send_key(SDL_SCANCODE_RETURN, false);
        program.step();
    }
}

void check_a_system_that_keeps_its_own() {
    Plugs plugs;
    plugs.places = {{"cable", 0x1302, 2, true}};
    Program program(true);
    const auto system = make_controller(0x1302, kOther, kValve);
    program.input.controllers.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    check(wait(program, [&] { return program.find(kName) >= 0; }), "ours does not wait for ever until the other one is gone");
    check(program.find(kOther) < 0, "which the game still does not get");
}

// One that may not be opened, at first or for ever.
void check_refused() {
    Plugs plugs;
    plugs.places = {{"radio", 0x1303, -1, true}};
    plugs.refuses = true;
    Pretended& pad = plugs.pads["radio"];
    Program program(true);
    Controllers& all = program.input.controllers;
    auto system = make_controller(0x1303, kOther, kValve);
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    check(wait(program, [&] { return program.find(kOther) >= 0; }), "then the game gets that of the system");
    const int slot = program.find(kOther);
    check(all.locked() == Controllers::Locked::kNot, "nobody complains yet");
    check(wait(program, [&] { return all.locked() == Controllers::Locked::kSleeps; }), "but nothing comes of it");
    system->button(SDL_CONTROLLER_BUTTON_A, true);
    program.step();
    check(all.down(slot, kA) && all.locked() == Controllers::Locked::kNot, "until the player has woken it up");
    system->button(SDL_CONTROLLER_BUTTON_A, false);
    program.step();

    plugs.refuses = false;
    check(wait(program, [&] { return pad.opened() == 1; }), "somebody may open it after all");
    pad.send(state(0));
    for (int i = 0; i < 10; i++) program.step();
    check(program.find(kName) < 0 && program.find(kOther) == slot, "that of the system is still there");
    system.reset();
    check(wait(program, [&] { return program.find(kName) >= 0; }), "it goes, and ours comes");
    check_same(program.find(kName), slot, "to its place");
    check(program.input.shows_controller() && all.locked() == Controllers::Locked::kNot, "and the prompts stay as they are");
}

// Where one on a cable has several parts, only that which sends something is a controller.
void check_parts() {
    Plugs plugs;
    plugs.places = {{"one", 0x1302, 0, true}, {"two", 0x1302, 2, true}};
    Program program(true);
    program.input.controllers.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    check(wait(program, [&] { return plugs.pads["one"].opened() + plugs.pads["two"].opened() == 2; }), "two parts are open");
    for (int i = 0; i < 10; i++) program.step();
    check(program.find(kName) < 0, "neither is a controller yet");
    plugs.pads["two"].send(state(0));
    check(wait(program, [&] { return program.find(kName) >= 0; }), "one of them is");
    check(!program.input.controllers.connected(program.find(kName) + 1), "and not both");
}

void check_locked() {
    using Locked = Controllers::Locked;
    Plugs plugs;
    plugs.places = {{"radio", 0x1303, -1, false}, {"part 2", 0x1304, 2, false}};
    Program program(true);
    Controllers& all = program.input.controllers;
    check(all.locked() == Locked::kNot, "nothing is locked without one");
    all.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    const double begin = Clock::now();
    check(wait(program, [&] { return all.locked() == Locked::kLocked; }), "nobody may read it");
    check(Clock::now() - begin > 2, "which is not said before the system has had time");
    check_same(plugs.pads["radio"].opened(), 0, "nobody tries");
    plugs.places[0].is_free = true;
    check(wait(program, [&] { return program.find(kName) >= 0; }), "then somebody may");
    check(all.locked() == Locked::kNot, "a receiver alone does not say that there is one");
    plugs.places[0].is_free = false;
    plugs.places.push_back({"radio, too", 0x1303, -1, false});
    for (int i = 0; i < 40; i++) SDL_Delay(100), program.step();
    check(all.locked() == Locked::kNot && program.find(kName) >= 0, "nor does a second part of the same, and who reads it reads on");

    plugs.pads["radio"].pull_out();
    plugs.places = {{"part 2", 0x1304, 2, false}};
    check(wait(program, [&] { return !all.any(); }), "it is gone");
    const auto system = make_controller(0x1304, kOther, kValve);
    program.step();
    check(program.find(kOther) < 0, "the system finds one behind the receiver, and somebody may still say who may read it");
    check(wait(program, [&] { return program.find(kOther) >= 0; }), "but not for ever, so the game gets its gamepad");
    check(wait(program, [&] { return all.locked() == Locked::kSleeps; }), "of which nothing comes");
}

// The one of 2015. SDL has a driver for it, which has to be switched on when the system's gamepad is gone because another program has it open.
void check_older() {
    const auto is_on = [] { return SDL_GetHintBoolean("SDL_JOYSTICK_HIDAPI_STEAM", SDL_FALSE) == SDL_TRUE; };
    Plugs plugs;
    plugs.places = {{"old", 0x1102, 2, true}};
    const auto start = [&](Program& program) {
        program.input.controllers.read_ourselves(std::make_unique<PretendedDevices>(plugs));
        for (int i = 0; i < 5; i++) program.step();
    };
#if defined(__linux__)
    {
        Program program(true);
        start(program);
        check(!is_on(), "nobody has it open, so the system makes a gamepad of it");
    }
#endif
    plugs.users = "steam";
    Program program(true);
    Controllers& all = program.input.controllers;
    auto system = make_controller(0x1102, "Steam Controller", kValve);
    start(program);
    check(!is_on(), "the system has one already");
    system.reset();
    for (int i = 0; i < 5; i++) program.step();
    check(is_on(), "that goes when somebody else opens the device, so SDL's driver is on");
    check(all.locked() == Controllers::Locked::kNot && plugs.pads["old"].opened() == 0, "and has it for itself");
    auto driver = make_controller(0x1102, "Steam Controller", kValve);
    program.step();
    const int slot = program.find("Steam Controller");
    check(all.kind(slot) == ControllerKind::kSteam2015 && all.has(slot, Controllers::kLeftTrigger), "it is known for what it is");
    check(!all.has(slot, Controllers::kRightStick), "nobody ever hears that its right pad is pressed");
    SDL_SetHint("SDL_JOYSTICK_HIDAPI_STEAM", "0");

    plugs.places[0].is_free = false;
    start(program);
    check(all.locked() == Controllers::Locked::kNot, "one with a gamepad needs no help");
    driver.reset();
    check(wait(program, [&] { return all.locked() == Controllers::Locked::kLocked; }) && !is_on(), "one that nobody may read does");
    check(all.about(-1).find("Steam Controller") != std::string::npos, "which a report about the device says");
}

void check_keys() {
    Plugs plugs;
    plugs.places = {{"cable", 0x1302, 2, true}};
    Pretended& pad = plugs.pads["cable"];
    Program program(true);
    const Keyboard& keyboard = program.input.keyboard;
    const Controllers& all = program.input.controllers;
    program.input.controllers.read_ourselves(std::make_unique<PretendedDevices>(plugs));
    wait(program, [&] { return program.find(kName) >= 0; });
    const int slot = program.find(kName);
    SDL_Delay(300);

    send_key(SDL_SCANCODE_RETURN, true);
    program.step();
    check(keyboard.down(13), "a key counts while nobody touches the controller");
    send_key(SDL_SCANCODE_RETURN, false);
    program.step();

    pad.send(state(0x400));
    wait(program, [&] { return all.down(slot, 32782); });
    send_key(SDL_SCANCODE_DOWN, true);
    program.step();
    check(!keyboard.down(40) && all.down(slot, 32782), "Steam types an arrow for its cross");
    check(program.input.shows_controller(), "and the prompts stay as they are");
    pad.send(state(0));
    wait(program, [&] { return !all.down(slot, 32782); });
    SDL_Delay(400);
    SDL_Event again = make_event(SDL_KEYDOWN);
    again.key.repeat = 1;
    again.key.keysym.scancode = SDL_SCANCODE_DOWN;
    again.key.keysym.sym = SDLK_DOWN;
    SDL_PushEvent(&again);
    program.step();
    check(!keyboard.down(40), "which does not count as long as it is held");
    send_key(SDL_SCANCODE_DOWN, false);
    send_key(SDL_SCANCODE_DOWN, true);
    program.step();
    check(keyboard.down(40), "but one of a keyboard does");
    send_key(SDL_SCANCODE_DOWN, false);
    program.step();

    SDL_Event click = make_event(SDL_MOUSEBUTTONDOWN);
    click.button.button = SDL_BUTTON_LEFT;
    pad.send(state(0, {0, 0, 0, 0}, 0, 32767));
    wait(program, [&] { return all.down(slot, Controllers::kRightTrigger); });
    SDL_PushEvent(&click);
    program.step();
    check(!program.input.pointers.down(0, 1), "nor does a click for its trigger");
    click.type = SDL_MOUSEBUTTONUP;
    SDL_PushEvent(&click);
    pad.send(state(0));
    wait(program, [&] { return !all.down(slot, Controllers::kRightTrigger); });
    SDL_Delay(400);

    const auto move = [&program] {
        SDL_Event motion = make_event(SDL_MOUSEMOTION);
        motion.motion.xrel = 3;
        SDL_PushEvent(&motion);
        program.step();
    };
    send_key(SDL_SCANCODE_A, true);
    send_key(SDL_SCANCODE_A, false);
    program.step();
    pad.send(state(0x200000));
    SDL_Delay(50);
    program.step();
    move();
    check(!program.input.mouse_in_use(), "a thumb on its right pad moves the mouse, which nobody has in the hand");
    send_key(SDL_SCANCODE_A, true);
    program.step();
    check(keyboard.pressed(65), "but types nothing");
    send_key(SDL_SCANCODE_A, false);
    pad.send(state(0));
    SDL_Delay(400);
    program.step();
    move();
    check(program.input.mouse_in_use(), "a real mouse is one again");
}

#endif

#if defined(__linux__) && !defined(__ANDROID__)

void check_list() {
    // Others on this PC may try the same at the same time
    const struct Folder {
        std::string name = "/tmp/beyond_steam_pads_" + std::to_string(getpid());
        ~Folder() {
            std::error_code problem;
            std::filesystem::remove_all(name, problem);
        }
    } folder;
    const std::string root = folder.name, system = root + "/sys/class/hidraw/", dev = root + "/dev/";
    std::string error;
    std::error_code problem;
    const auto put = [&](const std::string& path, const std::string& text) {
        const std::string folder = path.substr(0, path.rfind('/'));
        FILE* file = make_folder(folder, error) ? std::fopen(path.c_str(), "wb") : nullptr;
        if (!file) return check(false, "a file " + path + ": " + error);
        std::fwrite(text.data(), 1, text.size(), file);
        std::fclose(file);
    };
    const std::string own = {0x05, 0x01, 0x09, 0x02, 0x06, 0x00, char(0xff), 0x09, 0x01}, mouse = {0x05, 0x01, 0x09, 0x02, 0x26, char(0xff), char(0xff)};
    const std::string settings = mouse + std::string{char(0xb1), 0x02};
    const auto plug_in = [&](const std::string& name, const std::string& numbers, const std::string& about, const std::string& description) {
        put(root + "/sys/devices/" + numbers + "/uevent", about);
        put(root + "/sys/devices/" + numbers + "/report_descriptor", description);
        if (!make_folder(system + name, error)) return check(false, "a folder: " + error);
        std::filesystem::create_directory_symlink("../../../devices/" + numbers, system + name + "/device", problem);
        check(!problem, "a link to " + numbers);
    };
    plug_in("hidraw0", "0003:28DE:1304.0001", "DRIVER=hid-generic\nHID_NAME=Valve\nHID_PHYS=usb-0000:00:14.0-1/input3\n", own);
    plug_in("hidraw1", "0003:28DE:1304.0002", "HID_PHYS=usb-0000:00:14.0-1/input0\n", mouse);
    plug_in("hidraw2", "0003:054C:0CE6.0003", "HID_PHYS=usb-0000:00:14.0-2/input3\n", own);
    plug_in("hidraw3", "0005:28DE:1303.0004", "HID_NAME=Steam Ctrl (BT)\nHID_PHYS=00:00:5e:00:53:01\n", settings);
    plug_in("hidraw4", "nonsense", "nonsense", own);
    put(dev + "hidraw0", "abc");
    const auto devices = raw_devices(root);
    std::vector<RawDevices::Place> places = devices->list(0x28de);
    std::sort(places.begin(), places.end(), [](const RawDevices::Place& one, const RawDevices::Place& other) { return one.path < other.path; });
    check_same<size_t>(places.size(), 2, "one part of the receiver, and the one with Bluetooth");
    if (places.size() != 2) return;
    check(places[0].path == dev + "hidraw0" && places[0].product == 0x1304 && places[0].part == 3 && places[0].is_free, "the receiver");
    check(places[1].path == dev + "hidraw3" && places[1].product == 0x1303 && places[1].part == -1 && !places[1].is_free, "the other one");
    check(!devices->open(dev + "hidraw3"), "which cannot be opened");
    check(devices->open(dev + "hidraw0") != nullptr, "while the first one can");
    check(raw_devices(root + "/nowhere")->list(0x28de).empty(), "a system without any");

    FILE* const held = std::fopen((dev + "hidraw0").c_str(), "rb");
    const Uint64 begin = SDL_GetPerformanceCounter();
    const auto since = [](Uint64 moment) {
        return static_cast<double>(SDL_GetPerformanceCounter() - moment) * 1e6 / static_cast<double>(SDL_GetPerformanceFrequency());
    };
    const size_t here = raw_devices()->list(0x28de).size();
    const double listed = since(begin);
    check(devices->users(dev + "hidraw0").find("test_system") == 0, "this program has it open");
    std::printf("%zu of them on this PC, asked in %.0f microseconds, and for the programs that have one open in %.0f\n", here, listed, since(begin) - listed);
    if (held) std::fclose(held);
    check(devices->users(dev + "hidraw0").empty(), "and now nobody has");
}

#endif

}  // namespace

int main() {
    check_reports();
#if defined(__linux__) && !defined(__ANDROID__)
    check_list();
#endif
#if SDL_VERSION_ATLEAST(2, 24, 0)
    ignore_real_controllers("0x28de/0x1302,0x28de/0x1303,0x28de/0x1304,0x28de/0x1102,0x28de/0x11ff,");
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy");
    check_cable();
    check_buttons();
    check_radio();
    check_receiver();
    check_the_system();
    check_return();
    check_a_system_that_keeps_its_own();
    check_refused();
    check_parts();
    check_locked();
    check_older();
    check_keys();
#endif
    return result();
}
