// A gain on its way to another value, in a straight line.
#pragma once

#include <cstdint>

namespace beyond {

// Times count in frames of the mixer. Each of the two threads has its own copies and its own time, a few milliseconds
// apart: the game's thread to answer questions at once, the sound thread for what is heard.
struct Glide {
    float from = 1, to = 1;
    int64_t start = 0, frames = 0;

    float at(int64_t time) const {
        if (time >= start + frames) return to;
        return from + (to - from) * float(double(time - start) / double(frames));
    }

    // Moves on to `target` from wherever it is at `now`. With 0 frames it is there at once.
    void go(float target, int64_t duration, int64_t now) { *this = {at(now), target, now, duration}; }
};

}  // namespace beyond
