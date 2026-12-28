#include "system/steam_pads.h"

#include <SDL.h>

#include <algorithm>
#include <iterator>

#include "system/clock.h"
#include "system/steam_reports.h"

namespace beyond {

#if SDL_VERSION_ATLEAST(2, 24, 0)

namespace {

constexpr int kValve = 0x28de;
const char* const kName = "Steam Controller";
constexpr double kMoment = 1;  // seconds. So long a system may need until everything about a new device is in order
// Whether the system makes a gamepad of the older one, and whether it says only a moment after one has come who may open it.
#if defined(__linux__)
constexpr bool kSystemKnowsOlder = true, kRightsComeLater = true;
#else
constexpr bool kSystemKnowsOlder = false, kRightsComeLater = false;
#endif

bool is_pad(int product) { return product >= 0x1302 && product <= 0x1305; }
constexpr int kOlderReceiver = 0x1142;
bool is_older(int product) {
    constexpr int kProducts[] = {0x1101, 0x1102, 0x1105, 0x1106, kOlderReceiver, 0x1201, 0x1202};
    return std::find(std::begin(kProducts), std::end(kProducts), product) != std::end(kProducts);
}
// What is plugged in for controllers by radio. Up to four of them have a part of it each.
bool is_receiver(int product) { return product == 0x1304 || product == 0x1305; }
bool may_bring_one(const RawDevices::Place& place) {
    return is_pad(place.product) && !(is_receiver(place.product) && place.part >= 0 && (place.part < 2 || place.part > 5));
}

// Joysticks as SDL knows them.
int product_of(int device) { return SDL_JoystickGetDeviceVendor(device) == kValve ? SDL_JoystickGetDeviceProduct(device) : 0; }
bool is_by_driver(int device) { return SDL_JoystickGetDeviceGUID(device).data[14] == 'h'; }  // of SDL's own. Newer ones have one for these
// The numbers of Steam's gamepad. If Steam says which controller it stands for, SDL gives the numbers of that one, and only the GUID still has its own.
bool is_from_steam(int device) {
    const SDL_JoystickGUID guid = SDL_JoystickGetDeviceGUID(device);
    return (guid.data[4] | guid.data[5] << 8) == kValve && (guid.data[8] | guid.data[9] << 8) == 0x11ff;
}
bool is_as_good(int device) { return is_from_steam(device) || (is_pad(product_of(device)) && is_by_driver(device)); }
bool is_from_system(int device) { return is_pad(product_of(device)) && !is_by_driver(device) && !is_from_steam(device); }
bool is_of_older(int device) { return is_older(product_of(device)); }

// The buttons and axes of ours have SDL's numbers. SDL's own line for a virtual controller leaves the touch pad out, and an older SDL takes the line, and
// the name, of any other one with the same maker and product.
void tell_order(int device) {
    char guid[33] = "";
    SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(device), guid, sizeof guid);
    std::string line = std::string(guid) + "," + kName + ",";
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        line += std::string(SDL_GameControllerGetStringForButton(static_cast<SDL_GameControllerButton>(i))) + ":b" + std::to_string(i) + ",";
    }
    for (int i = 0; i < SDL_CONTROLLER_AXIS_MAX; i++) {
        line += std::string(SDL_GameControllerGetStringForAxis(static_cast<SDL_GameControllerAxis>(i))) + ":a" + std::to_string(i) + ",";
    }
    SDL_GameControllerAddMapping(line.c_str());
}

struct Locked {
    explicit Locked(SDL_mutex* of) : lock(of) { SDL_LockMutex(lock); }
    ~Locked() { SDL_UnlockMutex(lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    SDL_mutex* const lock;
};

}  // namespace

// Waits in a thread of its own for what the controller says. Another one tells it things, because by radio that may take longer than a picture, and
// nothing that is pressed meanwhile should come late.
class SteamPads::Reader {
public:
    struct State {
        bool is_open = false, is_over = false;  // the device
        bool is_there = false;                  // the controller
        int losses = 0;                         // how often it has gone. One that comes back types keys again
        SteamReport report;
        uint16_t low = 0, high = 0;             // how it has to shake
    };

    // Whether there is a controller behind it for `sure`, or only when it says something.
    Reader(RawDevices& devices, const std::string& path, bool sure)
        : devices_(devices), path_(path), is_sure_(sure), lock_(SDL_CreateMutex()), thread_(SDL_CreateThread(listen, "Steam Controller", this)) {
        if (!thread_) state_.is_over = true;
    }
    ~Reader() {
        leave();
        SDL_WaitThread(thread_, nullptr);
        SDL_DestroyMutex(lock_);
    }
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    bool is_there() {
        const Locked locked(lock_);
        return state_.is_there;
    }
    // As it is now. A press that is over already is still in it, once.
    State take() {
        const Locked locked(lock_);
        State state = state_;
        state.report.buttons |= tapped_;
        for (size_t i = 0; i < 2; i++) state.report.axes[4 + i] = std::max(state.report.axes[4 + i], pulled_[i]);
        forget();
        return state;
    }
    // Ends it, which takes a moment.
    void leave() {
        const Locked locked(lock_);
        leaves_ = true;
    }
    // Until something else is said.
    void shake(uint16_t low, uint16_t high) {
        const Locked locked(lock_);
        state_.low = low;
        state_.high = high;
    }

private:
    static int listen(void* self) {
        static_cast<Reader*>(self)->listen();
        return 0;
    }
    static int speak(void* self) {
        static_cast<Reader*>(self)->speak();
        return 0;
    }

    void listen() {
        device_ = devices_.open(path_);
        if (device_) opened();
        SDL_Thread* const other = device_ ? SDL_CreateThread(speak, "To the Steam Controller", this) : nullptr;
        uint8_t bytes[64];
        while (device_ && !leaves()) {
            const int count = device_->read(bytes, sizeof bytes, kWait);
            if (count < 0) break;
            if (count > 0) hear(read_steam_report(bytes, static_cast<size_t>(count)));
        }
        end(false);
        SDL_WaitThread(other, nullptr);
        device_.reset();
        end(true);
    }

    // At first there is no controller any more, and then the device is closed.
    void end(bool closed) {
        const Locked locked(lock_);
        leaves_ = true;
        state_.is_there = false;
        state_.is_over = closed;
    }

    bool leaves() {
        const Locked locked(lock_);
        return leaves_;
    }

    void opened() {
        const Locked locked(lock_);
        state_.is_open = true;
        state_.is_there = is_sure_;
        rest();
    }

    void hear(const SteamReport& report) {
        const Locked locked(lock_);
        if (report.what == SteamReport::kState) {
            tapped_ |= report.buttons & ~state_.report.buttons;
            for (size_t i = 0; i < 2; i++) pulled_[i] = std::max(pulled_[i], report.axes[4 + i]);
            state_.report = report;
        }
        if (report.what == SteamReport::kLost) rest(), state_.losses++;
        if (report.what != SteamReport::kOther) state_.is_there = report.what != SteamReport::kLost;
    }

    // As one is that nobody touches.
    void rest() {
        state_.report = {};
        state_.report.axes[4] = state_.report.axes[5] = kAtRest;
        forget();
    }

    void forget() {
        tapped_ = 0;
        pulled_ = {kAtRest, kAtRest};
    }

    // What it has to be told again and again.
    void speak() {
        double silent_until = 0, shakes_until = 0;
        int losses = 0;
        uint16_t told_low = 0, told_high = 0;
        for (; !leaves(); SDL_Delay(kWait)) {
            const State state = look();
            if (!state.is_there) continue;
            const double now = Clock::now();
            if (now >= silent_until || state.losses != losses) {
                device_->set(steam_silence());
                silent_until = now + kSilence;
                losses = state.losses;
            }
            const bool shakes = state.low > 0 || state.high > 0;
            if (state.low == told_low && state.high == told_high && !(shakes && now >= shakes_until)) continue;
            device_->write(steam_rumble(state.low, state.high));
            told_low = state.low;
            told_high = state.high;
            shakes_until = now + kShake;
        }
    }

    State look() {
        const Locked locked(lock_);
        return state_;
    }

    static constexpr int kWait = 10;                      // milliseconds, after which there may be something else to do
    static constexpr double kSilence = 3, kShake = 0.04;  // seconds, for which it obeys
    static constexpr int16_t kAtRest = -32768;            // a trigger

    RawDevices& devices_;
    const std::string path_;
    const bool is_sure_;

    std::unique_ptr<RawDevice> device_;  // only for the two threads

    SDL_mutex* const lock_;  // for everything that follows
    State state_;
    uint32_t tapped_ = 0;                                // since take()
    std::array<int16_t, 2> pulled_ = {kAtRest, kAtRest};  // how far, since then
    bool leaves_ = false;

    SDL_Thread* const thread_;  // the last one, because it needs all the others
};

SteamPads::SteamPads(std::unique_ptr<RawDevices> devices) : devices_(std::move(devices)), open_at_(Clock::now()) {}

SteamPads::~SteamPads() {
    for (Pad& pad : pads_) hide(pad);
}

bool SteamPads::is_touched() const {
    return std::any_of(pads_.begin(), pads_.end(), [](const Pad& pad) { return pad.is_touched; });
}

bool SteamPads::is_ours(int device) const {
    const SDL_JoystickID number = SDL_JoystickGetDeviceInstanceID(device);
    return std::any_of(pads_.begin(), pads_.end(), [number](const Pad& pad) { return pad.joystick && SDL_JoystickInstanceID(pad.joystick) == number; });
}

// Whether SDL has one of these already that is not from here.
bool SteamPads::has_gamepad(bool (*is_it)(int device)) const {
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (is_it(i) && SDL_IsGameController(i) && !is_ours(i)) return true;
    }
    return false;
}

bool SteamPads::is_of_system(int device) const { return is_from_system(device) && SDL_IsGameController(device) && !is_ours(device); }

// When a controller comes the system makes its gamepad first, then the device, and then it says who may open that. All of it takes a moment, but none
// of it has to happen to those that were there before the program.
void SteamPads::notice(double now) {
    int others = 0;
    for (int i = 0; i < SDL_NumJoysticks(); i++) others += is_of_system(i);
    if (others > others_ && has_looked_) came_at_ = now;
    others_ = others;
}

bool SteamPads::is_awaited(double now) const { return now < came_at_ + kMoment && shown_at_ < came_at_; }

bool SteamPads::is_waking() const {
    constexpr double kTyped = 0.25;  // seconds, so long after a button a key may still come of it
    const double now = Clock::now();
    return is_awaited(now) || now < shown_at_ + kTyped;
}

bool SteamPads::replaces(int device) {
    if (!is_of_system(device)) return false;
    const double now = Clock::now();
    notice(now);
    look(now);
    return is_awaited(now) || count(product_of(device), true) > 0;
}

// Who has it open may read on, whatever becomes of the rights.
bool SteamPads::is_free(const Pad& pad) { return !pad.is_refused && (pad.reader || pad.place.is_free); }

int SteamPads::count(int product, bool only_free) const {
    return static_cast<int>(std::count_if(pads_.begin(), pads_.end(), [&](const Pad& pad) {
        return pad.place.product == product && (is_free(pad) || !only_free);
    }));
}

// The gamepad that Linux makes of the older one is better than SDL's driver: it knows when the controller sleeps, and all of its buttons. That goes as
// soon as another program has the device open, and other systems have none.
void SteamPads::look_for_older(const std::vector<RawDevices::Place>& places) {
    const auto any = [&](const auto& what) { return std::any_of(places.begin(), places.end(), what); };
    const auto is_there = [](const RawDevices::Place& place) { return is_older(place.product); };
    const auto is_shut = [&](const RawDevices::Place& place) { return is_there(place) && place.product != kOlderReceiver && !place.is_free; };
    const auto needs_it = [&](const RawDevices::Place& place) {
        return is_there(place) && place.is_free && (!kSystemKnowsOlder || !devices_->users(place.path).empty());
    };
    const bool was_missing = older_is_missing_;
    older_is_missing_ = !older_is_known_ && any(is_there) && !has_gamepad(is_of_older) && !has_gamepad(is_from_steam);
    older_is_shut_ = older_is_missing_ && any(is_shut);
    // To find out who has it open takes longer than a picture. So this only happens when it has just come, or has lost its gamepad.
    if (!older_is_missing_ || was_missing || !any(needs_it)) return;
    SDL_SetHint("SDL_JOYSTICK_HIDAPI_STEAM", "1");
    older_is_known_ = true;
}

void SteamPads::look(double now) {
    const std::vector<RawDevices::Place> places = devices_->list(kValve);
    const auto is_gone = [&](const Pad& pad) {
        return !pad.reader && std::none_of(places.begin(), places.end(), [&](const RawDevices::Place& place) { return place.path == pad.place.path; });
    };
    pads_.erase(std::remove_if(pads_.begin(), pads_.end(), is_gone), pads_.end());
    for (const RawDevices::Place& place : places) {
        if (!may_bring_one(place)) continue;
        const auto known = std::find_if(pads_.begin(), pads_.end(), [&](const Pad& pad) { return pad.place.path == place.path; });
        if (known != pads_.end()) {
            known->place = place;
            continue;
        }
        pads_.emplace_back();
        pads_.back().place = place;
        if (has_looked_) came_at_ = now;
    }
    has_looked_ = true;
    look_for_older(places);
}

bool SteamPads::update() {
    constexpr double kPatience = 3;  // seconds, after which one that is locked stays so
    const double now = Clock::now();
    notice(now);
    const bool looks = devices_->changed() || (kRightsComeLater && is_awaited(now));  // others would need too long to look in every step
    if (looks) look(now);
    const bool is_needed = !pads_.empty() && !has_gamepad(is_as_good);
    bool is_shut = older_is_shut_;
    for (Pad& pad : pads_) {
        const int product = pad.place.product;
        if (pad.reader && !is_needed) pad.reader->leave();
        if (pad.reader) read(pad, now);
        // One without a receiver may be silent until somebody touches it. Of several parts only one has something to say, and nobody knows which.
        else if (is_needed && pad.place.is_free && now >= pad.free_at) {
            pad.reader = std::make_unique<Reader>(*devices_, pad.place.path, !is_receiver(product) && count(product, false) == 1);
            pad.opened_at = now;
        }
        // Of a receiver nobody knows whether there is a controller, unless the system has a gamepad of it.
        is_shut |= is_needed && count(product, true) == 0 && (!is_receiver(product) || has_gamepad(is_from_system));
    }
    if (!is_shut) open_at_ = now;
    locked_ = now >= open_at_ + kPatience;
    if (std::any_of(pads_.begin(), pads_.end(), [](const Pad& pad) { return pad.joystick; })) SDL_JoystickUpdate();
    return looks;
}

void SteamPads::read(Pad& pad, double now) {
    constexpr double kPause = 1, kLeaves = 0.5;
    if (!pad.joystick && pad.reader->is_there()) {
        // The system takes its own one back now that the device is open. If the game has that, this one comes to its place.
        if (now < pad.opened_at + kLeaves && has_gamepad(is_from_system)) return;
        show(pad);
        return;  // Nobody listens to it yet, and it may have woken up with a button that has to count.
    }
    const Reader::State state = pad.reader->take();
    if (pad.joystick) {
        for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) SDL_JoystickSetVirtualButton(pad.joystick, i, state.report.buttons >> i & 1);
        for (int i = 0; i < SDL_CONTROLLER_AXIS_MAX; i++) SDL_JoystickSetVirtualAxis(pad.joystick, i, state.report.axes[static_cast<size_t>(i)]);
    }
    pad.is_touched = state.is_there && state.report.is_touched;
    if (!state.is_there) hide(pad);
    if (state.is_open || state.is_over) pad.is_refused = !state.is_open;
    if (!state.is_over) return;
    pad.reader.reset();
    pad.free_at = now + kPause;
}

void SteamPads::show(Pad& pad) {
    SDL_VirtualJoystickDesc shape{};
    shape.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    shape.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    shape.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
    shape.naxes = SDL_CONTROLLER_AXIS_MAX;
    shape.vendor_id = kValve;
    shape.product_id = static_cast<Uint16>(pad.place.product);
    shape.name = kName;
    shape.userdata = pad.reader.get();
    shape.Rumble = [](void* reader, Uint16 low, Uint16 high) {
        static_cast<Reader*>(reader)->shake(low, high);
        return 0;
    };
    const int index = SDL_JoystickAttachVirtualEx(&shape);
    if (index < 0) return;
    tell_order(index);
    pad.joystick = SDL_JoystickOpen(index);
    shown_at_ = Clock::now();
}

void SteamPads::hide(Pad& pad) {
    if (!pad.joystick) return;
    const SDL_JoystickID number = SDL_JoystickInstanceID(pad.joystick);
    for (int i = SDL_NumJoysticks() - 1; i >= 0; i--) {
        if (SDL_JoystickGetDeviceInstanceID(i) == number) SDL_JoystickDetachVirtual(i);
    }
    SDL_JoystickClose(pad.joystick);
    pad.joystick = nullptr;
}

#else

// An older SDL has no virtual controllers.
class SteamPads::Reader {};
SteamPads::SteamPads(std::unique_ptr<RawDevices>) {}
SteamPads::~SteamPads() = default;
bool SteamPads::update() { return false; }
bool SteamPads::is_of_system(int) const { return false; }
bool SteamPads::replaces(int) { return false; }
bool SteamPads::is_touched() const { return false; }
bool SteamPads::is_waking() const { return false; }

#endif

}  // namespace beyond
