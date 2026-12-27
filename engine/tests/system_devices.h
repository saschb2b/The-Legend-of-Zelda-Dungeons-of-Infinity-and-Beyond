// Controllers that only exist inside SDL, and the program's loop, for the tests of the input. No window appears.
#pragma once

#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "system/input.h"
#include "system/window.h"
#include "tests/system_checks.h"
#include "tests/system_events.h"

namespace beyond {

// Real controllers stay out of the tests. Some would even notice that SDL asks them. To be called before SDL starts. `others` are the numbers of
// more devices that a test makes, like "0x045e/0x0b12,".
inline void ignore_real_controllers(const std::string& others = {}) {
    std::string ours = others;
    for (int product = 1; product <= 32; product++) {
        char text[20];
        SDL_snprintf(text, sizeof text, "0x1209/0x%04X,", static_cast<unsigned>(product));
        ours += text;
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, ours.c_str());
}

// The program's loop.
struct Program {
    Window window;
    Input input;
    int64_t steps = 0;

    explicit Program(bool devices) {
        WindowSettings settings;
        settings.title = "test";
        settings.width = 640;
        settings.height = 480;
        settings.full_screen = false;
        settings.hidden = true;
        std::string error;
        const bool opened = window.open(settings, error);
        check(opened, "a window: " + error);
        check(input.start(devices), "input starts");
        step();
    }
    ~Program() {
        input.stop();
        window.close();
    }

    void step() {
        take_events(window, input);
        input.begin_step(steps++);
    }
    int find(const std::string& name) const {
        for (int slot = 0; slot < Controllers::kSlots; slot++) {
            if (input.controllers.name(slot) == name) return slot;
        }
        return -1;
    }
};

// A key by its place on the keyboard and the character on it.
inline void send_key(SDL_Scancode place, SDL_Keycode character, bool down) {
    SDL_Event event = make_event(down ? SDL_KEYDOWN : SDL_KEYUP);
    event.key.keysym.scancode = place;
    event.key.keysym.sym = character;
    SDL_PushEvent(&event);
}
inline void send_key(SDL_Scancode place, bool down) { send_key(place, SDL_GetKeyFromScancode(place), down); }

#if SDL_VERSION_ATLEAST(2, 24, 0)

struct Rumble {
    double time;  // seconds since SDL started
    int left, right;
};

inline double seconds() { return SDL_GetTicks() / 1000.0; }

class Device {
public:
    Device(Uint16 type, int buttons, int axes, int hats, Uint16 product, const char* name, Uint16 maker = 0x1209) {
        SDL_VirtualJoystickDesc shape{};
        shape.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        shape.type = type;
        shape.nbuttons = static_cast<Uint16>(buttons);
        shape.naxes = static_cast<Uint16>(axes);
        shape.nhats = static_cast<Uint16>(hats);
        shape.vendor_id = maker;  // the first numbers of the usual one are meant for tests
        shape.product_id = product;
        shape.name = name;
        shape.userdata = this;
        shape.Rumble = [](void* self, Uint16 left, Uint16 right) {
            static_cast<Device*>(self)->rumbles.push_back({seconds(), left, right});
            return 0;
        };
        joystick_ = SDL_JoystickOpen(SDL_JoystickAttachVirtualEx(&shape));
        number_ = SDL_JoystickInstanceID(joystick_);
    }
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    ~Device() {
        for (int i = SDL_NumJoysticks() - 1; i >= 0; i--) {
            if (SDL_JoystickGetDeviceInstanceID(i) == number_) SDL_JoystickDetachVirtual(i);
        }
        let_go();
    }

    bool there() const { return joystick_ != nullptr; }
    // Nobody has it open any more, so SDL forgets everything about it that it does not need for the list.
    void let_go() {
        if (joystick_) SDL_JoystickClose(joystick_);
        joystick_ = nullptr;
    }
    // Each change is reported on its own, as a real device does.
    void button(int number, bool down) {
        SDL_JoystickSetVirtualButton(joystick_, number, down);
        SDL_JoystickUpdate();
    }
    void axis(int number, int value) {
        SDL_JoystickSetVirtualAxis(joystick_, number, static_cast<Sint16>(value));
        SDL_JoystickUpdate();
    }
    void hat(int number, Uint8 value) {
        SDL_JoystickSetVirtualHat(joystick_, number, value);
        SDL_JoystickUpdate();
    }

    std::vector<Rumble> rumbles;

private:
    SDL_Joystick* joystick_ = nullptr;
    SDL_JoystickID number_ = -1;
};

// The game does not see the sticks of a new controller at once (Controllers::take_up).
inline void settle(Program& program) {
    for (int i = 0; i < 20; i++) program.step();
}

// The first press on another device lasts through two steps and counts in the second one (Input::follow_hand). After this every press counts at once.
inline void take_in_hand(Program& program, Device& device) {
    device.button(0, true);
    device.button(0, false);
    for (int i = 0; i < 3; i++) program.step();
}

inline std::unique_ptr<Device> make_controller(Uint16 product, const char* name, Uint16 maker = 0x1209) {
    return std::make_unique<Device>(static_cast<Uint16>(SDL_JOYSTICK_TYPE_GAMECONTROLLER), SDL_CONTROLLER_BUTTON_MAX,
                                    SDL_CONTROLLER_AXIS_MAX, 0, product, name, maker);
}

#endif

}  // namespace beyond
