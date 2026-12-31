#include "system/controller_kinds.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <initializer_list>
#include <sstream>

namespace beyond {

namespace {

using Reader = ControllerFacts::Reader;
using Listed = ControllerFacts::Listed;

constexpr int kNintendo = 0x057e, kSony = 0x054c, kMicrosoft = 0x045e, kValve = 0x28de;

// Where a, b, x and y lie: by their places, by the letters of Nintendo, and the mixture of both that Linux has, whose third button is the upper one.
constexpr ButtonPlaces kPlaces = {kLowerButton, kRightButton, kLeftButton, kUpperButton};
constexpr ButtonPlaces kNintendosLetters = {kRightButton, kLowerButton, kUpperButton, kLeftButton};
constexpr ButtonPlaces kXAbove = {kLowerButton, kRightButton, kUpperButton, kLeftButton};

std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return text;
}

bool has_any(const std::string& text, std::initializer_list<const char*> words) {
    return std::any_of(words.begin(), words.end(), [&text](const char* word) { return text.find(word) != text.npos; });
}

bool is_any(int number, std::initializer_list<int> numbers) { return std::find(numbers.begin(), numbers.end(), number) != numbers.end(); }

// The number of the device's own button that a button of SDL's is, by a mapping like "…,a:b0,b:b1,…". -1 if it is none.
int own_button(const std::string& mapping, char button) {
    const size_t at = mapping.find(std::string(",") + button + ":b");
    if (at == mapping.npos || at + 4 >= mapping.size() || !std::isdigit(static_cast<unsigned char>(mapping[at + 4]))) return -1;
    return std::atoi(mapping.c_str() + at + 4);
}

ControllerKind kind_of_valve(int product) {
    if (is_any(product, {0x1302, 0x1303, 0x1304, 0x1305})) return ControllerKind::kSteam2026;
    if (product == 0x1205) return ControllerKind::kSteamDeck;
    if (product == 0x11ff) return ControllerKind::kXbox360;  // made by Steam, which does not say for what
    return ControllerKind::kSteam2015;
}

ControllerKind kind_of_sony(int product) {
    if (product == 0x0268) return ControllerKind::kPlayStation3;
    return is_any(product, {0x0ce6, 0x0df2, 0x0e5f}) ? ControllerKind::kPlayStation5 : ControllerKind::kPlayStation4;
}

ControllerKind kind_of_nintendo(int product) {
    return is_any(product, {0x2006, 0x2007, 0x2008}) ? ControllerKind::kJoyCons : ControllerKind::kNintendo;
}

ControllerKind kind_of_microsoft(int product) {
    return is_any(product, {0x028e, 0x028f, 0x0291, 0x02a1, 0x0719}) ? ControllerKind::kXbox360 : ControllerKind::kXbox;
}

// By a name in small letters.
ControllerKind kind_of_name(const std::string& name) {
    if (has_any(name, {"steam deck"})) return ControllerKind::kSteamDeck;
    if (has_any(name, {"steam ctrl"})) return ControllerKind::kSteam2026;
    if (has_any(name, {"steam controller"})) return ControllerKind::kSteam2015;
    if (has_any(name, {"dualsense", "ps5", "playstation 5", "playstation(r)5"})) return ControllerKind::kPlayStation5;
    if (has_any(name, {"ps3", "playstation 3", "playstation(r)3", "sixaxis"})) return ControllerKind::kPlayStation3;
    if (has_any(name, {"dualshock", "ps4", "playstation"})) return ControllerKind::kPlayStation4;
    if (has_any(name, {"360", "x-box"})) return ControllerKind::kXbox360;
    if (has_any(name, {"xbox"})) return ControllerKind::kXbox;
    if (has_any(name, {"joy-con", "joycon"})) return ControllerKind::kJoyCons;
    if (has_any(name, {"nintendo", "switch", "gamecube", "wii", "snes"}) || name == "pro controller") return ControllerKind::kNintendo;
    return ControllerKind::kXbox;
}

// Browsers only know the numbers as a part of the name: "Wireless Controller (STANDARD GAMEPAD Vendor: 054c Product: 0ce6)", or
// "054c-0ce6-Wireless Controller" in Firefox.
void read_numbers(const std::string& name, int& maker, int& product) {
    const auto hex = [&name](size_t at) {
        const std::string digits = at < name.size() ? name.substr(at, 4) : std::string();
        const bool all = !digits.empty() && digits.find_first_not_of("0123456789abcdef") == digits.npos;
        return all ? static_cast<int>(std::strtol(digits.c_str(), nullptr, 16)) : 0;
    };
    const size_t vendor = name.find("vendor: "), other = name.find("product: ");
    if (vendor != name.npos && other != name.npos) maker = hex(vendor + 8), product = hex(other + 9);
    else if (name.size() > 10 && name[4] == '-' && name[9] == '-') maker = hex(0), product = hex(5);
}

// Whether the driver of a handheld counts A before B. Most of them count by the places, B being the lower one.
bool counts_letters(const std::string& name) {
    return has_any(lower(name), {"muos-keys", "deeplay", "anbernic", "opensimhardware", "zed_joystick", "gkd_pixel2", "rg_arc", "cm5 gamepad", "mangmi"});
}

// The buttons of a handheld in a list that does not say how it means the letters. PortMaster's own list goes by the letters, and so does muOS if the
// player wants that, but what PortMaster makes of the settings of EmulationStation goes by the places.
bool goes_by_letters(const ControllerFacts& facts) {
    const int a = own_button(facts.mapping, 'a'), b = own_button(facts.mapping, 'b');
    return a >= 0 && b >= 0 && (a < b) == counts_letters(facts.name);
}

ButtonPlaces places_of_listed(const ControllerFacts& facts) {
    switch (facts.listed) {
        case Listed::kNintendo:
        case Listed::kCustom: return kNintendosLetters;
        case Listed::kXbox: return kPlaces;
        default: return facts.is_built_in && goes_by_letters(facts) ? kNintendosLetters : kPlaces;
    }
}

// The device's own buttons 0 to 3 are known, and the mapping says which of them SDL's are.
ButtonPlaces places_by_numbers(const ControllerFacts& facts, const ButtonPlaces& own) {
    ButtonPlaces places = kPlaces;
    for (size_t i = 0; i < places.size(); i++) {
        const int number = own_button(facts.mapping, "abxy"[i]);
        if (number >= 0 && number < 4) places[i] = own[static_cast<size_t>(number)];
    }
    ButtonPlaces sorted = places;
    std::sort(sorted.begin(), sorted.end());
    return sorted == ButtonPlaces{0, 1, 2, 3} ? places : kPlaces;
}

}  // namespace

// --- Kinds and families ---------------------------------------------------------------------------------------------------------------

const char* name_of(ControllerKind kind) {
    constexpr const char* kNames[kControllerKinds] = {"Nintendo",      "Xbox",                  "Xbox 360",              "PlayStation 3", "PlayStation 4",
                                                      "PlayStation 5", "Steam Controller 2015", "Steam Controller 2026", "Steam Deck",    "Handheld",
                                                      "Joy-Cons",      "Switch"};
    return kNames[static_cast<size_t>(kind)];
}

bool find_kind(const std::string& name, ControllerKind& kind) {
    for (int number = 0; number < kControllerKinds; number++) {
        std::string one = lower(name_of(static_cast<ControllerKind>(number)));
        one.erase(std::remove(one.begin(), one.end(), ' '), one.end());
        if (one != name) continue;
        kind = static_cast<ControllerKind>(number);
        return true;
    }
    return false;
}

ControllerFamily family_of(ControllerKind kind) {
    switch (kind) {
        case ControllerKind::kNintendo:
        case ControllerKind::kHandheld:
        case ControllerKind::kJoyCons:
        case ControllerKind::kSwitch: return ControllerFamily::kNintendo;
        case ControllerKind::kXbox:
        case ControllerKind::kXbox360: return ControllerFamily::kXbox;
        case ControllerKind::kPlayStation3:
        case ControllerKind::kPlayStation4:
        case ControllerKind::kPlayStation5: return ControllerFamily::kPlayStation;
        default: return ControllerFamily::kSteam;
    }
}

const char* name_of(ControllerFamily family) {
    constexpr const char* kNames[] = {"Automatic", "Nintendo", "Xbox", "PlayStation", "Steam"};
    return kNames[static_cast<size_t>(family)];
}

ControllerKind as_family(ControllerKind kind, ControllerFamily family) {
    if (family == ControllerFamily::kAutomatic || family == family_of(kind)) return kind;
    switch (family) {
        case ControllerFamily::kNintendo: return ControllerKind::kNintendo;
        case ControllerFamily::kPlayStation: return ControllerKind::kPlayStation5;
        case ControllerFamily::kSteam: return ControllerKind::kSteam2026;
        default: return ControllerKind::kXbox;
    }
}

int face_at(int place, ControllerKind kind, bool by_place) {
    if (place < 0 || place > 3 || by_place) return place;
    // B, A, X and Y are the faces 0 to 3. From below to above there stand B, A, Y, X on Nintendo's and A, B, X, Y on all others.
    constexpr int kFaces[2][4] = {{0, 1, 3, 2}, {1, 0, 2, 3}};
    return kFaces[family_of(kind) != ControllerFamily::kNintendo][place];
}

int place_of(int face, ControllerKind kind, bool by_place) {
    for (int place = 0; place < 4; place++) {
        if (face_at(place, kind, by_place) == face) return place;
    }
    return kLowerButton;
}

// What SDL says about the type is a good guess, but it knows no type for Valve's, and calls many with Nintendo's letters something else.
// Its list has two lines for those, one by the places and one by the letters, and the text of its choice stays in the mapping.
ControllerKind kind_of(const ControllerFacts& facts) {
    const std::string name = lower(facts.name);
    int maker = facts.maker, product = facts.product;
    if (maker == 0) read_numbers(name, maker, product);
    if (maker == kValve) return kind_of_valve(product);
    if (facts.reader == Reader::kSwitch) return ControllerKind::kSwitch;
    if (name == "psvita controller") return ControllerKind::kPlayStation4;
    if (facts.is_built_in) return ControllerKind::kHandheld;
    if (facts.mapping.find("SDL_GAMECONTROLLER_USE_BUTTON_LABELS") != std::string::npos) return ControllerKind::kNintendo;
    switch (facts.type) {
        case 1: return ControllerKind::kXbox360;
        case 2: return ControllerKind::kXbox;
        case 3: return ControllerKind::kPlayStation3;
        case 4: return ControllerKind::kPlayStation4;
        case 7: return ControllerKind::kPlayStation5;
        case 5: return ControllerKind::kNintendo;  // the Pro Controller
        case 11:                                   // the two halves, alone and together
        case 12:
        case 13: return ControllerKind::kJoyCons;
        default: break;
    }
    if (maker == kSony) return kind_of_sony(product);
    if (maker == kMicrosoft) return kind_of_microsoft(product);
    if (maker == kNintendo) return kind_of_nintendo(product);
    return kind_of_name(name);
}

// --- Places ---------------------------------------------------------------------------------------------------------------------------

ButtonPlaces places_of(const ControllerFacts& facts) {
    if (facts.reader == Reader::kSwitch) return kXAbove;  // kSwitchButtons, system/switch.cpp
    const bool by_linux = facts.reader == Reader::kLinux;
    // Linux' own driver for Nintendo's controllers has the bit in the version. The upper button comes before the left one there.
    if (by_linux && facts.maker == kNintendo && (facts.version & 0x8000) && is_any(facts.product, {0x2008, 0x2009, 0x2017})) {
        return places_by_numbers(facts, kXAbove);
    }
    if (facts.listed != Listed::kNot) return places_of_listed(facts);
    // Android's names for the buttons go by the letters on a handheld. Retroid's can also behave like an Xbox controller, and are called so then.
    if (facts.reader == Reader::kKeyCodes && facts.is_built_in) {
        return places_by_numbers(facts, lower(facts.name).find("x-box") == std::string::npos ? kNintendosLetters : kPlaces);
    }
    if (by_linux && facts.is_built_in) return goes_by_letters(facts) ? kNintendosLetters : kXAbove;
    return kPlaces;
}

bool is_built_in(const ControllerFacts& facts, const std::string& handheld, bool is_first) {
    const std::string name = lower(facts.name);
    // Others say who made them. Many handhelds call their own buttons an Xbox 360 controller.
    const bool is_nobodys = is_first && !facts.is_wireless && facts.maker != kValve && (facts.type == 0 || facts.type == 1);
    if (facts.reader == Reader::kLinux) return is_nobodys && !handheld.empty();
    if (facts.reader != Reader::kKeyCodes) return false;
    if (has_any(name, {"retroid", "odin controller", "anbernic", "ayn ", "moorechip"})) return true;
    const bool is_known = has_any(lower(handheld), {"retroid", "moorechip", "ayn", "odin", "anbernic", "powkiddy", "mangmi", "gamemt", "trimui"});
    return is_known && (name == "x-box controller" || (is_nobodys && !has_any(name, {"xbox", "8bitdo", "gamesir", "steam"})));
}

// The two bytes after the first two are a checksum of the name, which a list may leave out.
Listed find_in_list(const std::string& list, const std::string& guid) {
    const auto is_same = [](const std::string& one, const std::string& other) {
        return one.size() >= 32 && other.size() >= 32 && one.compare(0, 4, other, 0, 4) == 0 && one.compare(8, 24, other, 8, 24) == 0;
    };
    Listed said = Listed::kSomehow;
    bool is_there = false;
    std::istringstream lines(list);
    for (std::string line; std::getline(lines, line);) {
        if (line.empty()) continue;
        is_there = is_there || is_same(line, guid);
        if (line[0] != '#') continue;
        line = lower(line);
        if (line.find("layout") == line.npos) continue;
        said = has_any(line, {"nintendo"}) ? Listed::kNintendo : has_any(line, {"xbox"}) ? Listed::kXbox : has_any(line, {"custom"}) ? Listed::kCustom : said;
    }
    return is_there ? said : Listed::kNot;
}

std::string lines_for_linux(const std::string& list) {
    std::istringstream lines(list);
    std::string result;
    for (std::string line; std::getline(lines, line);) {
        if (line.find("platform:") == line.npos || line.find("platform:Linux") != line.npos) result += line + "\n";
    }
    return result;
}

bool is_no_controller(const std::string& name, int buttons, int axes, int hats) {
    if (buttons < 4 || (axes < 2 && hats == 0)) return true;
    return has_any(lower(name), {"system control", "consumer control", "radio control", "keyboard", "mouse", "touchpad", "trackpoint"});
}

std::string guess_order(int buttons, int axes, int hats, bool on_android) {
    const int first = on_android ? kNumbered : 0;
    std::string order;
    const auto add = [&order](std::initializer_list<const char*> names, int button) {
        for (const char* const name : names) order += std::string(name) + ":b" + std::to_string(button++) + ",";
    };
    add({"a", "b", "x", "y", "leftshoulder", "rightshoulder"}, first);
    // Those with ten have the lower shoulders before SELECT and START, as twelve have, and those with eight have none.
    if (buttons >= 10) add({"lefttrigger", "righttrigger", "back", "start"}, first + 6);
    else add({"back", "start"}, first + 6);
    if (buttons >= 12 && axes >= 4) add({"leftstick", "rightstick"}, first + 10);
    if (hats > 0 && on_android) add({"dpup", "dpdown", "dpleft", "dpright"}, 11);
    else if (hats > 0) order += "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,";
    else if (buttons >= 16) add({"dpup", "dpdown", "dpleft", "dpright"}, first + 12);
    if (axes >= 2) order += "leftx:a0,lefty:a1,";
    if (axes >= 4) order += "rightx:a2,righty:a3,";
    return order;
}

std::string without_number(const std::string& name) {
    std::istringstream words(name);
    std::string result;
    for (std::string word; words >> word;) {
        const auto digits = std::count_if(word.begin(), word.end(), [](unsigned char letter) { return std::isdigit(letter) != 0; });
        if (word.size() < 8 || digits < 4) result += (result.empty() ? "" : " ") + word;
    }
    return result;
}

}  // namespace beyond
