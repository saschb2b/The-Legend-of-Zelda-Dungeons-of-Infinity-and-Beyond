// Tries what the buttons of known controllers do and what the prompts have to show, with controllers that only exist inside SDL.
#include <fstream>

#include "tests/system_devices.h"

using namespace beyond;

#if SDL_VERSION_ATLEAST(2, 24, 0)

namespace {

constexpr int kB = 32769, kA = 32770, kX = 32771, kY = 32772;  // gp_face1 to gp_face4, as the game calls them

struct Known {
    Uint16 maker, product;
    const char* name;
    ControllerKind kind;
    int faces[4];  // what the lower, the right, the left and the upper button are for the game
};
constexpr Known kKnown[] = {
    {0x045e, 0x0b12, "Xbox Series X Controller", ControllerKind::kXbox, {kA, kB, kX, kY}},
    {0x054c, 0x0ce6, "DualSense Wireless Controller", ControllerKind::kPlayStation5, {kA, kB, kX, kY}},
    {0x054c, 0x09cc, "Wireless Controller", ControllerKind::kPlayStation4, {kA, kB, kX, kY}},
    {0x057e, 0x2009, "Nintendo Switch Pro Controller", ControllerKind::kNintendo, {kB, kA, kY, kX}},
    {0x28de, 0x1303, "Steam Ctrl (BT)", ControllerKind::kSteam2026, {kA, kB, kX, kY}},
    {0x28de, 0x1205, "Steam Deck Controller", ControllerKind::kSteamDeck, {kA, kB, kX, kY}},
    {0x1209, 0x0001, "Nobody's Controller", ControllerKind::kXbox, {kA, kB, kX, kY}},
};

std::string numbers() {
    std::string all;
    for (const Known& one : kKnown) {
        char text[20];
        SDL_snprintf(text, sizeof text, "0x%04X/0x%04X,", static_cast<unsigned>(one.maker), static_cast<unsigned>(one.product));
        all += text;
    }
    return all;
}

int in_hand(const Program& program) { return static_cast<int>(program.input.controllers.kind(program.input.controller_in_hand())); }

// Comes, is pressed in every way, and goes.
void check_known(Program& program, const Known& known) {
    Controllers& pads = program.input.controllers;
    const std::string name = known.name;
    const auto device = make_controller(known.product, known.name, known.maker);
    program.step();
    const int slot = program.input.controller_in_hand();
    check(slot >= 0 && pads.connected(slot), name + " is there");
    if (slot < 0) return;
    check_same(in_hand(program), static_cast<int>(known.kind), name + ", its kind");
    take_in_hand(program, *device);
    for (int button = 0; button < 4; button++) {
        const std::string which = name + ", button " + std::to_string(button);
        device->button(button, true);
        program.step();
        for (const int face : {kB, kA, kX, kY}) check(pads.pressed(slot, face) == (face == known.faces[button]), which + " and " + std::to_string(face));
        check_same(pads.place(slot, known.faces[button]), button, which + ", its place");
        device->button(button, false);
        for (int i = 0; i < 2; i++) program.step();
    }
    pads.choose(ControllerFamily::kAutomatic, true);
    device->button(SDL_CONTROLLER_BUTTON_A, true);
    program.step();
    check(pads.pressed(slot, kB), name + " by the places: the lower button is gp_face1");
    pads.choose(ControllerFamily::kAutomatic, false);
    program.step();
    check(!pads.down(slot, kB) && !pads.down(slot, kA), name + ": what is held while that changes is let go");
    device->button(SDL_CONTROLLER_BUTTON_A, false);
    program.step();

    settle(program);
    device->axis(0, 32767);
    program.step();
    check(pads.axis(slot, 32785) > 0.9, name + ", its left stick");
    device->axis(0, 0);
    device->button(SDL_CONTROLLER_BUTTON_DPAD_UP, true);
    program.step();
    check(pads.pressed(slot, 32781), name + ", its cross");
}

// The one that is used counts, and a chosen family counts for all.
void check_two(Program& program) {
    Controllers& pads = program.input.controllers;
    const auto xbox = make_controller(0x0b12, "Xbox Series X Controller", 0x045e);
    auto sony = make_controller(0x0ce6, "DualSense Wireless Controller", 0x054c);
    const auto press = [&program](Device& device) {
        device.button(SDL_CONTROLLER_BUTTON_X, true);
        program.step();
        device.button(SDL_CONTROLLER_BUTTON_X, false);
        for (int i = 0; i < 3; i++) program.step();
    };
    program.step();
    press(*sony);
    check_same(in_hand(program), static_cast<int>(ControllerKind::kPlayStation5), "the second one is pressed first");
    press(*xbox);
    check_same(in_hand(program), static_cast<int>(ControllerKind::kXbox), "then the first one");
    send_key(SDL_SCANCODE_Q, true);
    send_key(SDL_SCANCODE_Q, false);
    for (int i = 0; i < 3; i++) program.step();
    check_same(in_hand(program), static_cast<int>(ControllerKind::kXbox), "a key changes nothing about that");
    press(*sony);
    pads.choose(ControllerFamily::kNintendo, false);
    check_same(in_hand(program), static_cast<int>(ControllerKind::kNintendo), "the player says that it is one of Nintendo's");
    sony->button(SDL_CONTROLLER_BUTTON_A, true);
    program.step();
    check(pads.pressed(program.input.controller_in_hand(), kB), "then the lower button is B");
    pads.choose(ControllerFamily::kAutomatic, false);
    sony.reset();
    program.step();
    check_same(in_hand(program), static_cast<int>(ControllerKind::kPlayStation5), "one is gone, but its letters stay as long as it is missed");
    check_same(pads.place(program.input.controller_in_hand(), kA), int{kLowerButton}, "in their places");
    pads.choose(ControllerFamily::kNintendo, false);
    check_same(pads.place(program.input.controller_in_hand(), kA), int{kRightButton}, "and the player can still say something else");
    pads.choose(ControllerFamily::kAutomatic, false);
    press(*xbox);
    check_same(in_hand(program), static_cast<int>(ControllerKind::kXbox), "until the other one is used");
    sony = make_controller(0x0ce6, "DualSense Wireless Controller", 0x054c);
    program.step();
    press(*sony);
    check_same(in_hand(program), static_cast<int>(ControllerKind::kPlayStation5), "and back");
}

void check_former(Program& program) {
    const Controllers& pads = program.input.controllers;
    const auto nintendo = make_controller(0x2009, "Nintendo Switch Pro Controller", 0x057e);
    program.step();
    check(pads.former() == Controllers::Former::kPlaces, "on a computer all controllers went by the places");
}

// Parts of keyboards and mice are no controllers and have no letters.
void check_none(Program& program) {
    Device part(SDL_JOYSTICK_TYPE_UNKNOWN, 12, 2, 1, 7, "Framework Laptop 16 Keyboard Module - ISO System Control");
    part.let_go();
    program.step();
    check(!program.input.controllers.any() && !program.input.shows_controller(), "a part of a keyboard is no controller");
    check_same(program.input.controller_in_hand(), -1, "nobody holds it");
    check_same(in_hand(program), static_cast<int>(ControllerKind::kXbox), "without one the letters are the usual ones");
}

void check_touch(Program& program) {
    Controllers& pads = program.input.controllers;
    program.input.touch.show();
    for (int i = 0; i < 12; i++) program.step();
    pads.choose(ControllerFamily::kPlayStation, true);
    check_same(in_hand(program), static_cast<int>(ControllerKind::kHandheld), "the buttons on the touch screen always show the same letters");
    check_same(pads.place(0, kA), int{kRightButton}, "in the same places");
    pads.choose(ControllerFamily::kAutomatic, false);
    program.input.touch.hide();
    program.step();
}

// A handheld's list of controllers comes in a variable, or in a file only. Its first line here is the one for the controller of this test, whose
// lower button gets the number `lower`, and the second one the same for another system.
std::string list_with(int lower) {
    const auto device = make_controller(0x0001, "Handheld", 0x1209);
    char guid[33] = "";
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(SDL_NumJoysticks() - 1), guid, sizeof guid);
    const auto line = [&guid](int number, const std::string& system) {
        return std::string(guid) + ",Handheld,a:b" + std::to_string(number) + ",leftx:a0,lefty:a1,platform:" + system + ",\n";
    };
    return "# nintendo layout\n" + line(lower, "Linux") + line(9, "Windows");
}

void check_list(const std::string& variable, const std::string& file, int lower, const std::string& what) {
    std::ofstream("list.txt") << file;
    SDL_setenv(SDL_HINT_GAMECONTROLLERCONFIG, variable.c_str(), 1);  // empty on some of them, but there
    SDL_setenv(SDL_HINT_GAMECONTROLLERCONFIG_FILE, file.empty() ? "" : "list.txt", 1);
    Controllers::take_list();
    Program program(true);
    const auto device = make_controller(0x0001, "Handheld", 0x1209);
    program.step();
    const std::string mapping = program.input.controllers.mapping(program.input.controller_in_hand());
    check(mapping.find(",a:b" + std::to_string(lower) + ",") != std::string::npos, "the list " + what + ": " + mapping);
    const char* const taken = SDL_GetHint(SDL_HINT_GAMECONTROLLERCONFIG);
    check(taken && std::string(taken).find("# nintendo layout") == 0, "the list " + what + " keeps its comments");
}

void check_lists() {
    std::string one, other;
    {
        const Program program(true);
        one = list_with(4), other = list_with(5);
    }
    check_list(one, "", 4, "in a variable");
    check_list("", other, 5, "in a file");
    check_list(one, other, 4, "in both, where the variable counts");
}

}  // namespace

int main(int, char**) {
    ignore_real_controllers(numbers());
    for (const Known& known : kKnown) {
        Program program(true);
        check_known(program, known);
    }
    {
        Program program(true);
        check_none(program);
        check_two(program);
    }
    {
        Program program(true);
        check_former(program);
    }
    {
        Program program(true);
        check_touch(program);
    }
    check_lists();  // the last one, because SDL keeps the list
    SDL_Quit();
    return result();
}

#else

int main(int, char**) {
    printf("this version of SDL cannot make controllers\n");
    return 0;
}

#endif
