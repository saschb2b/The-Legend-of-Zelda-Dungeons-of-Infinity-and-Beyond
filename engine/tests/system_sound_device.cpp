// Tries the sound output with SDL's driver "dummy", which takes samples at the right speed and plays nothing.
//
// On Linux this program also stands between the engine and SDL and pretends to have other devices: one that only takes 16 bit
// numbers at another rate, one with a format that SDL has to convert, or none.
#define SDL_MAIN_HANDLED  // a plain main(), also on Windows
#include <SDL.h>

#include <atomic>

#include "system/sound_device.h"
#include "tests/system_checks.h"
#include "tests/system_events.h"

using namespace beyond;

namespace {

// Notes what the device does to it.
struct Listener {
    std::atomic<int> rate{0}, rates{0}, floats{0}, shorts{0}, block{0};
    std::atomic<bool> inside{false}, disturbed{false};

    void set_device_rate(int new_rate) {
        if (inside) disturbed = true;
        rate = new_rate;
        rates++;
    }
    void mix(float* stereo, int frames) { take(stereo, frames, floats); }
    void mix(int16_t* stereo, int frames) { take(stereo, frames, shorts); }
    int heard() const { return floats + shorts; }

private:
    template <typename Sample>
    void take(Sample* stereo, int frames, std::atomic<int>& count) {
        inside = true;
        for (int i = 0; i < 2 * frames; i++) stereo[i] = static_cast<Sample>(i);  // the sanitizers see if this is too much
        block = frames;
        count += frames;
        inside = false;
    }
};

double seconds() { return SDL_GetTicks() / 1000.0; }

// The PC may be busy, so nothing here depends on how long something takes.
template <typename Condition>
bool comes_true(Condition condition, double limit = 10) {
    for (const double end = seconds() + limit; seconds() < end; SDL_Delay(5)) {
        if (condition()) return true;
    }
    return false;
}

bool hears_more(const Listener& listener) {
    const int before = listener.heard();
    return comes_true([&] { return listener.heard() > before; });
}

bool stays_silent(const Listener& listener) {
    const int before = listener.heard();
    SDL_Delay(100);
    return listener.heard() == before;
}

void send_window(SDL_WindowEventID what) {
    SDL_Event event = make_event(SDL_WINDOWEVENT);
    event.window.event = static_cast<Uint8>(what);
    SDL_PushEvent(&event);
}

void send_device(Uint32 type, SDL_AudioDeviceID which) {
    SDL_Event event = make_event(type);
    event.adevice.which = which;
    SDL_PushEvent(&event);
}

// ---------------------------------------------------------------------------------------------------------------------

void check_usual() {
    Listener listener;
    SoundDevice device;
    check(!device.update(), "nothing plays before the beginning");
    check(device.open(listener), "open");
    check(device.uses_floats() && device.rate() >= 44100 && listener.rate == device.rate() && listener.rates == 1, "rate and format");
    const double length = static_cast<double>(device.block()) / device.rate();
    check(length > 0.007 && length < 0.015, "a block takes " + std::to_string(length * 1000) + " ms");
    check(device.update() && hears_more(listener) && listener.shorts == 0, "it asks for samples");
    check(listener.block == device.block(), "a whole block at once");
    const double begin = seconds();
    const int before = listener.heard();
    SDL_Delay(500);
    check(listener.heard() - before < static_cast<int>((seconds() - begin) * device.rate()) + 4 * device.block(), "not faster than in real time");

    device.pause(true);
    check(!device.update() && stays_silent(listener), "pause");
    device.pause(false);
    check(device.update() && hears_more(listener), "and on");

    for (const auto [leave, come] : {std::pair(SDL_WINDOWEVENT_MINIMIZED, SDL_WINDOWEVENT_RESTORED), {SDL_WINDOWEVENT_HIDDEN, SDL_WINDOWEVENT_SHOWN}}) {
        send_window(leave);
        check(!device.update() && stays_silent(listener), "it rests in the background");
        send_window(come);
        check(device.update() && hears_more(listener), "and goes on afterwards");
    }
    device.pause(true);
    send_window(SDL_WINDOWEVENT_MINIMIZED);
    send_window(SDL_WINDOWEVENT_RESTORED);
    check(!device.update() && stays_silent(listener), "but not if the program paused it");
    device.pause(false);

    device.close();
    check(!device.update() && stays_silent(listener), "closed");
    check(device.open(listener) && listener.rates == 2 && hears_more(listener), "opened again");
    check(!listener.disturbed, "the rate only changes while nothing plays");
}

#if defined(__linux__)

struct Pretended {
    bool there = true;
    SDL_AudioFormat format = 0;  // 0 for whatever is wanted
    int rate = 0, block = 0;
    SDL_AudioDeviceID last = 0;
    int calls = 0;
} pretended;

void check_other_devices() {
    pretended.format = AUDIO_S16SYS;
    pretended.rate = 44100;
    pretended.block = 1024;
    {
        Listener listener;
        SoundDevice device;
        check(device.open(listener) && !device.uses_floats() && device.rate() == 44100 && listener.rate == 44100, "a device with 16 bits at 44100 Hz");
        check(device.block() == 1024 && hears_more(listener) && listener.floats == 0, "gets 16 bit numbers");
    }
    pretended.format = AUDIO_S32SYS;
    {
        Listener listener;
        SoundDevice device;
        check(device.open(listener) && !device.uses_floats() && hears_more(listener), "SDL converts for a device with 32 bits");
    }
    pretended = {};
}

void check_losses() {
    Listener listener;
    SoundDevice device;
    check(device.open(listener) && hears_more(listener), "open");
    const SDL_AudioDeviceID first = pretended.last;
    send_device(SDL_AUDIODEVICEREMOVED, first + 1);
    check(device.update() && listener.rates == 1, "another device is gone");
    send_device(SDL_AUDIODEVICEREMOVED, first);
    check(device.update() && listener.rates == 2 && hears_more(listener), "the device is gone, and the next one plays at once");

    pretended.there = false;
    send_device(SDL_AUDIODEVICEREMOVED, pretended.last);
    check(!device.update() && !device.update() && stays_silent(listener), "no other device is there");
    const int calls = pretended.calls;
    pretended.there = true;
    check(!device.update() && pretended.calls == calls, "it does not ask in every step");
    send_device(SDL_AUDIODEVICEADDED, 0);
    check(device.update() && hears_more(listener), "a new device is taken right away");

    pretended.there = false;
    send_device(SDL_AUDIODEVICEREMOVED, pretended.last);
    check(!device.update(), "gone again");
    pretended.there = true;
    check(comes_true([&] { return device.update(); }) && hears_more(listener), "it is also found if nobody says that it is there");
    check(!listener.disturbed, "the rate only changes while nothing plays");
}

void check_begin_without() {
    pretended.there = false;
    Listener listener;
    SoundDevice device;
    check(!device.open(listener) && !device.update(), "no device at the beginning");
    pretended.there = true;
    send_device(SDL_AUDIODEVICEADDED, 0);
    check(device.update() && hears_more(listener), "one that comes later is taken");
}

#endif

void check_no_driver() {
    SDL_setenv("SDL_AUDIODRIVER", "nothing", 1);
    Listener listener;
    SoundDevice device;
    check(!device.open(listener) && !device.update() && listener.rates == 0, "SDL has no sound at all");
    device.pause(true);
    device.pause(false);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
}

}  // namespace

#if defined(__linux__)

// The engine calls this one instead of SDL's.
extern "C" SDL_AudioDeviceID SDL_OpenAudioDevice(const char* device, int is_capture, const SDL_AudioSpec* desired, SDL_AudioSpec* obtained,
                                                 int allowed_changes) {
    pretended.calls++;
    if (!pretended.there) {
        SDL_SetError("there is no device");
        return 0;
    }
    SDL_AudioSpec changed = *desired;
    if (pretended.format != 0 && (allowed_changes & SDL_AUDIO_ALLOW_FORMAT_CHANGE)) changed.format = pretended.format;
    if (pretended.rate != 0) changed.freq = pretended.rate;
    if (pretended.block != 0) changed.samples = static_cast<Uint16>(pretended.block);
    // SDL's own function with the same name.
    static void* const sdl = SDL_LoadObject("libSDL2-2.0.so.0");
    static const auto real = reinterpret_cast<decltype(&SDL_OpenAudioDevice)>(SDL_LoadFunction(sdl, "SDL_OpenAudioDevice"));
    return pretended.last = real(device, is_capture, &changed, obtained, allowed_changes);
}

#endif

int main(int, char**) {
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_InitSubSystem(SDL_INIT_EVENTS);
    check_usual();
#if defined(__linux__)
    check_other_devices();
    check_losses();
    check_begin_without();
#endif
    check_no_driver();
    SDL_Quit();
    return result();
}
