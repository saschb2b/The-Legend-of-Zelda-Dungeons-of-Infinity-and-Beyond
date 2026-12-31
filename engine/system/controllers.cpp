#include "system/controllers.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>

#include "core/log.h"
#include "system/device.h"
#include "system/platform.h"
#include "system/real_files.h"
#include "system/switch.h"

namespace beyond {

namespace {

// SDL's buttons in the order of GameMaker's numbers. The triggers are axes for SDL.
constexpr SDL_GameControllerButton kNone = SDL_CONTROLLER_BUTTON_INVALID;
constexpr SDL_GameControllerButton kOrder[] = {
    SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, kNone, kNone,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
    // From kGuide on: guide, one more, three that SDL does not know, four paddles, touch pad.
    SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_MISC1, kNone, kNone, kNone,
    SDL_CONTROLLER_BUTTON_PADDLE1, SDL_CONTROLLER_BUTTON_PADDLE2, SDL_CONTROLLER_BUTTON_PADDLE3, SDL_CONTROLLER_BUTTON_PADDLE4,
    SDL_CONTROLLER_BUTTON_TOUCHPAD,
};

double now() { return static_cast<double>(SDL_GetTicks()) / 1000; }

constexpr double kPushed = 0.3;  // so far from the middle the game's input library begins to believe in a stick
constexpr int kUnheard = 20;     // steps in which it does not listen yet to a new controller

double from_axis(Sint16 value) { return std::max(-1.0, value / 32767.0); }

// What SDL says of a trigger that has never said anything, like those of a remote control: first that it is let go, and then that it is half pressed.
bool is_silence(Sint16 trigger) { return trigger == 0 || std::abs(trigger - SDL_JOYSTICK_AXIS_MAX / 2) <= 1; }

constexpr int kFaces = 4;  // the first ones of both

#if defined(__ANDROID__)
constexpr bool kOnAndroid = true;
#else
constexpr bool kOnAndroid = false;
#endif

// The keys that Android has for the buttons of a gamepad, KEYCODE_BUTTON_A and so on, in the order of SDL's. The lower shoulders are none of its buttons.
constexpr int kPadKeys[] = {96, 97, 99, 100, 109, 110, 108, 106, 107, 102, 103, 19, 20, 21, 22}, kLowerKeys[] = {104, 105};

// Products of Valve, whose numbers begin with kValve. Steam's own gamepad has this one, and is only there for games that were started from it.
constexpr int kValve = 0x28de, kMadeBySteam = 0x11ff;

// Who says which button of a device is which.
ControllerFacts::Reader reader_of([[maybe_unused]] const SDL_JoystickGUID& guid) {
    [[maybe_unused]] const Uint8 driver = guid.data[14];  // 0 for the system's own way
#if defined(__SWITCH__)
    return ControllerFacts::Reader::kSwitch;
#elif defined(__ANDROID__)
    return driver == 'h' || driver == 'v' ? ControllerFacts::Reader::kPlaces : ControllerFacts::Reader::kKeyCodes;
#elif defined(__EMSCRIPTEN__)
    return made_for_fingers() ? ControllerFacts::Reader::kKeyCodes : ControllerFacts::Reader::kPlaces;
#elif defined(__linux__)
    return driver == 'h' || driver == 'v' ? ControllerFacts::Reader::kPlaces : ControllerFacts::Reader::kLinux;
#else
    return ControllerFacts::Reader::kPlaces;
#endif
}

// The list of controllers that somebody has given to SDL, as a rule PortMaster (Controllers::take_list).
std::string given_list() {
    const char* const list = SDL_GetHint(SDL_HINT_GAMECONTROLLERCONFIG);
    return list ? list : "";
}

// The name of the handheld that this is, empty on a computer. PortMaster, which starts games there, says it, and has a list of controllers.
#if defined(__linux__) && defined(__aarch64__) && !defined(__ANDROID__)
constexpr bool kMayBeHandheld = true;
#else
constexpr bool kMayBeHandheld = false;
#endif
std::string this_handheld() {
#if defined(__ANDROID__)
    return this_device().name;
#elif defined(__linux__)
    if (environment("CFW_NAME").empty() && !(kMayBeHandheld && !given_list().empty())) return {};
    const std::string name = this_device().name;
    return name.empty() ? "a handheld" : name;
#else
    return {};
#endif
}

// How many sticks it has. PortMaster says that too, because a line of its list can stand for handhelds with and without them.
int count_sticks() {
    const std::string sticks = environment("ANALOG_STICKS");
    return sticks.empty() ? 2 : std::atoi(sticks.c_str());
}

// For the log: where the order of the buttons comes from.
const char* source_of(const ControllerFacts& facts, Uint8 driver, bool is_guessed) {
    if (is_guessed) return "a guess";
    if (driver == 'v') return "what it sends";
    if (facts.listed != ControllerFacts::Listed::kNot) return "SDL_GAMECONTROLLERCONFIG";
    if (driver == 'h') return "SDL's own driver";
    if (driver == 'x') return "XInput";
    // SDL's list has the names in the order of the alphabet, what SDL makes of the system's own names has not.
    const size_t x = facts.mapping.find(",x:"), back = facts.mapping.find(",back:");
    return x != std::string::npos && back != std::string::npos && back < x ? "SDL's list" : "the system";
}

// SDL knows the order of buttons for most controllers. For others this takes the usual one, so that they can be played with.
// False for things that are no controllers, like motion sensors, which the system shows as joysticks too.
bool guess_mapping(int device, std::string& about) {
    SDL_Joystick* joystick = SDL_JoystickOpen(device);
    if (!joystick) return false;
    int buttons = SDL_JoystickNumButtons(joystick), hats = SDL_JoystickNumHats(joystick);
    const int axes = SDL_JoystickNumAxes(joystick);
    const char* const found = SDL_JoystickName(joystick);
    const std::string name = found ? found : "";
    char guid[33] = "";
    const SDL_JoystickGUID number = SDL_JoystickGetGUID(joystick);
    SDL_JoystickGetGUIDString(number, guid, sizeof guid);
    SDL_JoystickClose(joystick);
    if (kOnAndroid) {
        buttons = std::max(0, buttons - kNumbered);
        hats = number.data[13] >> 3 & 1;  // the bit for "up" of those buttons that it has
    }
    about = std::to_string(buttons) + " buttons, " + std::to_string(axes) + " axes, " + std::to_string(hats) + " hats";
    if (is_no_controller(name, buttons, axes, hats)) return false;
    return SDL_GameControllerAddMapping((std::string(guid) + ",*," + guess_order(buttons, axes, hats, kOnAndroid)).c_str()) >= 0;
}

std::string numbers_of(int maker, int product) {
    char text[16];
    std::snprintf(text, sizeof text, "%04x:%04x", static_cast<unsigned>(maker) & 0xffff, static_cast<unsigned>(product) & 0xffff);
    return text;
}

}  // namespace

bool Controllers::start(bool devices) {
    if (!devices) return true;
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");     // SDL's a is the lower button on all of them, and we know what stands on it
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");     // Input decides about that
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
    SDL_SetHint(SDL_HINT_TV_REMOTE_AS_JOYSTICK, "0");                // it is a keyboard then, and so are the phones' fingerprint sensors (take_pad_keys)
#if defined(_WIN32) && !defined(BEYOND_XBOX)
    // In Wine a thread of this library goes on for a moment after SDL has unloaded it, and crashes. So it stays loaded.
    SDL_LoadObject("XInput1_4.dll");
#elif defined(__linux__) && !defined(__ANDROID__)
    // Without libudev an SDL before 2.26 finds no controller and crashes at the end, unless it is told to look for them by itself.
    void* udev = SDL_LoadObject("libudev.so.1");
    if (!udev) udev = SDL_LoadObject("libudev.so.0");
    if (udev) SDL_UnloadObject(udev);
    else SDL_setenv("SDL_JOYSTICK_DISABLE_UDEV", "1", 0);
#endif
    if (kMayBeHandheld) {
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");  // the list knows the controllers by the names that Linux gives them
        take_list();
    }
    handheld_ = this_handheld();
#if defined(__SWITCH__) || defined(__WIIU__) || defined(__3DS__)
    has_own_ = true;
#elif defined(__ANDROID__)
    has_own_ = made_for_fingers();
#else
    has_own_ = made_for_fingers() || !handheld_.empty();
#endif
    devices_ = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;  // SDL then reports those that are connected already
#if defined(__SWITCH__)
    SDL_GameControllerAddMapping(kSwitchButtons);
#endif
    if (devices_ && handheld_.empty() && SDL_GetHintBoolean(SDL_HINT_JOYSTICK_HIDAPI, SDL_TRUE)) read_ourselves(raw_devices());
    return devices_;
}

void Controllers::read_ourselves(std::unique_ptr<RawDevices> devices) {
    steam_ = devices ? std::make_unique<SteamPads>(std::move(devices)) : nullptr;
}

void Controllers::take_list() {
    std::string list = environment(SDL_HINT_GAMECONTROLLERCONFIG);
    std::vector<uint8_t> contents;
    if (list.empty() && read_file(environment(SDL_HINT_GAMECONTROLLERCONFIG_FILE), contents)) list.assign(contents.begin(), contents.end());
    // A variable counts more than a hint, even an empty one, unless the hint says that it wants to.
    SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLERCONFIG, lines_for_linux(list).c_str(), SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_GAMECONTROLLERCONFIG_FILE, "", SDL_HINT_OVERRIDE);
}

void Controllers::stop() {
    for (Slot& slot : slots_) disconnect(slot);
    steam_.reset();
    if (devices_) SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    *this = {};
}

// A controller without a device.
void Controllers::make(Slot& slot, const char* name) {
    slot = {};
    slot.name = name;
    slot.guid = "none";
    slot.mapping = "no mapping";
}

void Controllers::add_script(std::vector<ScriptedPress> presses, ControllerKind kind, bool is_small, int slot) {
    Slot& one = slots_[slot];
    make(one, "Script");
    one.scripted = true;
    one.script = std::move(presses);
    one.kind = kind;
    one.is_small = is_small;
}

bool Controllers::any() const {
    return std::any_of(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.device || slot.scripted || slot.keyed; });
}

void Controllers::set_touch(bool there, const TouchControls::Held& held) {
    if (pause_ > 0) pause_--;
    Slot* place = std::find_if(slots_, slots_ + kSlots, [](const Slot& one) { return one.touched; });
    if (place == slots_ + kSlots && shared_touch_) {
        // The game ignores a new controller for a quarter of a second. Keep Touch connected even when hidden, so the first quick tap works.
        // On its own the phone starts in the first slot as usual. Beside controllers take the last free one, never a sleeping player's.
        const bool alone = !any();
        for (Slot& one : slots_) {
            if (!one.is_free() || one.has_gone) continue;
            place = &one;
            if (alone) break;
        }
    } else if (place == slots_ + kSlots && there && pause_ == 0) {
        place = std::find_if(slots_, slots_ + kSlots, [](const Slot& one) { return one.is_free(); });
    }
    if (place == slots_ + kSlots) return;
    Slot& slot = *place;
    if (slot.is_free()) {
        make(slot, "Touch");
        slot.touched = true;
    }
    if (!there) {
        if (shared_touch_) {
            for (Press& button : slot.buttons) button = {};
        } else slot.touched = false;
        stop_pulse();
        return;
    }
    for (int button = 0; button < kButtons; button++) {
        if (held.begun >> button & 1) {
            slot.buttons[button].set(false);
            slot.buttons[button].set(true);
        }
        slot.buttons[button].set(held.now >> button & 1);
    }
}

// A gamepad without a device, as soon as a key of it comes.
void Controllers::press_key(int key) {
    const bool down = key > 0;
    const auto *known = std::find(std::begin(kPadKeys), std::end(kPadKeys), std::abs(key)), *lower = std::find(std::begin(kLowerKeys), std::end(kLowerKeys), std::abs(key));
    if (known == std::end(kPadKeys) && lower == std::end(kLowerKeys)) return;
    Slot* slot = std::find_if(slots_, slots_ + kSlots, [](const Slot& one) { return one.keyed; });
    if (slot == slots_ + kSlots) {
        slot = std::find_if(slots_, slots_ + kSlots, [](const Slot& one) { return one.is_free(); });
        if (!down || slot == slots_ + kSlots) return;
        make(*slot, "Gamepad");
        slot->keyed = true;
        slot->hides = kUnheard;
        slot->kind = ControllerKind::kXbox;
        say("Controller: the keys of one that the system does not know");
    }
    if (lower != std::end(kLowerKeys)) {
        slot->triggers[lower - kLowerKeys] = down;
        slot->buttons[kLeftTrigger - kFirstButton + (lower - kLowerKeys)].set(down);
    } else if (const int button = find_button(*slot, static_cast<int>(known - kPadKeys)); button >= 0) {
        slot->buttons[button].set(down);
    }
}

void Controllers::forget_keys() {
    for (Slot& slot : slots_) {
        if (slot.keyed) slot = {}, pause_ = 10;
    }
}

const Controllers::Slot* Controllers::get(int slot) const { return slot < 0 || slot >= kSlots || slots_[slot].is_free() ? nullptr : &slots_[slot]; }

Controllers::Slot* Controllers::find(int32_t instance) {
    for (Slot& slot : slots_) {
        if (slot.device && slot.instance == instance) return &slot;
    }
    return nullptr;
}

// How well a controller fits into a slot that is free. One that comes back takes its old one, any other the first that nobody had yet. The same one can
// come back in another way, as a Steam Controller does that the system does not read any more.
static int how_well(const std::string& before, const std::string& now) {
    if (before.empty()) return 2;
    const auto is_same = [&](size_t at) { return before.compare(at, 4, now, at, 4) == 0; };
    const bool is_known = now.compare(8, 4, "0000") != 0;  // its maker's number
    return before == now ? 4 : is_known && before.size() == now.size() && is_same(8) && is_same(16) ? 3 : 1;
}

// The number of its radio, or one that its maker gave it. Steam's own gamepads are all alike, but it says which controller each of them stands for, and that
// number stays the same when the controller has slept.
std::string Controllers::number_of(SDL_GameController* device) {
#if SDL_VERSION_ATLEAST(2, 30, 0)
    if (const Uint64 handle = SDL_GameControllerGetSteamHandle(device)) return "Steam " + std::to_string(handle);
#endif
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (const char* const number = SDL_GameControllerGetSerial(device)) return number;
#endif
#if defined(__linux__) && !defined(__ANDROID__) && SDL_VERSION_ATLEAST(2, 24, 0)
    const char* const path = SDL_GameControllerPath(device);  // like /dev/input/event7. What Linux reads itself SDL does not ask for its number
    const char* const name = path && std::strncmp(path, "/dev/input/", 11) == 0 ? std::strrchr(path, '/') : nullptr;
    FILE* const file = name ? std::fopen((std::string("/sys/class/input") + name + "/device/uniq").c_str(), "r") : nullptr;
    if (file) {
        char line[64] = "";
        const bool is_there = std::fgets(line, sizeof line, file) != nullptr;
        std::fclose(file);
        if (is_there) return std::string(line, std::strcspn(line, "\n"));
    }
#endif
    return "";
}

void Controllers::connect(int device) {
    const SDL_JoystickID instance = SDL_JoystickGetDeviceInstanceID(device);
    if (find(instance) || (steam_ && steam_->replaces(device))) return;
    std::string about;
    const bool is_guessed = !SDL_IsGameController(device);
    if (is_guessed && !guess_mapping(device, about)) {
        const char* const name = SDL_JoystickNameForIndex(device);
        say("No controller, though the system lists it with them: \"" + without_number(name ? name : "") + "\", " +
            numbers_of(SDL_JoystickGetDeviceVendor(device), SDL_JoystickGetDeviceProduct(device)) + ", " + about);
        return;
    }
    if (!SDL_IsGameController(device)) return;  // the player told SDL to ignore it
    char guid[33] = "";
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(device), guid, sizeof guid);
    if (std::none_of(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.is_free(); })) return;
    SDL_GameController* controller = SDL_GameControllerOpen(device);
    if (!controller) return;
    const std::string number = own_number_(controller);
    const auto is_itself = [&](const Slot& before) { return !number.empty() && before.number == number && how_well(before.guid, guid) >= 3; };
    Slot* place = nullptr;
    int best = 0;
    for (Slot& slot : slots_) {
        const int fits = !slot.is_free() ? 0 : is_itself(slot) ? 5 : how_well(slot.guid, guid);
        if (fits > best) best = fits, place = &slot;
    }
    // Any other of the same kind stands in for the one that the player misses, but not one that is known to be somebody else's
    const bool is_other = is_itself(*place) && number != missing_.number;

    SDL_Joystick* joystick = SDL_GameControllerGetJoystick(controller);
    before_[place - slots_] = std::move(*place);
    *place = {};
    place->was_missed = how_well(missing_.guid, guid) >= 3 && !is_other;
    place->device = controller;
    place->instance = instance;
    place->hides = kUnheard;
    place->sleeps = steam_ && steam_->is_of_system(device);
    place->guid = guid;
    place->number = number;
    const char* name = SDL_GameControllerName(controller);
    place->name = name ? name : "";
    char* mapping = SDL_GameControllerMapping(controller);
    place->mapping = mapping ? mapping : "no mapping";
    SDL_free(mapping);
    place->own_buttons.resize(static_cast<size_t>(std::max(0, SDL_JoystickNumButtons(joystick))));
    place->own_axes.resize(static_cast<size_t>(std::max(0, SDL_JoystickNumAxes(joystick))));
    place->hats.resize(static_cast<size_t>(std::max(0, SDL_JoystickNumHats(joystick))));
    learn(*place, is_guessed);
#if !defined(__SWITCH__)  // there it may be nobody's until somebody presses something on it
    say(*place);
#endif
#if defined(__EMSCRIPTEN__)
    place->stick.tap();  // a browser only tells of a controller when somebody presses something on it, and keeps that press to itself
#endif
}

// SDL looks only every three seconds which controller each of Steam's gamepads stands for. Until then one that has just come may be in the place of another one
// that is still away. So it goes to its own as soon as that is known, and the other one is missed again.
void Controllers::recognise(Slot& slot) {
    std::string number = own_number_(slot.device);
    if (number.empty() || number == slot.number) return;
    slot.number = std::move(number);
    Slot* const own = std::find_if(slots_, slots_ + kSlots, [&](const Slot& other) {
        return other.has_gone && other.is_free() && other.number == slot.number && how_well(other.guid, slot.guid) >= 3;
    });
    if (own == slots_ + kSlots) return;
    *own = std::move(slot);
    own->was_missed = own->number == missing_.number;
    slot = std::exchange(before_[&slot - slots_], {});
}

// Finds out what stands on it, and what is to be said about it.
void Controllers::learn(Slot& slot, bool is_guessed) {
    SDL_Joystick* const joystick = SDL_GameControllerGetJoystick(slot.device);
    const SDL_JoystickGUID guid = SDL_JoystickGetGUID(joystick);
    ControllerFacts facts;
    const char* const name = SDL_JoystickName(joystick);
    facts.name = name ? name : slot.name;
    facts.mapping = slot.mapping;
    facts.type = static_cast<int>(SDL_GameControllerGetType(slot.device));
    facts.maker = SDL_JoystickGetVendor(joystick);
    facts.product = SDL_JoystickGetProduct(joystick);
    facts.version = SDL_JoystickGetProductVersion(joystick);
    facts.is_wireless = guid.data[0] == 5;  // the number of Bluetooth
    facts.reader = reader_of(guid);
    facts.listed = find_in_list(given_list(), slot.guid);
    const auto is_other = [&slot](const Slot& other) { return &other != &slot && other.device; };
    facts.is_built_in = is_built_in(facts, handheld_, std::none_of(slots_, slots_ + kSlots, is_other));
#if defined(__3DS__)
    // SDL's own mapping uses the letters printed on this handheld.
    facts.is_built_in = true;
    facts.listed = ControllerFacts::Listed::kNintendo;
#endif
    slot.kind = kind_of(facts);
    slot.places = places_of(facts);
    slot.listed = facts.listed;
    slot.types = facts.maker == kValve && facts.product != kMadeBySteam && (guid.data[14] == 'h' || guid.data[14] == 'v');
    slot.about = without_number(facts.name) + " " + numbers_of(facts.maker, facts.product);
    slot.story = "Controller: \"" + without_number(facts.name) + "\", " + numbers_of(facts.maker, facts.product) + ", type " + std::to_string(facts.type) +
                 " for SDL, order of buttons from " + source_of(facts, guid.data[14], is_guessed) + ", " + name_of(slot.kind);
}

void Controllers::say(const std::string& line) {
    if (lines_-- > 0) log_line("%s", line.c_str());
}

void Controllers::say(Slot& slot) {
    if (!slot.story.empty()) say(slot.story);
    slot.story.clear();
}

void Controllers::disconnect(Slot& slot) {
    if (!slot.device) return;
    pause_ = 10;  // the game's input library only sees that the first slot has another controller if nobody was there for 5 steps
    renew_rumble(slot, false);
    if (slot.story.empty()) say("Gone: \"" + without_number(slot.name) + "\"");
    Slot gone;
    gone.has_gone = true;
    gone.guid = std::move(slot.guid);  // to know it again
    gone.number = std::move(slot.number);
    gone.kind = slot.kind;
    gone.lacks = find_lacks(static_cast<int>(&slot - slots_));
    SDL_GameControllerClose(slot.device);
    slot = std::move(gone);
}

uint32_t Controllers::find_lacks(int slot) const {
    uint32_t lacks = 0;
    for (int button = kFirstButton; button <= kLastAxis; button++) lacks |= has(slot, button) ? 0 : 1U << (button - kFirstButton);
    return lacks;
}

bool Controllers::miss(int slot) {
    if (slot < 0 || slot >= kSlots || !slots_[slot].has_gone) return false;
    missing_ = slots_[slot];
    for (Slot& one : slots_) one.was_missed = false;
    return true;
}

int Controllers::find_missing() const {
    const auto back = std::find_if(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.was_missed; });
    return back == slots_ + kSlots ? kMissing : static_cast<int>(back - slots_);
}

// --- Letters and places ----------------------------------------------------------------------------------------------

ControllerKind Controllers::usual_kind() const {
    return as_family(has_own_ ? ControllerKind::kHandheld : ControllerKind::kXbox, family_);
}

// The buttons on the touch screen have Nintendo's letters whatever the player has chosen.
ControllerKind Controllers::kind(int slot) const {
    const Slot* one = know(slot);
    return !one ? usual_kind() : one->touched ? ControllerKind::kHandheld : as_family(one->kind, family_);
}

int Controllers::place(int slot, int button) const {
    const Slot* one = get(slot);
    return place_of(button - kFirstButton, kind(slot), by_place_ && !(one && one->touched));
}

void Controllers::choose(ControllerFamily family, bool by_place) {
    if (family == family_ && by_place == by_place_) return;
    family_ = family;
    by_place_ = by_place;
    // A button that is held now would be another one when it is let go.
    for (Slot& slot : slots_) {
        for (int face = 0; slot.device && face < kFaces; face++) slot.buttons[face].let_go();
    }
}

Controllers::Former Controllers::former() const {
#if defined(__SWITCH__)
    return Former::kLetters;
#else
    const auto one = std::find_if(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.device; });
    if (one == slots_ + kSlots || family_of(one->kind) != ControllerFamily::kNintendo) return Former::kPlaces;
    if (one->listed == ControllerFacts::Listed::kNintendo) return Former::kLetters;
    return one->places[0] == kRightButton ? Former::kExchanged : Former::kPlaces;
#endif
}

// Which of ours a button of SDL's is, -1 for none.
int Controllers::find_button(const Slot& slot, int button) const {
    const auto found = std::find(std::begin(kOrder), std::end(kOrder), button);
    if (button == kNone || found == std::end(kOrder)) return -1;
    int number = static_cast<int>(found - std::begin(kOrder));
    if (number >= kFaces) return number;
#if defined(__SWITCH__)
    // SDL thinks of the letters of a whole controller. On the right half, held on its side, A is where B would be, B where Y, Y where X, and X where A.
    // It always has eight controllers there, one for each player of the console.
    if (holds_right_half(slot.instance)) number = (number + 1) % kFaces;
#endif
    return face_at(slot.places[static_cast<size_t>(number)], as_family(slot.kind, family_), by_place_);
}

// --- What scripts ask ------------------------------------------------------------------------------------------------

std::string Controllers::name(int slot) const {
    const Slot* one = get(slot);
    return one ? one->name : std::string();
}

std::string Controllers::about(int slot) const {
    const Slot* one = get(slot);
    return one ? one->about : locked() != Locked::kNot ? "a Steam Controller that cannot be read" : devices_ ? "no controller" : "";
}

std::string Controllers::mapping(int slot) const {
    if (slot < 0 || slot >= kSlots) return "device index out of range";
    const Slot* one = get(slot);
    return one ? one->mapping : "no mapping";
}

int Controllers::button_count(int slot) const {
    const Slot* one = get(slot);
    return !one ? 0 : one->device ? static_cast<int>(one->own_buttons.size()) : kButtons;
}

int Controllers::axis_count(int slot) const {
    const Slot* one = get(slot);
    return !one ? 0 : one->device ? static_cast<int>(one->own_axes.size()) : kLastAxis - kFirstAxis + 1;
}

int Controllers::hat_count(int slot) const {
    const Slot* one = get(slot);
    return one ? static_cast<int>(one->hats.size()) : 0;
}

int Controllers::hat(int slot, int hat) const {
    const Slot* one = get(slot);
    return one && hat >= 0 && static_cast<size_t>(hat) < one->hats.size() ? one->hats[static_cast<size_t>(hat)] : 0;
}

bool Controllers::has(int slot, int button) const {
    if (slot == kMissing) return button < kFirstButton || button > kLastAxis || !(missing_.lacks >> (button - kFirstButton) & 1);
    const Slot* one = get(slot);
    const bool is_axis = button >= kFirstAxis && button <= kLastAxis;
    if (!one || button < kFirstButton || (button > kLastButton && !is_axis)) return true;
    if (one->touched) return !is_axis && (TouchControls::all() >> (button - kFirstButton) & 1);
    const int stick = is_axis ? (button - kFirstAxis) / 2 : button == kLeftStick ? 0 : button == kRightStick ? 1 : -1;
    if (one->kind == ControllerKind::kHandheld && stick >= count_sticks()) return false;
    if (one->keyed) return stick < 0;
    if (one->is_small) return stick < 0 && button != kLeftTrigger && button != kRightTrigger;
    if (!one->device) return true;
    if (button == kRightStick && one->kind == ControllerKind::kSteam2015 && one->types) return false;  // SDL's driver never says that its pad is pressed
    const auto is_there = [](const SDL_GameControllerButtonBind& bind) { return bind.bindType != SDL_CONTROLLER_BINDTYPE_NONE; };
    if (is_axis) return is_there(SDL_GameControllerGetBindForAxis(one->device, static_cast<SDL_GameControllerAxis>(button - kFirstAxis)));
    if (button == kLeftTrigger) return is_there(SDL_GameControllerGetBindForAxis(one->device, SDL_CONTROLLER_AXIS_TRIGGERLEFT));
    if (button == kRightTrigger) return is_there(SDL_GameControllerGetBindForAxis(one->device, SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
    return is_there(SDL_GameControllerGetBindForButton(one->device, kOrder[button - kFirstButton]));
}

const Press* Controllers::press(int slot, int button) const {
    const Slot* one = get(slot);
    if (!one) return nullptr;
    if (button >= kFirstButton && button <= kLastButton) return &one->buttons[button - kFirstButton];
    if (button >= kGuide && button <= kLastExtra) return &one->buttons[kButtons + button - kGuide];
    if (button >= 0 && static_cast<size_t>(button) < one->own_buttons.size()) return &one->own_buttons[static_cast<size_t>(button)];
    return nullptr;
}

bool Controllers::any_button(const Slot& slot) {
    const auto pressed = [](const Press& button) { return button.pressed(); };
    return std::any_of(std::begin(slot.buttons), std::end(slot.buttons), pressed) ||
           std::any_of(slot.own_buttons.begin(), slot.own_buttons.end(), pressed);
}

// The first two of the extras call up the system, or take a picture of the screen for it. A device counts them among its own as well.
bool Controllers::anything_pressed(int slot) const {
    if (slot < 0 || slot >= kSlots) return false;
    const Press* const extras = slots_[slot].buttons + kButtons;
    return any_button(slots_[slot]) && !extras[0].pressed() && !extras[1].pressed();
}

int Controllers::count_down(int slot) const {
    const Slot* one = get(slot);
    if (!one) return 0;
    const auto buttons = std::count_if(std::begin(one->buttons), std::end(one->buttons), [](const Press& button) { return button.down(); });
    return static_cast<int>(buttons) + (one->stick.down() ? 1 : 0);
}

bool Controllers::back_pressed() const {
    return std::any_of(std::begin(slots_), std::end(slots_), [](const Slot& slot) { return !slot.touched && slot.buttons[0].pressed(); });
}

bool Controllers::down(int slot, int button) const {
    const Press* one = press(slot, button);
    return one && one->down();
}

bool Controllers::pressed(int slot, int button) const {
    const Press* one = press(slot, button);
    return one && one->pressed();
}

bool Controllers::released(int slot, int button) const {
    const Press* one = press(slot, button);
    return one && one->released();
}

double Controllers::value(int slot, int button) const {
    const Slot* one = get(slot);
    if (one && (button == kLeftTrigger || button == kRightTrigger)) return one->triggers[button - kLeftTrigger];
    return down(slot, button);
}

double Controllers::axis(int slot, int axis) const {
    const Slot* one = get(slot);
    if (!one) return 0;
    if (axis == kLeftTrigger || axis == kRightTrigger) return one->triggers[axis - kLeftTrigger];
    if (one->hides > 0) return 0;
    double position = 0;
    if (axis >= kFirstAxis && axis <= kLastAxis) position = one->axes[axis - kFirstAxis];
    else if (axis >= 0 && static_cast<size_t>(axis) < one->own_axes.size()) position = one->own_axes[static_cast<size_t>(axis)];
    const double zone = one->dead_zone, distance = std::fabs(position);
    return distance <= zone || zone >= 1 ? 0 : std::copysign((distance - zone) / (1 - zone), position);
}

void Controllers::set_dead_zone(int slot, double zone) {
    if (slot >= 0 && slot < kSlots) slots_[slot].dead_zone = std::clamp(zone, 0.0, 1.0);
}

double Controllers::dead_zone(int slot) const {
    const Slot* one = get(slot);
    return one ? one->dead_zone : 0;
}

// --- Rumble ----------------------------------------------------------------------------------------------------------

void Controllers::rumble(int slot, double left, double right, double seconds) {
    left = std::clamp(left, 0.0, 1.0);
    right = std::clamp(right, 0.0, 1.0);
    if (!connected(slot) || (!slots_[slot].device && !slots_[slot].touched)) return;
    Slot& one = slots_[slot];
    if (one.touched) {
        pulsing_ = left > 0 || right > 0;
        pulse(std::max(left, right));
        return;
    }
    if (one.left != left || one.right != right) one.renew_at = 0;
    one.left = left;
    one.right = right;
    one.rumble_end = now() + seconds;
    renew_rumble(one, true);
}

void Controllers::stop_pulse() {
    if (pulsing_) pulse(0);
    pulsing_ = false;
}

// The motors are only told to run for a second at most, and then again and again, so that they stop when the program does.
void Controllers::renew_rumble(Slot& slot, bool focused) {
    const double time = now(), length = std::min(slot.rumble_end - time, 1.0);
    const bool on = focused && length > 0 && (slot.left > 0 || slot.right > 0);
    if (on ? time < slot.renew_at : slot.renew_at < 0) return;
#if defined(__SWITCH__)
    shake_switch(slot.instance, on ? slot.left : 0, on ? slot.right : 0);
#else
    const auto strength = [&](double part) { return static_cast<Uint16>(on ? std::lround(part * 65535) : 0); };
    SDL_GameControllerRumble(slot.device, strength(slot.left), strength(slot.right),
                             on ? static_cast<Uint32>(std::lround(length * 1000)) : 0);
#endif
    slot.renew_at = on ? time + 0.5 : -1;
}

// --- Light -----------------------------------------------------------------------------------------------------------

void Controllers::shine(int slot, int red, int green, int blue) {
    if (!connected(slot) || slots_[slot].scripted || slots_[slot].touched) return;
    const auto part = [](int value) { return static_cast<Uint8>(std::clamp(value, 0, 255)); };
    SDL_GameControllerSetLED(slots_[slot].device, part(red), part(green), part(blue));
}

// --- What SDL reports ------------------------------------------------------------------------------------------------

void Controllers::look() {
    if (devices_) {
        for (const int key : take_pad_keys()) press_key(key);
    }
    if (steam_ && steam_->update()) {
        // The system's gamepad of one that could not be read after all.
        for (int device = 0; device < SDL_NumJoysticks(); device++) {
            if (steam_->is_of_system(device)) connect(device);
        }
    }
    if (steam_ && steam_->is_touched()) touched_at_ = now();
    if (locked() != Locked::kNot && !std::exchange(told_locked_, true)) {
        say("There is a Steam Controller that this program may not read. Only what it types gets here" +
            std::string(locked() == Locked::kSleeps ? ", and nothing of the gamepad that the system has made of it" : ""));
    }
    for (Slot& slot : slots_) {
        if (slot.types && is_in_use(slot)) slot.used_at = now();
    }
}

Controllers::Locked Controllers::locked() const {
    if (!steam_ || !steam_->is_locked()) return Locked::kNot;
    const auto one = std::find_if(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.device && slot.kind == ControllerKind::kSteam2026; });
    return one == slots_ + kSlots ? Locked::kLocked : one->sleeps ? Locked::kSleeps : Locked::kNot;
}

bool Controllers::is_in_use(const Slot& slot) {
    for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) {
        if (SDL_GameControllerGetButton(slot.device, static_cast<SDL_GameControllerButton>(button))) return true;
    }
    for (int axis = 0; axis < SDL_CONTROLLER_AXIS_MAX; axis++) {
        if (std::fabs(from_axis(SDL_GameControllerGetAxis(slot.device, static_cast<SDL_GameControllerAxis>(axis)))) > kPushed) return true;
    }
    return false;
}

constexpr double kEcho = 0.25;  // seconds, so long after a button a key may still come of it

bool Controllers::any_types() const {
    return std::any_of(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.types; });
}

bool Controllers::may_type() const {
    const auto is_used = [](const Slot& slot) { return slot.types && slot.used_at >= 0 && now() < slot.used_at + kEcho; };
    return (steam_ && steam_->is_waking()) || std::any_of(slots_, slots_ + kSlots, is_used);
}

bool Controllers::may_point() const { return may_type() || (touched_at_ >= 0 && now() < touched_at_ + kEcho); }

void Controllers::handle(const SDL_Event& event, bool focused) {
    switch (event.type) {
        case SDL_JOYDEVICEADDED: connect(event.jdevice.which); break;
        case SDL_CONTROLLERDEVICEADDED: connect(event.cdevice.which); break;  // on the Switch nothing else tells of those that are there at the start
        case SDL_JOYDEVICEREMOVED:
            if (Slot* slot = find(event.jdevice.which)) disconnect(*slot);
            break;
#if SDL_VERSION_ATLEAST(2, 30, 0)
        case SDL_CONTROLLERSTEAMHANDLEUPDATED:
            if (Slot* slot = find(event.cdevice.which)) recognise(*slot);
            break;
#endif
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            if (Slot* slot = find(event.cbutton.which)) {
                slot->used_at = now();
                const int button = find_button(*slot, event.cbutton.button);
                if (button >= 0) slot->buttons[button].set(event.type == SDL_CONTROLLERBUTTONDOWN && focused);
            }
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                const int trigger = event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? kLeftTrigger : kRightTrigger;
                Slot* slot = find(event.caxis.which);
                if (slot && !is_silence(event.caxis.value)) slot->speaks[trigger - kLeftTrigger] = true;
                if (slot) slot->buttons[trigger - kFirstButton].set(focused && slot->speaks[trigger - kLeftTrigger] && from_axis(event.caxis.value) >= 0.5);
            }
            break;
        case SDL_JOYBUTTONDOWN:
        case SDL_JOYBUTTONUP:
            if (Slot* slot = find(event.jbutton.which)) {
                if (event.jbutton.button < slot->own_buttons.size()) {
                    slot->own_buttons[event.jbutton.button].set(event.type == SDL_JOYBUTTONDOWN && focused);
                }
            }
            break;
        default: break;
    }
}

// Sticks, triggers and hats are taken as they are now.
void Controllers::read(Slot& slot, bool focused) {
    const auto axis = [&](SDL_GameControllerAxis which) {
        return focused ? from_axis(SDL_GameControllerGetAxis(slot.device, which)) : 0;
    };
    slot.axes[0] = axis(SDL_CONTROLLER_AXIS_LEFTX);
    slot.axes[1] = axis(SDL_CONTROLLER_AXIS_LEFTY);
    slot.axes[2] = axis(SDL_CONTROLLER_AXIS_RIGHTX);
    slot.axes[3] = axis(SDL_CONTROLLER_AXIS_RIGHTY);
    for (const int i : {0, 1}) {
        const Sint16 pulled = SDL_GameControllerGetAxis(slot.device, i == 0 ? SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        if (!is_silence(pulled)) slot.speaks[i] = true;
        slot.triggers[i] = slot.speaks[i] && focused ? std::max(0.0, from_axis(pulled)) : 0;
    }
    SDL_Joystick* joystick = SDL_GameControllerGetJoystick(slot.device);
    for (size_t i = 0; i < slot.own_axes.size(); i++) {
        slot.own_axes[i] = focused ? from_axis(SDL_JoystickGetAxis(joystick, static_cast<int>(i))) : 0;
    }
    for (size_t i = 0; i < slot.hats.size(); i++) {
        slot.hats[i] = focused ? SDL_JoystickGetHat(joystick, static_cast<int>(i)) : 0;
    }
}

void Controllers::play_script(int number, int64_t step) {
    Slot& slot = slots_[number];
    for (const ScriptedPush& push : slot.pushes) {
        if (push.end <= step) slot.axes[push.axis] = 0;
    }
    for (const ScriptedPush& push : slot.pushes) {
        if (push.begin <= step && step < push.end) slot.axes[push.axis] = push.value;
    }
    if (slot.script.empty()) return;
    bool held[kButtons + 1] = {};
    for (const ScriptedPress& press : slot.script) {
        if (press.button >= 0 && press.button <= kButtons) held[press.button] |= press.begin <= step && step < press.end;
    }
    const bool is_off = held[ScriptedPress::kOff];
    if (is_off == slot.scripted) {
        if (is_off) slot.lacks = find_lacks(number), pause_ = 10;
        slot.scripted = slot.was_missed = !is_off;
        slot.has_gone = is_off;
    }
    for (int button = 0; button < kButtons; button++) {
        if (held[button] && !is_off) slot.buttons[button].set(true);
        else slot.buttons[button].let_go();  // for no longer than the test says, also after take_up()
    }
    slot.triggers[0] = held[kLeftTrigger - kFirstButton];
    slot.triggers[1] = held[kRightTrigger - kFirstButton];
}

void Controllers::begin_step(int64_t step, bool focused) {
    for (int slot = 0; slot < kSlots; slot++) play_script(slot, step);
    for (Slot& slot : slots_) {
        if (slot.device) {
            read(slot, focused);
            renew_rumble(slot, focused);
        }
        slot.stick.set(is_pushed(slot));
        if (shared_touch_ && !slot.touched) {
            if (slot.first_read || !focused) slot.stick.clear();
            slot.first_read = !focused;
            slot.starts = slot.stick.began() || std::any_of(slot.buttons, slot.buttons + kButtons, [](const Press& button) { return button.began(); });
        }
        if (slot.stick.is_ignored()) {
            std::fill(std::begin(slot.axes), std::end(slot.axes), 0.0);
            std::fill(slot.own_axes.begin(), slot.own_axes.end(), 0.0);
        }
        for (const int trigger : {kLeftTrigger, kRightTrigger}) {
            if (slot.buttons[trigger - kFirstButton].is_ignored()) slot.triggers[trigger - kLeftTrigger] = 0;
        }
        slot.moves = false;
        for (size_t axis = 0; axis < std::size(slot.axes); axis++) {
            constexpr double kTrembles = 0.05;  // less than that also a thumb that holds still
            const double way = slot.axes[axis] - slot.slow_axes[axis];
            slot.moves |= std::fabs(way) > kTrembles;
            slot.slow_axes[axis] += 0.2 * way;
        }
        slot.rolls = false;
        slot.hides = std::max(0, slot.hides - 1);
        slot.stick.begin_step();
        for (Press& button : slot.buttons) button.begin_step();
        for (Press& button : slot.own_buttons) button.begin_step();
        if (!slot.story.empty() && any_button(slot)) say(slot);
        slot.sleeps = slot.sleeps && !slot.stick.pressed() && !any_button(slot);
        // The key that has brought one lasts until the game listens.
        if (slot.keyed && slot.hides > 0) std::for_each(std::begin(slot.buttons), std::end(slot.buttons), [](Press& button) { button.put_off(); });
    }
}

bool Controllers::is_pushed(const Slot& slot) {
    return std::any_of(std::begin(slot.axes), std::end(slot.axes), [](double axis) { return std::fabs(axis) > kPushed; });
}

bool Controllers::take_press(bool focused) {
    constexpr int kUp = kLastButton - 3 - kFirstButton, kRight = kLastButton - kFirstButton;
    bool any = false;
    for (Slot& slot : slots_) {
        if (!slot.device && !slot.keyed) continue;
        if (slot.device) {
            read(slot, focused);
            renew_rumble(slot, focused);  // it ends when it has to
        }
        slot.stick.set(is_pushed(slot));
        bool taken = slot.stick.take_away();
        // A thumb that was on the pad before may roll over it as long as it does not leave it.
        Press *const begin = slot.buttons + kUp, *const end = slot.buttons + kRight + 1;
        const bool is_on = std::any_of(begin, end, [](const Press& way) { return way.is_held(); });
        slot.rolls = is_on && (slot.rolls || std::any_of(begin, end, [](const Press& way) { return way.goes_on(); }));
        for (int button = 0; button < kButtons + kExtras; button++) {
            if (!(slot.rolls && button >= kUp && button <= kRight)) taken |= slot.buttons[button].take_away();
        }
        if (taken) std::for_each(slot.own_buttons.begin(), slot.own_buttons.end(), [](Press& button) { button.take_away(); });
        any |= taken;
    }
    return any;
}

void Controllers::tap(int slot, int button) {
    if (connected(slot)) slots_[slot].buttons[button - kFirstButton].tap();
}

bool Controllers::begun(int slot) const {
    const Slot* one = get(slot);
    return one && (one->stick.pressed() || any_button(*one));
}

bool Controllers::walks(int slot) const {
    const Slot* one = get(slot);
    constexpr int kUp = kLastButton - 3 - kFirstButton;  // and the other three
    return one && (one->stick.pressed() || std::any_of(one->buttons + kUp, one->buttons + kUp + 4, [](const Press& way) { return way.pressed(); }));
}

bool Controllers::moves(int slot) const {
    const Slot* one = get(slot);
    return one && one->moves;
}

void Controllers::take_up(int slot) {
    if (!connected(slot)) return;
    slots_[slot].hides = std::max(1, slots_[slot].hides);
    for (Press& button : slots_[slot].buttons) button.put_off();
    for (Press& button : slots_[slot].own_buttons) button.put_off();
}

void Controllers::put_down(int slot) {
    if (!connected(slot)) return;
    Slot& one = slots_[slot];
    one.stick.clear();
    for (Press& button : one.buttons) button.clear();
    for (Press& button : one.own_buttons) button.clear();
    std::fill(std::begin(one.triggers), std::end(one.triggers), 0.0);
    one.hides = std::max(one.hides, 1);
}

void Controllers::release_all() {
    stop_pulse();
    for (Slot& slot : slots_) {
        if (shared_touch_) slot.first_read = true;
        for (Press& button : slot.buttons) button.let_go();
        for (Press& button : slot.own_buttons) button.let_go();
    }
}

}  // namespace beyond
