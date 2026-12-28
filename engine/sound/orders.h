// What the game's thread and the sound thread tell each other. Neither ever waits for the other one.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include "sound/glide.h"

namespace beyond {

struct Sound;
class VorbisStream;

constexpr int kVoices = 128;  // at most so many sounds play at the same time

// One thing that the sound thread shall do.
struct SoundOrder {
    enum Kind {
        kStart,   // slot, serial, sound, stream, loops, frame, step, gain, side
        kStop,    // slot
        kPause,   // slot
        kResume,  // slot
        kMove,    // slot, serial, frame
        kStep,    // slot, step
        kGain,    // glide, gain, frames
        kDecode,  // sound, stream
    };
    Kind kind = kStop;
    int slot = 0;                    // the place of the voice, below kVoices
    uint32_t serial = 0;             // names a start or a jump in the reports, never 0
    Sound* sound = nullptr;
    VorbisStream* stream = nullptr;  // for a sound without samples. The sound thread gives it back by `taken`
    bool loops = false;
    int64_t frame = 0;               // where in the sound to begin
    uint64_t step = 0;               // how far a frame of the mixer goes in the sound, 2^32 for one frame
    Glide* glide = nullptr;          // one of the sound thread's
    float gain = 0;
    float side = 0;                  // of a start: from the left (-1) to the right (1)
    int64_t frames = 0;              // how long the way to the gain takes
};

// The orders on their way, in a ring. One thread puts them in, one takes them out.
class OrderQueue {
public:
    // False if it is full.
    bool push(const SoundOrder& order) {
        const uint32_t at = pushed_.load(std::memory_order_relaxed);
        if (at - popped_.load(std::memory_order_acquire) == kSize) return false;
        orders_[at % kSize] = order;
        pushed_.store(at + 1, std::memory_order_release);
        return true;
    }

    // False if it is empty.
    bool pop(SoundOrder& order) {
        const uint32_t at = popped_.load(std::memory_order_relaxed);
        if (at == pushed_.load(std::memory_order_acquire)) return false;
        order = orders_[at % kSize];
        popped_.store(at + 1, std::memory_order_release);
        return true;
    }

private:
    static constexpr uint32_t kSize = 512;
    std::array<SoundOrder, kSize> orders_;
    std::atomic<uint32_t> pushed_{0}, popped_{0};  // how many ever. The difference is right even after they start over
};

// What the sound thread says about a voice.
struct Report {
    std::atomic<uint32_t> begun{0};  // the start or jump that `frame` belongs to
    std::atomic<uint32_t> frame{0};  // where in the sound it is
    std::atomic<uint32_t> ended{0};  // the start or jump that has come to the sound's end
};

}  // namespace beyond
