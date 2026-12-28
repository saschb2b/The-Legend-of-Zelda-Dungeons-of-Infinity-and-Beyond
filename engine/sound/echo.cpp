#include "sound/echo.h"

#include <algorithm>

namespace beyond {

namespace {

constexpr float kDull = 0.16f;  // of the way to the next sample. Two such steps halve a tone of 1200 hertz, and leave an eighth of one of 4000
constexpr int kFading = 400;    // frames until nothing is left of the last sample

}  // namespace

void Echo::send(const float* left, const float* right, int count, int delay, float gain) {
    delay = std::clamp(delay, 0, kLatest);
    for (int i = 0; i < count; i++) kept_[(at_ + delay + i) % kKept] += (left[i] + right[i]) * 0.5f * gain;
    lasts_ = std::max(lasts_, delay + count + kFading);
}

void Echo::hear(float* left, float* right, int count) {
    if (lasts_ == 0) return;
    for (int i = 0; i < count; i++) {
        float& sample = kept_[at_];
        once_ += (sample - once_) * kDull;
        twice_ += (once_ - twice_) * kDull;
        sample = 0;
        at_ = (at_ + 1) % kKept;
        left[i] += twice_;
        right[i] += twice_;
    }
    lasts_ = std::max(lasts_ - count, 0);
    if (lasts_ == 0) once_ = twice_ = 0;
}

}  // namespace beyond
