// What stands on the buttons of a controller, and where its four buttons A, B, X and Y lie. Nothing here asks a device, so all of it can be tried
// without one. system/controllers.h collects the facts.
#pragma once

#include <array>
#include <string>

namespace beyond {

// Controllers that differ in what stands on them or in their shape. Scripts know them by these numbers (game/scripts/NovaGlyphs.gml). kHandheld is
// what the device itself has around its screen, a real one or one of glass, with Nintendo's letters. kSwitch is the console, with both Joy-Cons on it.
enum class ControllerKind {
    kNintendo, kXbox, kXbox360, kPlayStation3, kPlayStation4, kPlayStation5, kSteam2015, kSteam2026, kSteamDeck, kHandheld, kJoyCons, kSwitch
};
constexpr int kControllerKinds = 12;
const char* name_of(ControllerKind kind);  // "Xbox 360"
// The kind with this name, in small letters and without spaces.
bool find_kind(const std::string& name, ControllerKind& kind);

// Whose letters they are. A player can choose one, because not every controller says the truth about itself.
enum class ControllerFamily { kAutomatic, kNintendo, kXbox, kPlayStation, kSteam };
ControllerFamily family_of(ControllerKind kind);
const char* name_of(ControllerFamily family);
// What a controller counts as if the player has chosen a family.
ControllerKind as_family(ControllerKind kind, ControllerFamily family);

// The four places of the buttons on the right. GameMaker's gp_face1 to gp_face4 lie there in this order, and so do SDL's a, b, x and y.
enum ButtonPlace { kLowerButton, kRightButton, kLeftButton, kUpperButton };
using ButtonPlaces = std::array<int, 4>;

// The game calls gp_face1 B, gp_face2 A, gp_face3 X and gp_face4 Y, and does with each what its letter says, wherever it lies. With `by_place`
// it goes by the places, as on the SNES, whatever stands on them. Both count from 0.
int face_at(int place, ControllerKind kind, bool by_place);
int place_of(int face, ControllerKind kind, bool by_place);

// What is known about a controller.
struct ControllerFacts {
    std::string name;                         // as SDL gives it,
    std::string mapping;                      // and its text about which button of the device is which. A name it is not sure of is left out
    int type = 0;                             // SDL_GameControllerType as a number, because older versions do not know the later ones
    int maker = 0, product = 0, version = 0;  // the numbers of USB
    bool is_wireless = false;

    // Who says which button is which. Mostly SDL's a, b, x and y go by their places. Linux and Android have own names for buttons.
    enum class Reader { kPlaces, kLinux, kKeyCodes, kSwitch } reader = Reader::kPlaces;
    // A handheld's start script brings a list of controllers for SDL, whose comments say how it means the letters. No line of it, one without a
    // word about that, or one of these.
    enum class Listed { kNot, kSomehow, kNintendo, kXbox, kCustom } listed = Listed::kNot;
    bool is_built_in = false;                 // the buttons of the device itself
};

ControllerKind kind_of(const ControllerFacts& facts);
// Where SDL's a, b, x and y lie on it.
ButtonPlaces places_of(const ControllerFacts& facts);
// Whether these are the buttons of the handheld itself. `handheld` is its name (system/device.h), empty for a computer. The first controller
// is the one that the system had first.
bool is_built_in(const ControllerFacts& facts, const std::string& handheld, bool is_first);
// What the list of a handheld says about the controller with this GUID.
ControllerFacts::Listed find_in_list(const std::string& list, const std::string& guid);
// Without the lines for other systems, where a controller may have the same GUID and other numbers for its buttons.
std::string lines_for_linux(const std::string& list);

// Keyboards and mice have parts that look like joysticks to the system.
bool is_no_controller(const std::string& name, int buttons, int axes, int hats);
// The usual order of the buttons, for a controller that nobody knows, as SDL_GameControllerAddMapping() takes it. On Android SDL gives each button a number of its own, by
// its letter, and those without one follow from kNumbered on. A cross is four buttons there.
constexpr int kNumbered = 20;
std::string guess_order(int buttons, int axes, int hats, bool on_android);
// The name without the number of a single device, which some have in it.
std::string without_number(const std::string& name);

}  // namespace beyond
