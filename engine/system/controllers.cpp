#include "system/controllers.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>

#include "system/platform.h"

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

double from_axis(Sint16 value) { return std::max(-1.0, value / 32767.0); }

// SDL knows the order of buttons for most controllers. For others this takes the usual one, so that they can be played with.
// Not for things that are no controllers, like motion sensors, which the system shows as joysticks too.
void guess_mapping(int device) {
    SDL_Joystick* joystick = SDL_JoystickOpen(device);
    if (!joystick) return;
    const int buttons = SDL_JoystickNumButtons(joystick), axes = SDL_JoystickNumAxes(joystick), hats = SDL_JoystickNumHats(joystick);
    char guid[33] = "";
    SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(joystick), guid, sizeof guid);
    std::string mapping = std::string(guid) + ",Controller,a:b0,b:b1,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,";
    mapping += buttons >= 12 ? "lefttrigger:b6,righttrigger:b7,back:b8,start:b9,leftstick:b10,rightstick:b11,"
                             : "back:b6,start:b7,leftstick:b8,rightstick:b9,";
    if (hats > 0) mapping += "dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,";
    else if (buttons >= 16) mapping += "dpup:b12,dpdown:b13,dpleft:b14,dpright:b15,";
    mapping += "leftx:a0,lefty:a1,";
    if (axes >= 4) mapping += "rightx:a2,righty:a3,";
    SDL_JoystickClose(joystick);
    if (buttons >= 4 && (axes >= 2 || hats > 0)) SDL_GameControllerAddMapping(mapping.c_str());
}

}  // namespace

bool Controllers::start(bool devices) {
    if (!devices) return true;
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");     // buttons go by their place
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");     // Input decides about that
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
    SDL_SetHint(SDL_HINT_TV_REMOTE_AS_JOYSTICK, "0");                // it is a keyboard then, and so are the phones' fingerprint sensors
#if defined(_WIN32)
    // In Wine a thread of this library goes on for a moment after SDL has unloaded it, and crashes. So it stays loaded.
    SDL_LoadObject("XInput1_4.dll");
#elif defined(__linux__) && !defined(__ANDROID__)
    // Without libudev an SDL before 2.26 finds no controller and crashes at the end, unless it is told to look for them by itself.
    void* udev = SDL_LoadObject("libudev.so.1");
    if (!udev) udev = SDL_LoadObject("libudev.so.0");
    if (udev) SDL_UnloadObject(udev);
    else SDL_setenv("SDL_JOYSTICK_DISABLE_UDEV", "1", 0);
#endif
    devices_ = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;  // SDL then reports those that are connected already
    return devices_;
}

void Controllers::stop() {
    for (Slot& slot : slots_) disconnect(slot);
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

void Controllers::add_script(std::vector<ScriptedPress> presses) {
    script_ = std::move(presses);
    make(slots_[0], "Script");
    slots_[0].scripted = true;
}

bool Controllers::any() const {
    return std::any_of(slots_, slots_ + kSlots, [](const Slot& slot) { return slot.device || slot.scripted; });
}

void Controllers::set_touch(bool there, const TouchControls::Held& held) {
    Slot& slot = slots_[0];
    if (pause_ > 0) pause_--;
    if (there && !slot.touched && pause_ == 0 && !slot.device && !slot.scripted) {
        make(slot, "Touch");
        slot.touched = true;
    }
    if (!slot.touched) return;
    if (!there) {
        slot.touched = false;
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

const Controllers::Slot* Controllers::get(int slot) const {
    if (slot < 0 || slot >= kSlots) return nullptr;
    return slots_[slot].device || slots_[slot].scripted || slots_[slot].touched ? &slots_[slot] : nullptr;
}

Controllers::Slot* Controllers::find(int32_t instance) {
    for (Slot& slot : slots_) {
        if (slot.device && slot.instance == instance) return &slot;
    }
    return nullptr;
}

// A controller that comes back takes its old slot if it is still free, any other the first one that nobody had yet.
void Controllers::connect(int device) {
    const SDL_JoystickID instance = SDL_JoystickGetDeviceInstanceID(device);
    if (find(instance)) return;
    if (!SDL_IsGameController(device)) guess_mapping(device);
    if (!SDL_IsGameController(device)) return;  // or it is one that the player told SDL to ignore
    char guid[33] = "";
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(device), guid, sizeof guid);
    Slot* place = nullptr;
    int best = 0;
    for (Slot& slot : slots_) {
        const int fits = slot.device || slot.scripted || slot.touched ? 0 : slot.guid == guid ? 3 : slot.guid.empty() ? 2 : 1;
        if (fits > best) best = fits, place = &slot;
    }
    SDL_GameController* controller = place ? SDL_GameControllerOpen(device) : nullptr;
    if (!controller) return;

    SDL_Joystick* joystick = SDL_GameControllerGetJoystick(controller);
    *place = {};
    place->device = controller;
    place->instance = instance;
    place->guid = guid;
    const char* name = SDL_GameControllerName(controller);
    place->name = name ? name : "";
    char* mapping = SDL_GameControllerMapping(controller);
    place->mapping = mapping ? mapping : "no mapping";
    SDL_free(mapping);
    place->own_buttons.resize(static_cast<size_t>(std::max(0, SDL_JoystickNumButtons(joystick))));
    place->own_axes.resize(static_cast<size_t>(std::max(0, SDL_JoystickNumAxes(joystick))));
    place->hats.resize(static_cast<size_t>(std::max(0, SDL_JoystickNumHats(joystick))));
}

void Controllers::disconnect(Slot& slot) {
    // The game's input library only sees that the first slot has another controller if nobody was there for 5 steps.
    if (slot.device) pause_ = 10;
    if (slot.device) SDL_GameControllerClose(slot.device);
    std::string guid = std::move(slot.guid);
    slot = {};
    slot.guid = std::move(guid);  // to know it again
}

// --- What scripts ask ------------------------------------------------------------------------------------------------

std::string Controllers::name(int slot) const {
    const Slot* one = get(slot);
    return one ? one->name : std::string();
}

std::string Controllers::guid(int slot) const {
    if (slot < 0 || slot >= kSlots) return "device index out of range";
    const Slot* one = get(slot);
    return one ? one->guid : "none";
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

bool Controllers::anything_pressed() const { return std::any_of(std::begin(slots_), std::end(slots_), any_button); }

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
    if (!connected(slot) || slots_[slot].scripted) return;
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
    const auto strength = [&](double part) { return static_cast<Uint16>(on ? std::lround(part * 65535) : 0); };
    SDL_GameControllerRumble(slot.device, strength(slot.left), strength(slot.right),
                             on ? static_cast<Uint32>(std::lround(length * 1000)) : 0);
    slot.renew_at = on ? time + 0.5 : -1;
}

// --- What SDL reports ------------------------------------------------------------------------------------------------

void Controllers::handle(const SDL_Event& event, bool focused) {
    switch (event.type) {
        case SDL_JOYDEVICEADDED: connect(event.jdevice.which); break;
        case SDL_JOYDEVICEREMOVED:
            if (Slot* slot = find(event.jdevice.which)) disconnect(*slot);
            break;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            if (Slot* slot = find(event.cbutton.which)) {
                for (size_t i = 0; i < SDL_arraysize(kOrder); i++) {
                    if (kOrder[i] == event.cbutton.button) slot->buttons[i].set(event.type == SDL_CONTROLLERBUTTONDOWN && focused);
                }
            }
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT || event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                const int trigger = event.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? kLeftTrigger : kRightTrigger;
                Slot* slot = find(event.caxis.which);
                if (slot) slot->buttons[trigger - kFirstButton].set(focused && from_axis(event.caxis.value) >= 0.5);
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
    slot.triggers[0] = std::max(0.0, axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT));
    slot.triggers[1] = std::max(0.0, axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
    SDL_Joystick* joystick = SDL_GameControllerGetJoystick(slot.device);
    for (size_t i = 0; i < slot.own_axes.size(); i++) {
        slot.own_axes[i] = focused ? from_axis(SDL_JoystickGetAxis(joystick, static_cast<int>(i))) : 0;
    }
    for (size_t i = 0; i < slot.hats.size(); i++) {
        slot.hats[i] = focused ? SDL_JoystickGetHat(joystick, static_cast<int>(i)) : 0;
    }
}

void Controllers::begin_step(int64_t step, bool focused) {
    for (Slot& slot : slots_) {
        if (slot.device) {
            read(slot, focused);
            renew_rumble(slot, focused);
        } else if (slot.scripted) {
            bool held[kButtons] = {};
            for (const ScriptedPress& press : script_) {
                if (press.button >= 0 && press.button < kButtons) held[press.button] |= press.begin <= step && step < press.end;
            }
            for (int button = 0; button < kButtons; button++) slot.buttons[button].set(held[button]);
            slot.triggers[0] = held[kLeftTrigger - kFirstButton];
            slot.triggers[1] = held[kRightTrigger - kFirstButton];
        }
        slot.stick.set(std::any_of(std::begin(slot.axes), std::end(slot.axes), [](double axis) { return std::fabs(axis) > kPushed; }));
        slot.stick.begin_step();
        for (Press& button : slot.buttons) button.begin_step();
        for (Press& button : slot.own_buttons) button.begin_step();
    }
}

void Controllers::tap(int slot, int button) {
    if (connected(slot)) slots_[slot].buttons[button - kFirstButton].tap();
}

bool Controllers::begun(int slot) const {
    const Slot* one = get(slot);
    return one && (one->stick.pressed() || any_button(*one));
}

void Controllers::hold_on(int slot) {
    if (!connected(slot) || slots_[slot].scripted) return;  // a test presses for exactly as long as it says
    for (Press& button : slots_[slot].buttons) button.hold_on();
    for (Press& button : slots_[slot].own_buttons) button.hold_on();
}

void Controllers::release_all() {
    stop_pulse();
    for (Slot& slot : slots_) {
        for (Press& button : slot.buttons) button.let_go();
        for (Press& button : slot.own_buttons) button.let_go();
    }
}

}  // namespace beyond
