#include "sound/rate_changer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

namespace beyond {

namespace {

// Four floats in one vector, which GCC and Clang have for every processor.
typedef float Four __attribute__((vector_size(16)));

constexpr double kPi = 3.14159265358979323846;

// The Bessel function I0, which Kaiser's window is made of.
double bessel(double x) {
    double sum = 1, term = 1;
    for (int k = 1; k < 20; k++) {
        term *= (x / 2 / k) * (x / 2 / k);
        sum += term;
    }
    return sum;
}

}  // namespace

// The weights are a sinc function, the ideal filter, faded out to both sides by a window.
RateChanger::RateChanger(int rate) {
    const int common = std::gcd(rate, kMixRate);
    up_ = rate / common;
    down_ = kMixRate / common;
    if (up_ == down_) return;

    // For a slower device the filter must also remove what is too high for it, which takes a longer one.
    const double cut = std::min(1.0, double(rate) / kMixRate);
    constexpr double kWindow = 5;
    taps_ = 4 * int(std::ceil(4 / cut));
    filter_.resize(size_t(up_) * size_t(taps_));
    for (int place = 0; place < up_; place++) {
        double weights[kMostTaps], sum = 0;
        for (int i = 0; i < taps_; i++) {
            const double x = i - lead() - double(place) / up_;
            const double side = x / (taps_ / 2);
            const double window = side * side < 1 ? bessel(kWindow * std::sqrt(1 - side * side)) : 0;
            const double sinc = x == 0 ? 1 : std::sin(kPi * cut * x) / (kPi * cut * x);
            weights[i] = sinc * window;
            sum += weights[i];
        }
        for (int i = 0; i < taps_; i++) filter_[size_t(place * taps_ + i)] = float(weights[i] / sum);
    }
}

int RateChanger::run(const float* left, const float* right, int count, float* stereo) {
    if (taps_ == 1) {
        for (int i = 0; i < count; i++) {
            stereo[2 * i] = left[i];
            stereo[2 * i + 1] = right[i];
        }
        return count;
    }
    int used = 0;
    for (int i = 0; i < count; i++) {
        const float* weights = &filter_[size_t(place_) * size_t(taps_)];
        Four left_sum = {}, right_sum = {};
        for (int tap = 0; tap < taps_; tap += 4) {
            Four weight, from_left, from_right;
            memcpy(&weight, weights + tap, sizeof weight);
            memcpy(&from_left, left + used + tap, sizeof from_left);
            memcpy(&from_right, right + used + tap, sizeof from_right);
            left_sum += weight * from_left;
            right_sum += weight * from_right;
        }
        stereo[2 * i] = (left_sum[0] + left_sum[2]) + (left_sum[1] + left_sum[3]);
        stereo[2 * i + 1] = (right_sum[0] + right_sum[2]) + (right_sum[1] + right_sum[3]);
        for (place_ += down_; place_ >= up_; place_ -= up_) used++;
    }
    return used;
}

}  // namespace beyond
