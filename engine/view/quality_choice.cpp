#include "view/quality_choice.h"

#include <algorithm>

namespace beyond {

void QualityChoice::switch_on(const Found& found) {
    on_ = true;
    found_ = found;
    known_ = found.scale > 0;
    looks_ = kLooks;
    count_ = pictures_ = late_ = 0;
    slow_ = kQualities;
}

void QualityChoice::begin(int scale) {
    if (!on_ || scale == found_.scale) return;
    // Until a picture has been measured this is a guess, rather too low than too high.
    switch_on({});
    found_ = {scale, Quality::kLight};
}

bool QualityChoice::take_news(Found& found) {
    found = found_;
    const bool news = news_;
    news_ = false;
    return news;
}

void QualityChoice::add(Quality quality, double seconds) {
    if (!on_) return;
    if (quality != measured_) count_ = 0;
    measured_ = quality;
    times_[count_++] = seconds;
    if (count_ == kSamples) decide();
}

void QualityChoice::pass(double seconds) {
    constexpr int kStretch = 600;
    pictures_++;
    late_ += seconds > kLate;
    if (looks_ > 0 || pictures_ < kStretch) return;
    looks_ = is_late() ? 1 : 0;
    pictures_ = late_ = 0;
}

void QualityChoice::decide() {
    if (count_ == 0) return;
    // Anything else on this computer can only make a picture slower, so one of the faster ones counts.
    std::sort(times_, times_ + count_);
    seconds_ = times_[count_ / 4];
    const bool in_time = known_ && !is_late();
    count_ = pictures_ = late_ = 0;
    looks_ = std::max(looks_ - 1, 0);
    const int measured = static_cast<int>(measured_);
    if (seconds_ > kMost && !in_time) slow_ = std::min(slow_, measured);
    int best = 0;
    for (int quality = 1; quality < kQualities; quality++) {
        // A better one than this is only taken if it fits easily, because its time is an estimate.
        const double estimate = seconds_ * kCosts[quality] / kCosts[measured];
        const bool fits = quality > measured ? estimate <= 0.8 * kMost : estimate <= kMost || in_time;
        if (quality < slow_ && fits) best = quality;
    }
    if (!known_ || best != static_cast<int>(found_.quality)) {
        news_ = true;
        looks_ = std::max(looks_, 1);  // at the other one
    }
    known_ = true;
    found_.quality = static_cast<Quality>(best);
}

}  // namespace beyond
