#include "view/quality_choice.h"

#include <algorithm>
#include <iterator>

namespace beyond {

bool has_graphics_chip(std::string_view renderer) {
    constexpr std::string_view kWithout[] = {"Apple Software Renderer", "llvmpipe", "softpipe", "SwiftShader", "GDI Generic", "Microsoft Basic Render", "Software Rasterizer"};
    return std::none_of(std::begin(kWithout), std::end(kWithout), [&](std::string_view name) { return renderer.find(name) != renderer.npos; });
}

void QualityChoice::switch_on(const Found& found) {
    on_ = true;
    found_ = found;
    if (!has_chip_) found_.quality = std::min(found_.quality, Quality::kLight);  // it may be from a time when there was one
    known_ = found.scale > 0;
    looks_ = kLooks;
    count_ = pictures_ = late_ = 0;
    slow_ = kQualities;
    too_fine_ = 0;
    seconds_ = 0;
    before_ = {};
}

int QualityChoice::scale() const {
    const int plain = std::min(found_.scale, kPlainScale);
    if (is_full(found_.quality)) return on_ ? std::clamp(found_.fine, plain, found_.scale) : found_.scale;
    return found_.quality == Quality::kSmallest && found_.fine > 0 ? std::min(found_.fine, plain) : plain;
}

void QualityChoice::begin(int scale, int own) {
    const bool is_other_window = scale != found_.scale;
    if (!is_other_window && own == own_) return;
    own_ = own;
    const Quality chosen = static_cast<Quality>(own - 1);
    if (!on_) {
        found_ = {scale, own ? chosen : Quality::kFull};
        return;
    }
    if (is_other_window && known_ && seconds_ > 0) {
        turn(scale);
    } else {
        if (is_other_window) {
            // Until a picture has been measured this is a guess, rather too low than too high.
            const Quality guess = !is_careful_ && has_chip_ ? Quality::kLight : known_ ? found_.quality : Quality::kSmallest;
            switch_on({});
            found_ = {scale, guess};
        }
        looks_ = kLooks;
    }
    if (!own) return;
    known_ = true;
    if (found_.quality != chosen) change(chosen);
}

void QualityChoice::turn(int scale) {
    const Window present{found_, slow_, too_fine_, looks_};
    const int drawn = this->scale();
    count_ = pictures_ = late_ = 0;
    if (before_.found.scale == scale) {
        found_ = before_.found;
        slow_ = before_.slow;
        too_fine_ = before_.too_fine;
        looks_ = before_.looks;
    } else {
        found_ = {scale, found_.quality};
        slow_ = kQualities;
        too_fine_ = 0;
        looks_ = kLooks;
        found_.quality = static_cast<Quality>(find_quality(seconds_, drawn, false));
    }
    before_ = present;
    news_ = true;
}

void QualityChoice::change(Quality quality) {
    found_.quality = quality;
    found_.fine = too_fine_ = count_ = 0;
    looks_ = std::max(looks_, 1);  // nothing has been measured with it yet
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

// Something better than what was measured is only taken if it fits easily, because its time is an estimate.
static bool fits(double seconds, bool better, bool in_time) {
    return better ? seconds <= 0.8 * QualityChoice::kMost : seconds <= QualityChoice::kMost || in_time;
}

// The best one that there is time for, if a picture took that long with so many pixels in a row for one of the game.
int QualityChoice::find_quality(double seconds, int drawn, bool in_time) const {
    if (own_) return own_ - 1;
    const int measured = static_cast<int>(measured_), plain = std::min(found_.scale, kPlainScale);
    const double coarse = seconds * plain * plain / (drawn * drawn);
    const int end = has_chip_ ? kQualities : static_cast<int>(Quality::kLight) + 1;
    int best = 0;
    for (int quality = 1; quality < std::min(slow_, end); quality++) {
        if (fits(coarse * kCosts[quality] / kCosts[measured], quality > measured, in_time)) best = quality;
    }
    return best;
}

void QualityChoice::decide() {
    if (count_ == 0) return;
    // Anything else on this computer can only make a picture slower, so one of the faster ones counts.
    std::sort(times_, times_ + count_);
    seconds_ = times_[count_ / 4];
    const bool in_time = known_ && !is_late();
    count_ = pictures_ = late_ = 0;
    looks_ = std::max(looks_ - 1, 0);
    const int measured = static_cast<int>(measured_), drawn = scale(), plain = std::min(found_.scale, kPlainScale);
    const int least = measured == 0 ? kLeastSteps : plain, most = is_full(measured_) ? found_.scale : plain;
    if (seconds_ > kMost && !in_time) {
        if (drawn > least) too_fine_ = drawn;
        if (drawn == least || measured == 0) slow_ = std::min(slow_, measured);
    }
    news_ = news_ || !known_;
    known_ = true;
    // The time grows with the pixels, and not all of it.
    const auto finest = [&](double seconds, int fewest) {
        int fine = fewest;
        for (int scale = fewest + 1; scale <= most && (!too_fine_ || scale < too_fine_); scale++) {
            if (fits(seconds * scale * scale / (drawn * drawn), scale > drawn, in_time)) fine = scale;
        }
        return fine;
    };
    const int best = find_quality(seconds_, drawn, in_time);
    if (static_cast<Quality>(best) != found_.quality) {
        news_ = true;
        change(static_cast<Quality>(best));
        // Nothing is left below it, so it begins rather too coarse than too slow.
        if (best == 0) found_.fine = std::min(finest(seconds_ * kCosts[0] / kCosts[measured], kLeastSteps), plain);
        return;
    }
    if (best != measured) return;
    const int fine = finest(seconds_, least);
    if (fine == drawn) return;
    found_.fine = fine;
    news_ = true;
    looks_ = std::max(looks_, 1);  // at the other one
}

}  // namespace beyond
