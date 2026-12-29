// The sound thread's half of the mixer: takes the orders, adds up the voices, makes the frames for the device and reports
// where the voices are. It never waits and never allocates memory.
#pragma once

#include <atomic>
#include <cstdint>

#include "sound/echo.h"
#include "sound/orders.h"
#include "sound/rate_changer.h"
#include "sound/voice.h"

namespace beyond {

class SoundOutput {
public:
    static constexpr int kGroups = 16;

    explicit SoundOutput(int device_rate) { set_rate(device_rate); }
    void set_rate(int device_rate);  // only while nobody calls mix or advance

    // For the game's thread, at any time.
    OrderQueue orders;
    std::atomic<bool> asleep{false};  // silence, and time stands still
    std::atomic<int> echo_delay{0};   // in frames of the mixer. 0: nothing comes back from the walls
    std::atomic<float> echo_gain{0};
    const Report& report(int slot) const { return reports_[slot]; }
    uint32_t time() const { return passed_.load(std::memory_order_acquire); }  // in frames of the mixer, begins anew after 2^32
    // What the order kGain can change, besides Sound::heard_gain.
    Glide* voice_gain(int slot) { return &voices_[slot].volume; }
    Glide* voice_share(int slot) { return &voices_[slot].share; }
    Glide* group_gain(int group) { return &groups_[group]; }
    Glide* master_gain() { return &master_; }

    // For the sound thread: the next frames for the device, left and right in turns.
    void mix(float* stereo, int frames);
    void mix(int16_t* stereo, int frames);
    // In place of mix when nobody listens: lets the same happen without sound. Counts in frames of the mixer.
    void advance(int64_t frames);

private:
    friend class SoundLink;
    void take_orders(bool heard);
    void start(const SoundOrder& order);
    void end(Voice& voice);
    void make(float* stereo, int count, float goal);
    void add_voices(int count);
    bool add_twice(Voice& voice, int count, float gain, int delay);
    void decode(const SoundOrder& order);
    void decode_ahead(int64_t frames);
    void tell();

    static constexpr int kBlock = 256;  // at most so many frames are made at once, here and for the device
    static constexpr int kRoom = kBlock + 2 * RateChanger::kMostTaps + Voice::kBeyond;

    Voice voices_[kVoices];
    Report reports_[kVoices];
    Glide groups_[kGroups], master_;
    int64_t time_ = 0;
    std::atomic<uint32_t> passed_{0};

    // The sum of all voices at kMixRate. The first held_ frames are finished, behind them are the ends of some voices.
    float left_[kRoom] = {}, right_[kRoom] = {};
    int held_ = 0;
    Echo echo_;
    RateChanger changer_{kMixRate};
    int block_ = kBlock;                // for the device
    float awake_ = 1;                   // the last gain of all, 0 while asleep

    // Short sounds that shall be decoded, a list through Sound::next_to_decode.
    Sound* first_ = nullptr;
    Sound* last_ = nullptr;
    int64_t decoded_ = 0;               // frames of the first one that are done
};

}  // namespace beyond
