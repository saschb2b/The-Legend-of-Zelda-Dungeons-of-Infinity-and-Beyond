#include "view/quality_choice.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace beyond {

bool has_graphics_chip(std::string_view renderer) {
    constexpr std::string_view kWithout[] = {"Apple Software Renderer", "llvmpipe", "softpipe", "SwiftShader", "GDI Generic", "Microsoft Basic Render", "Software Rasterizer"};
    return std::none_of(std::begin(kWithout), std::end(kWithout), [&](std::string_view name) { return renderer.find(name) != renderer.npos; });
}

// What a picture asks for with so many pixels in a row for one of the game, in relation to each other. Not all of it grows with them (docs/VIEW.md).
static double work_of(int scale) { return 1.4 + scale * scale; }

// One step less than this
static QualityChoice::Found below(const QualityChoice::Found& found) {
    const int plain = std::min(found.scale, QualityChoice::kPlainScale), fine = found.fine > 0 ? found.fine : plain;
    if (is_full(found.quality) && fine > plain) return {found.scale, found.quality};
    if (found.quality > Quality::kSmallest) return {found.scale, static_cast<Quality>(static_cast<int>(found.quality) - 1)};
    return {found.scale, found.quality, std::max(fine - 1, kCoarseSteps)};
}

void QualityChoice::switch_on(const Found& found) {
    on_ = looks_ = true;
    found_ = found;
    found_.rests = std::max(found.rests - 1, 0);
    if (!has_chip_) found_.quality = std::min(found_.quality, Quality::kLight);  // it may be from a time when there was one
    known_ = found.scale > 0;
    news_ = known_ && found_ != found;
    is_tried_ = found.rests < 0;
    sure_ = below(found_);
    has_risen_ = is_tried_;
    is_refined_ = false;
    fitted_ = later_ = {};
    count_ = pictures_ = late_ = 0;
    slow_ = kQualities;
    too_fine_ = 0;
    seconds_ = 0;
    before_ = {};
    automatic_ = {};
}

int QualityChoice::scale(Quality quality) const {
    const int plain = std::min(found_.scale, kPlainScale), found = quality == found_.quality ? found_.fine : 0;
    if (is_full(quality)) return on_ ? std::clamp(found, plain, found_.scale) : found_.scale;
    const int fine = quality != Quality::kSmallest ? 0 : kept_scale_ > 0 ? kept_scale_ : found;
    return fine > 0 ? std::min(fine, plain) : plain;
}

void QualityChoice::begin(int scale, int own) {
    const bool is_other_window = scale != found_.scale;
    if (!is_other_window && own == own_) return;
    const int last = std::exchange(own_, own);
    const Quality chosen = static_cast<Quality>(own - 1);
    if (!on_) {
        found_ = {scale, own ? chosen : Quality::kFull};
        return;
    }
    if (is_other_window && seconds_ > 0) {
        turn(scale);
    } else if (is_other_window) {
        // As in the last start, although the window was another one then. If nothing is known it is a guess, rather too low than too high.
        if (!known_) found_.quality = is_careful_ || !has_chip_ ? Quality::kSmallest : Quality::kLight;
        found_.scale = sure_.scale = scale;
    }
    if (own) {
        if (!last && known_) automatic_ = found_;
        known_ = true;
        if (found_.quality != chosen) take(chosen);
    } else if (last) {
        // Back to what this has found, or as much of the player's choice as there is time for
        take(automatic_.scale > 0 ? automatic_.quality : seconds_ > 0 ? static_cast<Quality>(find_quality(seconds_, false, false)) : found_.quality);
        if (automatic_.scale == scale) found_ = automatic_;
        tell();
    }
}

// Another quality, with as many pixels as there is time for as far as one knows.
void QualityChoice::take(Quality quality) {
    too_fine_ = count_ = 0;
    found_.quality = quality;
    found_.fine = seconds_ > 0 ? find_scale(quality, seconds_, false, true) : 0;
}

// Another quality would have other shaders, so only the number of pixels changes.
void QualityChoice::turn(int scale) {
    const Window present{found_, slow_, too_fine_};
    count_ = pictures_ = late_ = 0;
    if (before_.found.scale == scale && before_.found.quality == found_.quality) {
        found_ = before_.found;
        slow_ = before_.slow;
        too_fine_ = before_.too_fine;
    } else {
        found_ = {scale, found_.quality, 0, found_.rests};
        too_fine_ = 0;
        found_.fine = find_scale(found_.quality, seconds_, false, true);
    }
    if (later_.scale > 0) later_.scale = scale;
    before_ = present;
    tell();
}

bool QualityChoice::take_news(Found& found) {
    if (own_ || is_held_) return false;
    found = is_tried_ ? Found{sure_.scale, sure_.quality, sure_.fine, kRests} : later_.scale > 0 ? later_ : found_;
    return std::exchange(news_, false);
}

void QualityChoice::judge(Quality quality, int scale, double seconds) {
    if (!on_) return;
    measured_ = quality;
    drawn_ = scale;
    decide(seconds, false, true);
}

void QualityChoice::add(Quality quality, int scale, double seconds) {
    if (!on_ || is_held_) return;
    if (quality != measured_ || scale != drawn_) count_ = 0;
    measured_ = quality;
    drawn_ = scale;
    times_[count_++] = seconds;
    if (count_ < kSamples) return;
    // Anything else on this computer can only make a picture slower, so one of the faster ones counts.
    std::sort(std::begin(times_), std::end(times_));
    decide(times_[kSamples / 4], !is_late(), false);
}

void QualityChoice::pass(double seconds) {
    constexpr int kStretch = 600;
    if (is_held_) return;
    pictures_++;
    late_ += seconds > kLate;
    if (looks_ || pictures_ < kStretch) return;
    looks_ = on_ && is_late();
    pictures_ = late_ = 0;
}

// Something better than what was measured is only taken if it fits easily, because its time is an estimate.
static bool fits(double seconds, bool better, bool in_time) {
    return better ? seconds <= 0.8 * QualityChoice::kMost : seconds <= QualityChoice::kMost || in_time;
}

bool QualityChoice::has_time(double seconds, bool is_guess) { return fits(seconds, is_guess, false); }

double QualityChoice::guess(double seconds, Quality quality, int scale, Quality other, int other_scale) {
    return seconds * kCosts[static_cast<int>(other)] / kCosts[static_cast<int>(quality)] * work_of(other_scale) / work_of(scale);
}

// The best one that there is time for, if a picture took that long.
int QualityChoice::find_quality(double seconds, bool in_time, bool may_rise) const {
    if (own_) return own_ - 1;
    const int measured = static_cast<int>(measured_), plain = std::min(found_.scale, kPlainScale);
    const double coarse = seconds * work_of(plain) / work_of(drawn_);
    // Whether there is time for the best one can only be told from the full one.
    const int highest = std::min(!has_chip_ ? 1 : is_full(measured_) ? kQualities - 1 : 2, may_rise ? kQualities : measured);
    int best = 0;
    for (int quality = 1; quality <= highest && quality < slow_; quality++) {
        if (fits(coarse * kCosts[quality] / kCosts[measured], quality > measured, in_time)) best = quality;
    }
    return best;
}

// The most pixels in a row for one of the game that there is time for in this quality, if the one that was measured took that long. 0 for the light
// quality, which always has the plain scale.
int QualityChoice::find_scale(Quality quality, double seconds, bool in_time, bool may_rise) const {
    if (quality == Quality::kLight) return 0;
    const bool is_measured = quality == measured_;
    const int plain = std::min(found_.scale, kPlainScale), most = is_full(quality) ? found_.scale : plain;
    // A single pixel for one of the game is only taken where two have been measured. Another quality begins rather too coarse than too slow.
    const int least = is_full(quality) ? plain : is_measured && drawn_ <= kLeastSteps ? kCoarseSteps : kLeastSteps;
    const double each = seconds * kCosts[static_cast<int>(quality)] / kCosts[static_cast<int>(measured_)] / work_of(drawn_);
    int fine = least;
    for (int scale = least + 1; scale <= most && (!too_fine_ || scale < too_fine_); scale++) {
        const bool is_finer = scale > drawn_;
        if (is_finer && is_measured && !may_rise) break;
        if (fits(each * work_of(scale), is_finer || !is_measured, in_time)) fine = scale;
    }
    return fine;
}

void QualityChoice::decide(double seconds, bool in_time, bool is_start) {
    const bool has_fitted = std::exchange(known_, true) && seconds_ == 0 && !is_tried_;  // in the last start
    const bool may_rise = is_start && found_.rests == 0;
    const int measured = static_cast<int>(measured_), least = is_full(measured_) || measured_ == Quality::kLight ? std::min(found_.scale, kPlainScale) : kCoarseSteps;
    seconds_ = seconds;
    count_ = pictures_ = late_ = 0;
    if (seconds > kMost && !in_time) {
        if (drawn_ > least) too_fine_ = drawn_;
        if (drawn_ == least || measured == 0) slow_ = std::min(slow_, measured);
        if (is_tried_ || !is_start) found_.rests = kRests;
        else if (has_fitted) fitted_ = {found_.scale, found_.quality, found_.fine, -1};
    }
    if (!is_start) fitted_ = {};
    Quality best = static_cast<Quality>(find_quality(seconds, in_time, may_rise));
    later_ = fitted_;
    if (best > measured_ && has_risen_) {
        later_ = {found_.scale, best, 0, -1};
        best = measured_;
    }
    found_.quality = measured_;
    found_.fine = find_scale(measured_, seconds, in_time, may_rise && !is_refined_);
    sure_ = found_;
    sure_.fine = std::min(found_.fine, drawn_);
    const bool rises = best > measured_, is_finer = !rises && found_.fine > drawn_;
    if (best != measured_) {
        too_fine_ = 0;
        found_.quality = best;
        found_.fine = find_scale(best, seconds, in_time, true);
    }
    has_risen_ = has_risen_ || rises;
    is_refined_ = is_refined_ || is_finer;
    is_tried_ = rises || is_finer;
    looks_ = is_start && (best != measured_ || scale() != drawn_);
    tell();
}

void QualityChoice::put_off() {
    later_ = {found_.scale, found_.quality, 0, -1};
    found_ = sure_;
    is_tried_ = looks_ = false;
    tell();
}

}  // namespace beyond
