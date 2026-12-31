// Tries what is known about controllers: whose letters they have, where their buttons lie, and which ones are none.
#include "system/controller_kinds.h"

#include "tests/system_checks.h"

using namespace beyond;

namespace {

using Reader = ControllerFacts::Reader;
using Listed = ControllerFacts::Listed;

constexpr const char* kUsual = "…,a:b0,b:b1,x:b2,y:b3,";
constexpr int kFaceB = 0, kFaceA = 1, kFaceX = 2, kFaceY = 3;  // gp_face1 to gp_face4, as the game calls them

ControllerFacts facts(const std::string& name, int maker, int product, int type = 0, const std::string& mapping = kUsual) {
    ControllerFacts result;
    result.name = name;
    result.maker = maker;
    result.product = product;
    result.type = type;
    result.mapping = mapping;
    return result;
}

void check_kind(const ControllerFacts& about, ControllerKind kind) {
    check_same(std::string(name_of(kind_of(about))), std::string(name_of(kind)), about.name);
}

void check_kinds() {
    check_kind(facts("Xbox Series X Controller", 0x045e, 0x0b12, 2), ControllerKind::kXbox);
    check_kind(facts("Microsoft X-Box 360 pad", 0x045e, 0x028e, 1), ControllerKind::kXbox360);
    check_kind(facts("XInput Controller #1", 0, 0, 2), ControllerKind::kXbox);
    check_kind(facts("PSVita Controller", 0, 0), ControllerKind::kPlayStation4);
    check_kind(facts("PLAYSTATION(R)3 Controller", 0x054c, 0x0268, 3), ControllerKind::kPlayStation3);
    check_kind(facts("Wireless Controller", 0x054c, 0x09cc, 4), ControllerKind::kPlayStation4);
    check_kind(facts("DualSense Wireless Controller", 0x054c, 0x0ce6, 7), ControllerKind::kPlayStation5);
    check_kind(facts("DualSense Edge Wireless Controller", 0x054c, 0x0df2), ControllerKind::kPlayStation5);
    check_kind(facts("Nintendo Switch Pro Controller", 0x057e, 0x2009, 5), ControllerKind::kNintendo);
    check_kind(facts("Joy-Con (L/R)", 0x057e, 0x2008, 13), ControllerKind::kJoyCons);
    check_kind(facts("Joy-Con (R)", 0x057e, 0x2007), ControllerKind::kJoyCons);
    check_kind(facts("8BitDo SN30 Pro", 0x2dc8, 0x6001, 0, "…,a:b1,b:b0,x:b4,y:b3,hint:!SDL_GAMECONTROLLER_USE_BUTTON_LABELS:=1,"), ControllerKind::kNintendo);
    check_kind(facts("8BitDo Ultimate Wireless / Pro 2 Wired Controller", 0x2dc8, 0x3106), ControllerKind::kXbox);
    check_kind(facts("Valve Software Steam Controller", 0x28de, 0x1102), ControllerKind::kSteam2015);
    check_kind(facts("Steam Ctrl (BT)", 0x28de, 0x1303), ControllerKind::kSteam2026);
    check_kind(facts("Steam Deck Controller", 0x28de, 0x1205), ControllerKind::kSteamDeck);
    check_kind(facts("Steam Virtual Gamepad", 0x28de, 0x11ff, 1), ControllerKind::kXbox360);
    check_kind(facts("USB Gamepad", 0x0079, 0x0011), ControllerKind::kXbox);
    check_kind(facts("Wireless Controller", 0, 0, 7), ControllerKind::kPlayStation5);
    // Browsers
    check_kind(facts("DualSense Wireless Controller (STANDARD GAMEPAD Vendor: 054c Product: 0ce6)", 0, 0), ControllerKind::kPlayStation5);
    check_kind(facts("054c-09cc-Wireless Controller", 0, 0), ControllerKind::kPlayStation4);
    check_kind(facts("Pro Controller (STANDARD GAMEPAD Vendor: 057e Product: 2009)", 0, 0), ControllerKind::kNintendo);
    check_kind(facts("Xbox 360 Controller (XInput STANDARD GAMEPAD)", 0, 0), ControllerKind::kXbox360);

    check(family_of(ControllerKind::kSteamDeck) == ControllerFamily::kSteam && family_of(ControllerKind::kPlayStation4) == ControllerFamily::kPlayStation, "families");
    for (const ControllerKind kind : {ControllerKind::kHandheld, ControllerKind::kJoyCons, ControllerKind::kSwitch}) {
        check(family_of(kind) == ControllerFamily::kNintendo, std::string(name_of(kind)) + " has Nintendo's letters");
    }
    check(as_family(ControllerKind::kXbox360, ControllerFamily::kAutomatic) == ControllerKind::kXbox360, "automatic is what it is");
    check(as_family(ControllerKind::kPlayStation4, ControllerFamily::kPlayStation) == ControllerKind::kPlayStation4, "a chosen family keeps the kind");
    check(as_family(ControllerKind::kXbox360, ControllerFamily::kPlayStation) == ControllerKind::kPlayStation5, "or takes the newest one");
}

// What a button of SDL's does, which lies at one of the four places.
int face_of(const ControllerFacts& about, size_t button, bool by_place = false) {
    return face_at(places_of(about)[button], kind_of(about), by_place);
}

void check_faces(const ControllerFacts& about, const std::array<int, 4>& expected, const std::string& what, bool by_place = false) {
    for (size_t i = 0; i < 4; i++) check_same(face_of(about, i, by_place), expected[i], what + ", SDL's " + "abxy"[i]);
}

void check_letters() {
    const ControllerFacts xbox = facts("Xbox Series X Controller", 0x045e, 0x0b12, 2), sony = facts("DualSense", 0x054c, 0x0ce6, 7);
    ControllerFacts nintendo = facts("Nintendo Switch Pro Controller", 0x057e, 0x2009, 5);
    check_faces(xbox, {kFaceA, kFaceB, kFaceX, kFaceY}, "Xbox");
    check_faces(sony, {kFaceA, kFaceB, kFaceX, kFaceY}, "PlayStation");
    check_faces(nintendo, {kFaceB, kFaceA, kFaceY, kFaceX}, "Nintendo");
    for (const ControllerFacts& one : {xbox, sony, nintendo}) check_faces(one, {0, 1, 2, 3}, one.name + " by the places", true);
    for (const ControllerKind kind : {ControllerKind::kNintendo, ControllerKind::kHandheld, ControllerKind::kXbox}) {
        for (int face = 0; face < 4; face++) {
            for (const bool by_place : {false, true}) check_same(face_at(place_of(face, kind, by_place), kind, by_place), face, "there and back");
        }
    }

    // Linux' own driver for Nintendo's controllers, by SDL's list and by what SDL finds itself: X is the upper one either way.
    nintendo.reader = Reader::kLinux;
    nintendo.version = 0x8111;
    nintendo.mapping = "…,a:b0,b:b1,x:b3,y:b2,";
    check_faces(nintendo, {kFaceB, kFaceA, kFaceY, kFaceX}, "Nintendo by Linux, in SDL's list");
    nintendo.mapping = kUsual;
    check_faces(nintendo, {kFaceB, kFaceA, kFaceX, kFaceY}, "Nintendo by Linux, not in the list");
}

void check_handhelds() {
    ControllerFacts own = facts("retrogame_joypad", 0x484b, 0x1100, 0, "…,a:b1,b:b0,x:b2,y:b3,");
    own.reader = Reader::kLinux;
    check(!is_built_in(own, "", true) && is_built_in(own, "RG353P", true) && !is_built_in(own, "RG353P", false), "the first one of a handheld is its own");
    check(!is_built_in(facts("DualSense", 0x054c, 0x0ce6, 7), "RG353P", true), "but nothing that somebody else has made");
    own.is_built_in = true;
    check(kind_of(own) == ControllerKind::kHandheld, "and has a kind of its own");
    own.listed = Listed::kSomehow;
    check_faces(own, {kFaceA, kFaceB, kFaceX, kFaceY}, "PortMaster's own list goes by the letters");
    own.mapping = "…,a:b0,b:b1,x:b3,y:b2,";
    check_faces(own, {kFaceB, kFaceA, kFaceY, kFaceX}, "one from the settings of EmulationStation by the places");
    own.name = "muOS-Keys";
    own.mapping = "…,a:b2,b:b3,x:b4,y:b5,";
    check_faces(own, {kFaceA, kFaceB, kFaceX, kFaceY}, "muOS, retro");
    own.mapping = "…,a:b3,b:b2,x:b5,y:b4,";
    check_faces(own, {kFaceB, kFaceA, kFaceY, kFaceX}, "muOS, modern");
    own.name = "Retroid Pocket Gamepad";
    own.listed = Listed::kNintendo;
    own.mapping = "…,a:b1,b:b0,x:b2,y:b3,";
    check_faces(own, {kFaceA, kFaceB, kFaceX, kFaceY}, "ROCKNIX");
    own.listed = Listed::kXbox;
    own.mapping = "…,a:b0,b:b1,x:b3,y:b2,";
    check_faces(own, {kFaceB, kFaceA, kFaceY, kFaceX}, "ROCKNIX, Xbox layout");
    ControllerFacts guest = facts("Xbox Wireless Controller", 0x045e, 0x02e0, 2);
    guest.reader = Reader::kLinux;
    guest.listed = Listed::kNintendo;
    check_faces(guest, {kFaceB, kFaceA, kFaceY, kFaceX}, "an Xbox controller at ROCKNIX, whose list means the letters of Nintendo with all of them");

    ControllerFacts android = facts("Retroid Pocket Controller", 0x2020, 0x3001);
    android.reader = Reader::kKeyCodes;
    check(is_built_in(android, "Retroid Pocket Flip 2", true) && is_built_in(android, "", false), "Retroid's own buttons");
    android.is_built_in = true;
    check_faces(android, {kFaceA, kFaceB, kFaceX, kFaceY}, "Android sends the letters");
    android.name = "X-Box Controller";
    check(is_built_in(android, "Retroid Pocket Flip 2", true) && !is_built_in(android, "Google Pixel 8", true), "the same, set to be like an Xbox controller");
    check_faces(android, {kFaceB, kFaceA, kFaceY, kFaceX}, "and then the places");
    ControllerFacts phone = facts("Xbox Wireless Controller", 0x045e, 0x02fd, 2);
    phone.reader = Reader::kKeyCodes;
    check(!is_built_in(phone, "Retroid Pocket Flip 2", true), "a controller at a handheld is what it is");
    check_faces(phone, {kFaceA, kFaceB, kFaceX, kFaceY}, "a controller at a phone");
    ControllerFacts console = facts("Switch Controller", 0, 0);
    console.reader = Reader::kSwitch;
    check_faces(console, {kFaceB, kFaceA, kFaceX, kFaceY}, "the Switch");
    check(kind_of(console) == ControllerKind::kSwitch, "which has a kind of its own");
}

void check_lists() {
    const std::string guid = "19009b4d4b4800000111000000010000", line = "190000004b4800000111000000010000,retrogame_joypad,a:b1,b:b0,\n";
    check(find_in_list("", guid) == Listed::kNot && find_in_list("# nintendo layout\n", guid) == Listed::kNot, "a controller that is not in the list");
    check(find_in_list(line, guid) == Listed::kSomehow, "without a word");
    check(find_in_list("# Default Layout\n" + line, guid) == Listed::kSomehow, "PortMaster's own words");
    check(find_in_list("\n# nintendo layout\n" + line, guid) == Listed::kNintendo, "ROCKNIX");
    check(find_in_list("\n# xbox layout\n" + line, guid) == Listed::kXbox && find_in_list("# Xbox 360 Layout\n" + line, guid) == Listed::kXbox, "Xbox");
    check(find_in_list("\n# custom layout\n" + line, guid) == Listed::kCustom, "custom");
    check_same(lines_for_linux("# words\n1,a:b0,platform:Linux,\n1,a:b1,platform:Windows,\n2,a:b2,"), "# words\n1,a:b0,platform:Linux,\n2,a:b2,\n",
               "a list without the lines for other systems");
}

void check_names() {
    check(is_no_controller("Framework Laptop 16 Keyboard Module - ISO System Control", 12, 2, 0), "a part of a keyboard");
    check(is_no_controller("Logitech Wireless Mouse", 5, 2, 0) && is_no_controller("Sensor", 0, 3, 0), "a mouse, a sensor");
    check(!is_no_controller("Generic USB Joystick", 12, 4, 1) && !is_no_controller("Gamepad", 8, 0, 1), "controllers");
    check_same(guess_order(12, 4, 1, false), "a:b0,b:b1,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,back:b8,start:b9,leftstick:b10,rightstick:b11,"
        "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,leftx:a0,lefty:a1,rightx:a2,righty:a3,", "the usual order");
    check_same(guess_order(8, 2, 0, false), "a:b0,b:b1,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,back:b6,start:b7,leftx:a0,lefty:a1,", "of a small one");
    check_same(guess_order(10, 2, 1, true), "a:b20,b:b21,x:b22,y:b23,leftshoulder:b24,rightshoulder:b25,lefttrigger:b26,righttrigger:b27,back:b28,start:b29,"
        "dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,leftx:a0,lefty:a1,", "on Android");
    check_same(without_number("Steam Ctrl (BT) FXB9961303D31"), "Steam Ctrl (BT)", "without the number of a single device");
    check_same(without_number("8BitDo SN30 Pro"), "8BitDo SN30 Pro", "other numbers stay");
    check_same(without_number("Xbox 360 Controller"), "Xbox 360 Controller", "here too");
}

}  // namespace

int main() {
    check_kinds();
    check_letters();
    check_handhelds();
    check_lists();
    check_names();
    return result();
}
