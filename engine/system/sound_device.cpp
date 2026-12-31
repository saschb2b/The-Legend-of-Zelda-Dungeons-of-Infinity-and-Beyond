#include "system/sound_device.h"

#include <SDL.h>
#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

#include "core/log.h"

namespace beyond {

namespace {

#if defined(__EMSCRIPTEN__)
EM_JS(int, worklet_rate, (), { return Module["sound"] ? Module["sound"].rate : 0; });
EM_JS(void, pause_worklet, (int on), { Module["sound"].pause(!!on); });
EM_JS(void, close_worklet, (), { Module["sound"].close(); });

constexpr int kBlocksPerSecond = 25;  // the browser only asks between two pictures, so it needs more at once
#elif defined(__SWITCH__) || defined(__WIIU__)
// SDL's driver there has two buffers and waits until the new one plays, so about one block is left to mix the next.
// Blocks of 512 frames can be too short for that, and the sound crackles.
constexpr int kBlocksPerSecond = 50;
#else
constexpr int kBlocksPerSecond = 100;
#endif

}  // namespace

#if defined(__EMSCRIPTEN__)
bool SoundDevice::start_worklet() {
    rate_ = worklet_rate();
    if (!rate_) return false;
    block_ = 128;
    floats_ = true;
    pause_worklet(paused_);
    return true;
}
#endif

bool SoundDevice::start() {
    SDL_SetHint("SDL_AUDIO_DEVICE_STREAM_ROLE", "game");
    SDL_SetHint("SDL_AUDIO_CATEGORY", "ambient");  // on iOS the switch that mutes a phone goes for the game, and the music of another app goes on
    started_ = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;
    if (!started_) {
        log_line("no sound: %s", SDL_GetError());
        return false;
    }
    SDL_AddEventWatch(watch, this);
    if (start_device()) return true;
    log_line("no sound: %s", SDL_GetError());
    return false;
}

void SoundDevice::close() {
#if defined(__EMSCRIPTEN__)
    if (send_orders_) {
        close_worklet();
        send_orders_ = nullptr;
        return;
    }
#endif
    if (!started_) return;
    SDL_DelEventWatch(watch, this);
    close_device();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    started_ = false;
}

bool SoundDevice::start_device() {
    appeared_ = lost_ = false;
    SDL_AudioSpec wanted{}, given{};
    wanted.freq = 48000;
#if SDL_VERSION_ATLEAST(2, 24, 0)
    char* name = nullptr;
    SDL_AudioSpec usual{};
    if (SDL_GetDefaultAudioInfo(&name, &usual, 0) == 0 && usual.freq > 0) wanted.freq = usual.freq;
    SDL_free(name);
#endif
#if defined(__WIIU__) || defined(__vita__)
    wanted.format = AUDIO_S16SYS;  // Signed stereo in native byte order on both AX and Vita.
#else
    wanted.format = AUDIO_F32SYS;
#endif
    wanted.channels = 2;
    // Always a power of 2. For another number that it may change, SDL 2.32 makes its buffer too small and writes behind it.
    wanted.samples = 256;
    while (wanted.samples * kBlocksPerSecond < wanted.freq * 4 / 5) wanted.samples = static_cast<Uint16>(wanted.samples * 2);
    wanted.callback = fill;
    wanted.userdata = this;
    const int free_choice = SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_SAMPLES_CHANGE;
    device_ = SDL_OpenAudioDevice(nullptr, 0, &wanted, &given, free_choice | SDL_AUDIO_ALLOW_FORMAT_CHANGE);
    if (device_ != 0 && given.format != AUDIO_F32SYS && given.format != AUDIO_S16SYS) {
        SDL_CloseAudioDevice(device_);  // SDL has to convert for this one
        wanted.format = AUDIO_S16SYS;
        device_ = SDL_OpenAudioDevice(nullptr, 0, &wanted, &given, free_choice);
    }
    if (device_ == 0) return false;
    rate_ = given.freq;
    block_ = given.samples;
    floats_ = given.format == AUDIO_F32SYS;
    source_.set_rate(source_.mixer, rate_);
    SDL_PauseAudioDevice(device_, paused_ || background_);
    return true;
}

void SoundDevice::close_device() {
    if (device_ != 0) SDL_CloseAudioDevice(device_);
    device_ = 0;
}

bool SoundDevice::update() {
#if defined(__EMSCRIPTEN__)
    if (send_orders_) {
        if (send_orders_(source_.mixer)) return true;  // even when suspended the worklet owns the clock
        send_orders_ = nullptr;
        return start();
    }
#endif
    if (!started_) return false;
    if (device_ != 0 && (lost_ || SDL_GetAudioDeviceStatus(device_) == SDL_AUDIO_STOPPED)) {
        log_line("the sound device is gone");
        close_device();
        tries_ = 5;
        next_try_ = SDL_GetTicks();
    }
    if (device_ == 0 && (appeared_ || (tries_ > 0 && SDL_TICKS_PASSED(SDL_GetTicks(), next_try_)))) {
        tries_--;
        next_try_ = SDL_GetTicks() + 2000;
        if (start_device()) log_line("sound is back");
    }
    return device_ != 0 && !paused_ && !background_;
}

void SoundDevice::pause(bool on) {
    paused_ = on;
#if defined(__EMSCRIPTEN__)
    if (send_orders_) return pause_worklet(on);
#endif
    if (device_ != 0) SDL_PauseAudioDevice(device_, paused_ || background_);
}

void SoundDevice::fill(void* self, uint8_t* stream, int size) {
    const SoundDevice& device = *static_cast<SoundDevice*>(self);
    const Source& source = device.source_;
    if (device.floats_) source.mix_floats(source.mixer, reinterpret_cast<float*>(stream), size / (2 * static_cast<int>(sizeof(float))));
    else source.mix_shorts(source.mixer, reinterpret_cast<int16_t*>(stream), size / (2 * static_cast<int>(sizeof(int16_t))));
}

// SDL calls this right when something happens, perhaps from another thread. In the browser and on phones the program itself does
// not run any more when it goes to the background, so this cannot wait for update().
int SoundDevice::watch(void* self, SDL_Event* event) {
    SoundDevice& device = *static_cast<SoundDevice*>(self);
    // update() must not say that nothing plays while the device still does. So the order depends on the direction.
    const auto rest = [&](bool on) {
        if (!on) device.background_ = false;
        if (device.device_ != 0) SDL_PauseAudioDevice(device.device_, device.paused_ || on);
        if (on) device.background_ = true;
    };
    switch (event->type) {
        case SDL_AUDIODEVICEADDED:
            if (!event->adevice.iscapture) device.appeared_ = true;
            break;
        case SDL_AUDIODEVICEREMOVED:
            if (!event->adevice.iscapture && event->adevice.which == device.device_) device.lost_ = true;
            break;
        case SDL_APP_WILLENTERBACKGROUND: rest(true); break;
        case SDL_APP_DIDENTERFOREGROUND: rest(false); break;
        case SDL_WINDOWEVENT:
            if (event->window.event == SDL_WINDOWEVENT_MINIMIZED || event->window.event == SDL_WINDOWEVENT_HIDDEN) rest(true);
            if (event->window.event == SDL_WINDOWEVENT_RESTORED || event->window.event == SDL_WINDOWEVENT_SHOWN) rest(false);
            break;
        default: break;
    }
    return 0;
}

}  // namespace beyond
