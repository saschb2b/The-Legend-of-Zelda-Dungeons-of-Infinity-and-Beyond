#include "view/wind.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

float smooth(float from, float to, float x) {
    const float part = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// How long ago what is at this place now has left the east.
float passed_at(float x, float y, float time) { return time - (x * Wind::kAcross + y * Wind::kDown) / Wind::kPace; }

// One of the waves that the gusts are made of: a gust comes quickly and goes slowly, and leaves calm behind it. `turn` counts them.
float wave(float turn) {
    turn -= std::floor(turn);
    return smooth(0, 0.15f, turn) * (1 - smooth(0.22f, 0.55f, turn));
}

}  // namespace

float Wind::gust(float x, float y, float time) {
    const float passed = passed_at(x, y, time) + 9 * std::sin(x * 0.006f + y * 0.021f + time * 0.00402124f);  // no gust comes as a straight line
    // Two kinds of gusts, and about twice a minute a squall that lifts them. The view's time begins anew after 100000 steps, in which each
    // of them comes a whole number of times.
    return std::min(0.58f * wave(passed / 400) + 0.34f * wave(passed / 278.55f + 0.37f) + 0.22f * wave(passed / 1612.9f + 0.74f), 1.0f);
}

float Wind::downpour(float x, float y, float time) {
    const float curtain = 0.80f + 0.20f * std::sin(passed_at(x, y, time) * 0.13f + 1.6f * std::sin(x * 0.011f + y * 0.027f));
    return (0.30f + 0.70f * gust(x, y, time)) * curtain;
}

}  // namespace beyond
