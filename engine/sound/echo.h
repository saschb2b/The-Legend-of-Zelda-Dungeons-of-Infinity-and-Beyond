// What comes back from the walls of a large empty place: once, a moment later, softly, and dull, because stone keeps the high tones for itself. Only the sounds that
// were told to have one (Sound::echoes), and only where somebody has said how long it takes (Mixer::set_echo).
//
// It belongs to the sound thread, and never allocates memory.
#pragma once

namespace beyond {

class Echo {
public:
    static constexpr int kLatest = 15000;  // frames of the mixer, a third of a second
    static constexpr int kAtOnce = 1024;   // at most so many are sent with one call

    // These frames are heard now, and once more in `delay` frames, which are more than `hear` is told next.
    void send(const float* left, const float* right, int count, int delay, float gain);
    // Adds what comes back in the next frames to the sums, and lets the time of these pass.
    void hear(float* left, float* right, int count);
    bool is_silent() const { return lasts_ == 0; }

private:
    static constexpr int kKept = 1 << 14;  // a ring of all that is on its way
    static_assert(kLatest + kAtOnce < kKept, "nothing is sent beyond the ring");

    float kept_[kKept] = {};
    int at_ = 0;                  // the next frame in it
    int lasts_ = 0;               // so many are left until it is silent
    float once_ = 0, twice_ = 0;  // what two soft steps have made of the last frame
};

}  // namespace beyond
