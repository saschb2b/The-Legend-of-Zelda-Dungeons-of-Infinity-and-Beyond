// Changes the finished sum of all voices from the rate of the game's files to the rate of the sound device.
//
// All of the game's files have the same rate, so the mixer adds them up without calculating anything between their samples,
// and only the sum goes through a good filter. From 44100 to 48000 frames a second tones up to 18 kHz keep their loudness.
// What the change adds to a tone of 16 kHz stays 65 dB below it, to one of 18 kHz 42 dB. Linear interpolation, which would
// cost almost as much for every single voice, makes the tone of 16 kHz 4 dB quieter and adds something only 14 dB below it.
#pragma once

#include <cstdint>
#include <vector>

namespace beyond {

constexpr int kMixRate = 44100;  // frames a second in the mixer

class RateChanger {
public:
    static constexpr int kLowest = 8000, kHighest = 384000;  // rates it can make
    static constexpr int kMostTaps = 92;                     // see taps_

    explicit RateChanger(int rate);

    // So many frames of silence belong before the first frame of the sum, for the filter looks to both sides.
    int lead() const { return (taps_ - 1) / 2; }
    // How many frames of the sum it takes to make the next `count` frames, 1 or more.
    int needs(int count) const { return int((place_ + int64_t(count - 1) * down_) / up_) + taps_; }
    // Makes them, left and right in turns. Returns how many frames of the sum are done with, the others are needed again.
    int run(const float* left, const float* right, int count, float* stereo);

private:
    int up_ = 1, down_ = 1;      // the rates' ratio, device to mixer
    int taps_ = 1;               // how many frames of the sum make one for the device, 1 if the rates are equal
    int place_ = 0;              // of the next frame, behind the first one of the sum, in parts of 1 / up_
    std::vector<float> filter_;  // taps_ weights for each of the up_ places between two frames
};

}  // namespace beyond
