#include "system/controller_report.h"

#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "system/clock.h"
#include "system/controller_kinds.h"
#include "system/device.h"
#include "system/platform.h"
#include "system/steam_reports.h"

namespace beyond {

namespace {

constexpr int kValve = 0x28de;

struct Locked {
    explicit Locked(SDL_mutex* of) : lock(of) { SDL_LockMutex(lock); }
    ~Locked() { SDL_UnlockMutex(lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    SDL_mutex* const lock;
};

std::string in_hex(const uint8_t* bytes, size_t count) {
    std::string text;
    char two[4];
    for (size_t i = 0; i < count; i++) {
        std::snprintf(two, sizeof two, "%s%02x", i == 0 ? "" : " ", static_cast<unsigned>(bytes[i]));
        text += two;
    }
    return text;
}

std::string text_of(const char* text) { return text ? text : ""; }

std::string numbers(int maker, int product) {
    char text[16];
    std::snprintf(text, sizeof text, "%04x:%04x", static_cast<unsigned>(maker), static_cast<unsigned>(product));
    return text;
}

// One of SDL's joysticks, without opening it. Its name stands in the mapping again, which begins with a number for the device and then that.
std::string about_joystick(int device) {
    const char driver = static_cast<char>(SDL_JoystickGetDeviceGUID(device).data[14]);
    char* const found = SDL_GameControllerMappingForDeviceIndex(device);
    const std::string mapping = text_of(found);
    SDL_free(found);
    const size_t name = mapping.find(','), buttons = name == mapping.npos ? name : mapping.find(',', name + 1);
    return "SDL: \"" + without_number(text_of(SDL_JoystickNameForIndex(device))) + "\", " +
           numbers(SDL_JoystickGetDeviceVendor(device), SDL_JoystickGetDeviceProduct(device)) + ", version " +
           std::to_string(SDL_JoystickGetDeviceProductVersion(device)) + ", driver " + (driver ? std::string(1, driver) : "of the system") + ", type " +
           std::to_string(static_cast<int>(SDL_GameControllerTypeForIndex(device))) + ", " +
           (buttons == mapping.npos ? "no mapping" : mapping.substr(buttons + 1));
}

const char* down_or_up(bool down) { return down ? " down" : " up"; }

}  // namespace

// --- Devices that are read here --------------------------------------------------------------------------------------

class ControllerReport::Heard : public RawDevice {
public:
    Heard(ControllerReport& report, std::unique_ptr<RawDevice> device) : report_(report), device_(std::move(device)) {}
    ~Heard() override { report_.say("closed"); }
    int read(uint8_t* to, size_t most, int milliseconds) override {
        const int count = device_->read(to, most, milliseconds);
        if (count > 0) report_.take(to, static_cast<size_t>(count));
        if (count < 0) report_.say("it cannot be read any more");
        return count;
    }
    bool write(const std::vector<uint8_t>& report) override {
        return tell(report, [&] { return device_->write(report); });
    }
    bool set(const std::vector<uint8_t>& report) override {
        return tell(report, [&] { return device_->set(report); });
    }

private:
    // Much is said again and again. That only counts if it goes wrong or takes long.
    template <typename Do>
    bool tell(const std::vector<uint8_t>& report, const Do& what) {
        constexpr double kLong = 0.05;
        const double begin = Clock::now();
        const bool good = what();
        const double took = Clock::now() - begin;
        if (good && took < kLong && report == last_) return good;
        last_ = report;
        char end[40];
        std::snprintf(end, sizeof end, "%s in %.1f ms", good ? "" : ", refused", took * 1000);
        report_.say("told " + in_hex(report.data(), std::min<size_t>(report.size(), 10)) + end);
        return good;
    }

    ControllerReport& report_;
    const std::unique_ptr<RawDevice> device_;
    std::vector<uint8_t> last_;
};

class ControllerReport::HeardDevices : public RawDevices {
public:
    HeardDevices(ControllerReport& report, std::unique_ptr<RawDevices> devices) : report_(report), devices_(std::move(devices)) {}
    bool changed() override { return devices_->changed(); }
    std::vector<Place> list(int maker) override {
        const std::vector<Place> places = devices_->list(maker);
        std::string text;
        for (const Place& place : places) text += place.path + (place.is_free ? " " : "! ");
        if (text == last_) return places;
        last_ = text;
        const Locked locked(report_.lock_);
        report_.has_changed_ = true;
        return places;
    }
    std::string users(const std::string& path) override { return devices_->users(path); }
    std::unique_ptr<RawDevice> open(const std::string& path) override {
        std::unique_ptr<RawDevice> device = devices_->open(path);
        report_.say((device ? "opened " : "cannot open ") + path);
        return device ? std::make_unique<Heard>(report_, std::move(device)) : nullptr;
    }

private:
    ControllerReport& report_;
    const std::unique_ptr<RawDevices> devices_;
    std::string last_;
};

std::unique_ptr<RawDevices> ControllerReport::listen_to(std::unique_ptr<RawDevices> devices) {
    return devices ? std::make_unique<HeardDevices>(*this, std::move(devices)) : nullptr;
}

// The first ones of each number, and of those with buttons also every one in which something has happened.
void ControllerReport::take(const uint8_t* bytes, size_t count) {
    constexpr int kFirst = 3;
    constexpr size_t kPart = 18;  // the buttons, triggers and sticks
    const SteamReport report = read_steam_report(bytes, count);
    const bool is_state = report.what == SteamReport::kState;
    bool is_first = false, is_other = false;
    {
        const Locked locked(lock_);
        is_first = ++counts_[bytes[0]] <= kFirst;
        std::string& last = reports_[bytes[0]];
        const std::string now = is_state ? in_hex(bytes + 2, 4) : in_hex(bytes, count);
        is_other = !last.empty() && now != last;
        last = now;
    }
    // One that nobody knows may name the device.
    if (report.what == SteamReport::kOther) {
        if (is_first) say("sent " + std::to_string(count) + " bytes with the number " + in_hex(bytes, 1));
        return;
    }
    if (!is_state) return hear(kChange, "sent " + in_hex(bytes, count));
    What what = kChange;
    const auto note = [&](Way way) {
        is_other |= way != kStays;
        if (way == kLeaves) what = kPress;
    };
    constexpr int kNumber = -100;  // SDL's joysticks have other ones
    for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) note(move(kNumber - button, (report.buttons >> button & 1) * 32767));
    for (int axis = 0; axis < SDL_CONTROLLER_AXIS_MAX; axis++) {
        const int value = report.axes[static_cast<size_t>(axis)];
        note(move(kNumber - SDL_CONTROLLER_BUTTON_MAX - axis, axis < SDL_CONTROLLER_AXIS_TRIGGERLEFT ? value : (value + 32768) / 2));
    }
    if (is_other) hear(what, "sent " + in_hex(bytes, is_first ? count : kPart));
    else if (is_first) say("sent " + in_hex(bytes, count));
}

// --- What SDL says ---------------------------------------------------------------------------------------------------

int ControllerReport::watch(void* self, SDL_Event* event) {
    static_cast<ControllerReport*>(self)->take(*event);
    return 1;
}

void ControllerReport::take(const SDL_Event& event) {
    const auto button = [&](const std::string& name, bool down) { hear(down ? kPress : kChange, name + down_or_up(down)); };
    const auto axis = [&](int64_t what, int value, const std::string& name) {
        const Way way = move(what, value);
        if (way != kStays) hear(way == kLeaves ? kPress : kChange, name + " at " + std::to_string(value));
    };
    switch (event.type) {
        case SDL_JOYDEVICEADDED:
        case SDL_JOYDEVICEREMOVED: {
            say(event.type == SDL_JOYDEVICEADDED ? "a joystick comes" : "a joystick goes");
            const Locked locked(lock_);
            has_changed_ = true;
            break;
        }
        // Of its own buttons nobody knows which are pushed by themselves, so they only count when SDL knows them too.
        case SDL_JOYBUTTONDOWN:
        case SDL_JOYBUTTONUP: hear(kChange, "button " + std::to_string(event.jbutton.button) + down_or_up(event.type == SDL_JOYBUTTONDOWN)); break;
        case SDL_JOYHATMOTION: hear(kChange, "hat " + std::to_string(event.jhat.hat) + " at " + std::to_string(event.jhat.value)); break;
        case SDL_JOYAXISMOTION:
            if (move(event.jaxis.which * 1000 + event.jaxis.axis, event.jaxis.value) != kStays) {
                hear(kChange, "axis " + std::to_string(event.jaxis.axis) + " at " + std::to_string(event.jaxis.value));
            }
            break;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            button("SDL: " + text_of(SDL_GameControllerGetStringForButton(static_cast<SDL_GameControllerButton>(event.cbutton.button))),
                   event.type == SDL_CONTROLLERBUTTONDOWN);
            break;
        case SDL_CONTROLLERAXISMOTION:
            axis(event.caxis.which * 1000 + 500 + event.caxis.axis, event.caxis.value,
                 "SDL: " + text_of(SDL_GameControllerGetStringForAxis(static_cast<SDL_GameControllerAxis>(event.caxis.axis))));
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            if (!event.key.repeat) button("key " + text_of(SDL_GetScancodeName(event.key.keysym.scancode)), event.type == SDL_KEYDOWN);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP: button("button " + std::to_string(event.button.button) + " of the mouse", event.type == SDL_MOUSEBUTTONDOWN); break;
        case SDL_MOUSEWHEEL: hear(kChange, "the wheel of the mouse"); break;
        case SDL_MOUSEMOTION: {
            constexpr int kEach = 100;
            if (moves_++ % kEach == 0) say("the mouse moves");
            break;
        }
        case SDL_WINDOWEVENT:
            if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) say("the window has lost the focus");
            if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) say("the window has the focus");
            break;
        default: break;
    }
}

// --- The report ------------------------------------------------------------------------------------------------------

ControllerReport::ControllerReport() : lock_(SDL_CreateMutex()), begin_(Clock::now()) {}

ControllerReport::~ControllerReport() {
    if (listens_) SDL_DelEventWatch(watch, this);
    SDL_DestroyMutex(lock_);
}

void ControllerReport::listen() {
    SDL_version version;
    SDL_GetVersion(&version);
    const Device device = this_device();
    say(device.system + (device.name.empty() ? "" : ", " + device.name) + ", SDL " + std::to_string(version.major) + "." + std::to_string(version.minor) + "." +
        std::to_string(version.patch) + ", " + text_of(SDL_GetCurrentVideoDriver()));
    for (const char* const name : {"SteamAppId", "SteamGameId", "SteamVirtualGamepadInfo", "SDL_GAMECONTROLLER_IGNORE_DEVICES", "SDL_GAMECONTROLLERCONFIG"}) {
        if (!environment(name).empty()) say(std::string(name) + " is set");
    }
    SDL_AddEventWatch(watch, this);
    listens_ = true;
    describe();
}

void ControllerReport::describe() {
    say("Plugged in now:");
    for (int i = 0; i < SDL_NumJoysticks(); i++) say("  " + about_joystick(i));
    const std::unique_ptr<RawDevices> devices = raw_devices();
    if (!devices) return;
    for (const RawDevices::Place& place : devices->list(kValve)) {
        const std::string users = devices->users(place.path);
        say("  " + place.path + ": " + numbers(kValve, place.product) + ", part " + std::to_string(place.part) + (place.is_free ? "" : ", may not be opened") +
            (users.empty() ? "" : ", open in " + users));
    }
}

void ControllerReport::update() {
    {
        const Locked locked(lock_);
        if (!std::exchange(has_changed_, false)) return;
    }
    describe();
}

void ControllerReport::say(const std::string& line) {
    constexpr int kMost = 8000;
    const Locked locked(lock_);
    if (++lines_ > kMost) return;
    char time[24];
    std::snprintf(time, sizeof time, "%8.3f  ", Clock::now() - begin_);
    text_ += time + line + "\n";
}

void ControllerReport::hear(What what, const std::string& line) {
    say("  " + line);
    const Locked locked(lock_);
    was_pressed_ |= what == kPress;
}

bool ControllerReport::take_press() {
    const Locked locked(lock_);
    return std::exchange(was_pressed_, false);
}

std::string ControllerReport::text() const {
    const Locked locked(lock_);
    std::string text = text_;
    for (const auto& [number, count] : counts_) text += std::to_string(count) + " reports with the number " + std::to_string(number) + "\n";
    return text + "The mouse has moved " + std::to_string(moves_) + " times\n";
}

// Whether something that moves is far from where it was at the last line. It may tremble.
ControllerReport::Way ControllerReport::move(int64_t what, int value) {
    constexpr int kFar = 10000;
    const Locked locked(lock_);
    int& place = places_[what];
    if (std::abs(value - place) < kFar) return kStays;
    const bool leaves = std::abs(value) > std::abs(place);
    place = value;
    return leaves ? kLeaves : kReturns;
}

}  // namespace beyond
