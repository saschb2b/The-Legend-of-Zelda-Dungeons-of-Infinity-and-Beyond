// The system's sound output. It calls the mixer from a thread of its own whenever it needs more samples.
//
// There may be no device, or it may go away while the program runs, for example when headphones are unplugged. The program goes
// on without it, and update() takes the next one that appears. In the background the device rests by itself.
#pragma once

#include <atomic>
#include <cstdint>
#if defined(__EMSCRIPTEN__)
#include <type_traits>
#endif

union SDL_Event;

namespace beyond {

class Mixer;

class SoundDevice {
public:
    SoundDevice() = default;
    SoundDevice(const SoundDevice&) = delete;
    SoundDevice& operator=(const SoundDevice&) = delete;
    ~SoundDevice() { close(); }

    // `mixer` needs these functions, and has to stay until close():
    //   set_device_rate(int)           called before each time that a device begins to play
    //   mix(float* or int16_t*, int)   fills so many frames of two samples, left and right. Called from the device's thread
    // False if there is no device now.
    template <typename Mixer>
    bool open(Mixer& mixer) {
        source_.mixer = &mixer;
        source_.set_rate = [](void* to, int rate) { static_cast<Mixer*>(to)->set_device_rate(rate); };
        source_.mix_floats = [](void* to, float* stereo, int frames) { static_cast<Mixer*>(to)->mix(stereo, frames); };
        source_.mix_shorts = [](void* to, int16_t* stereo, int frames) { static_cast<Mixer*>(to)->mix(stereo, frames); };
#if defined(__EMSCRIPTEN__)
        if constexpr (std::is_same_v<Mixer, beyond::Mixer>) {
            if (start_worklet()) {
                mixer.open_worklet();
                send_orders_ = [](void* to) { return static_cast<Mixer*>(to)->send_orders(); };
                return true;
            }
        }
#endif
        return start();
    }
    void close();

    // To be called in each turn of the program's loop. Gives whether a device plays. Without one the program has to let the
    // mixer's time pass itself.
    bool update();
    void pause(bool on);

    int rate() const { return rate_; }           // frames per second
    int block() const { return block_; }         // frames that the device takes at once
    bool uses_floats() const { return floats_; }

private:
    struct Source {
        void* mixer = nullptr;
        void (*set_rate)(void* mixer, int rate) = nullptr;
        void (*mix_floats)(void* mixer, float* stereo, int frames) = nullptr;
        void (*mix_shorts)(void* mixer, int16_t* stereo, int frames) = nullptr;
    };

    bool start();
    bool start_device();
    void close_device();
    static void fill(void* self, uint8_t* stream, int size);
    static int watch(void* self, SDL_Event* event);

#if defined(__EMSCRIPTEN__)
    bool start_worklet();
    bool (*send_orders_)(void*) = nullptr;
#endif
    Source source_;
    std::atomic<uint32_t> device_{0};        // SDL's number, 0 for none
    int rate_ = 0, block_ = 0;
    bool floats_ = false;
    bool started_ = false;                   // SDL's audio part
    bool paused_ = false;
    int tries_ = 0;                          // that are left to open a device after one was lost
    uint32_t next_try_ = 0;                  // SDL's time in milliseconds
    std::atomic<bool> background_{false};
    std::atomic<bool> lost_{false};          // the device is gone
    std::atomic<bool> appeared_{false};      // there is a new one
};

}  // namespace beyond
