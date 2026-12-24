#include "view/night.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr float kRound = 6.2831853f / 100000;  // one turn while the time counts to where it begins anew

float smooth(float from, float to, float x) {
    const float part = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return part * part * (3 - 2 * part);
}

// It flickers a few times behind the clouds, and just before the stroke it is dark once more.
float flicker(int wait) {
    struct Pulse {
        int from;  // so many steps before the stroke
        float strength;
    };
    constexpr Pulse kPulses[] = {{33, 0.35f}, {27, 0.20f}, {17, 0.60f}, {13, 0.40f}};
    constexpr float kFades = 3.2f;
    float light = 0;
    for (const Pulse& pulse : kPulses) {
        const int age = pulse.from - wait;
        if (wait >= 0 && age >= 0) light = std::max(light, pulse.strength * std::exp(static_cast<float>(-age) / kFades));
    }
    return light;
}

constexpr float kFades = 22;  // steps until nothing is left of a stroke

// So bright it still is after some steps. Halfway it flares up once more, much weaker.
float fading(float since) {
    constexpr float kAgain = 9;
    const float again = since < kAgain ? 0 : 0.17f * std::exp((since - kAgain) / -4);
    return (0.62f * std::exp(since / -5.5f) + again) * (1 - smooth(kFades * 0.7f, kFades, since));
}

}  // namespace

void Night::update(int wait, bool strikes, int passed) {
    if (strikes) {
        if (since_ != 0) strokes_++;
        since_ = 0;
        flash_ = glow_ = eye_ = 1;
        calm_ = 0;
        return;
    }
    if (since_ < 0) {
        glow_ = flicker(wait);
        return;
    }
    since_ = std::min(since_ + passed, 1000);
    const float since = static_cast<float>(since_);
    flash_ = fading(since);
    glow_ = std::max({0.85f * std::exp(since / -20) * (0.85f + 0.15f * std::cos(since * 0.7f)), 0.8f * flash_, flicker(wait)});
    // When the light is gone the eye still has it in it, and everything is darker than it was before.
    constexpr float kDarkest = 18;
    eye_ = 1 - 0.25f * smooth(3, kDarkest, since) * std::exp(std::max(since - kDarkest, 0.0f) / -20);
    calm_ = smooth(kFades, kFades + 40, since);
}

float Night::aside_of(int stroke) { return static_cast<float>(2 * chance(stroke, 1, 471) - 1); }

float Night::sky(float time) {
    return -0.70f + 1.30f * (0.62f * std::sin(time * 79 * kRound + 0.6f) + 0.38f * std::sin(time * 133 * kRound + 2.1f));
}

float Night::far(float time) {
    constexpr float kApart = 100000.0f / 60, kSwells = 36, kFalls = 130;  // pictures
    const float turn = std::floor(time / kApart), number = std::sin(turn * 12.9898f + 4.1f) * 437.5453f;
    // It is no clock.
    const float age = time - turn * kApart - (number - std::floor(number)) * (kApart - kSwells - kFalls);
    return smooth(0, kSwells, age) * (1 - smooth(kSwells, kSwells + kFalls, age));
}

float Night::brightness(float sky) { return smooth(-1.8f, 0.6f, sky); }

// Three waves of clouds that the wind takes along, one of them bent.
float Night::moon(float x, float y, float time, float sky) {
    const float cloud = std::sin(x * 0.0131f + time * 110 * kRound + 1.4f * std::sin(y * 0.0087f - time * 21 * kRound + 0.7f)) +
                        0.70f * std::sin(y * 0.0173f - x * 0.0071f - time * 102 * kRound + 2.0f) +
                        0.40f * std::sin(x * 0.0290f + y * 0.0210f + time * 192 * kRound);
    return smooth(-0.30f, 0.45f, cloud + sky);
}

}  // namespace beyond
