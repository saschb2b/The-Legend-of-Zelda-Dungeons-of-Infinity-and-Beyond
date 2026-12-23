#include "sound/samples.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void unpack(const int16_t* __restrict from, int count, float unit, float* __restrict to) {
    for (int i = 0; i < count; i++) to[i] = float(from[i]) * unit;
}

void pack(const float* __restrict from, int count, float full, int16_t* __restrict to) {
    for (int i = 0; i < count; i++) {
        const float sample = std::max(0.0f, std::min(65535.0f, from[i] * full + 32768.5f));  // so that int() rounds down
        to[i] = int16_t(int(sample) - 32768);
    }
}

void add(const float* __restrict from, int count, float gain, float slope, float* __restrict sum) {
    if (slope == 0) {
        for (int i = 0; i < count; i++) sum[i] += from[i] * gain;
    } else {
        for (int i = 0; i < count; i++) sum[i] += from[i] * (gain + slope * float(i));
    }
}

void ease(float value, float* sum) {
    if (value == 0) return;
    for (int i = 0; i < kEase; i++) sum[i] += value * (float(kEase - i) * (1.0f / kEase));
}

void interpolate(const float* __restrict from, uint32_t fraction, uint64_t step, int count, float* __restrict to) {
    uint64_t place = fraction;
    for (int i = 0; i < count; i++, place += step) {
        const float* s = from + (place >> 32);
        const float x = float(uint32_t(place)) * (1.0f / 4294967296.0f);
        // Catmull and Rom's curve: it goes through s[1] and s[2], with the slopes that their neighbours give them.
        const float a = 3 * (s[1] - s[2]) + s[3] - s[0];
        const float b = 2 * s[0] - 5 * s[1] + 4 * s[2] - s[3];
        const float c = s[2] - s[0];
        to[i] = s[1] + 0.5f * x * (c + x * (b + x * a));
    }
}

void limit(float* samples, int count, float gain, float slope) {
    for (int i = 0; i < count; i++) {
        const float sample = samples[i] * (gain + slope * float(i));
        const float size = std::fabs(sample);
        const float over = std::max(size - kLoud, 0.0f);
        const float bent = std::min(size, kLoud) + over / (1 + over * (1 / (1 - kLoud)));
        samples[i] = std::copysign(bent, sample);
    }
}

}  // namespace beyond
