#include "view/title_time.h"

#include <algorithm>
#include <cmath>

#include "view/camera.h"
#include "view/quality_choice.h"
#include "view/vista.h"

namespace beyond {

namespace {

constexpr double kUnit = TiltedCamera::kWidth * TiltedCamera::kHeight;
constexpr double kFewest = 400 * 300;  // pixels, as many as the title has in a window of 4:3 with a single one for one of the game
constexpr double kInHand = 1080 * 2400;  // More of them nobody sees on a phone.

double pixels_of(const Size& size) { return static_cast<double>(size.width) * size.height; }

// As in quality_choice.cpp, which counts the pixels for one of the game
double work_of(double pixels) { return 1.4 + pixels / kUnit; }

double cost_of(Quality quality) { return QualityChoice::kCosts[static_cast<int>(quality)]; }

// A pixel of a room asks for more than one of the title does, 1.3 times as much in the mean and 2.3 times in the dearest room (docs/VIEW.md, "Weak chips").
// With so many pixels the title takes 10 ms where that one takes 14, so it has time as well.
double like_rooms(int steps) { return 1.6 * steps * steps * kUnit; }

// Where the window shows the game's picture
Size rooms_in(const Size& window) {
    const int width = std::min(window.width, window.height * 4 / 3);
    return {width, width * 3 / 4};
}

}  // namespace

void TitleTime::begin(const Size& window) {
    is_usual_ = is_usual(window);
    is_upright_ = window.width < window.height;
    larger_ = pixels_of(window) / std::max(pixels_of(rooms_in(window)), 1.0);
}

double TitleTime::count(const Size& window, Quality quality) {
    const int most = steps_in(rooms_in(window)), steps = std::min(most, kPlainSteps);
    const double whole = pixels_of(Vista::canvas_for(window, quality, steps, most));
    return is_usual(window) ? whole : std::min(like_rooms(steps), whole);
}

double TitleTime::judge(Quality quality, const Size& drawn, int steps, double seconds) {
    const double work = work_of(pixels_of(drawn));
    each_ = seconds / work / cost_of(quality);
    return is_usual_ ? seconds : seconds * work_of(like_rooms(steps)) / work;
}

Size TitleTime::fit(Quality quality, const Size& whole, int steps) const {
    const double all = pixels_of(whole), each = each_ * cost_of(quality);
    double pixels = is_upright_ && !is_full(quality) ? std::min(all, kInHand) : all;
    if (!is_upright_ && quality == Quality::kSmallest && steps == kCoarseSteps) pixels = std::min(pixels, kFewest);
    if (!is_usual_ && each > 0 && !QualityChoice::has_time(each * work_of(pixels), false)) {
        // What fits easily, because it is a guess
        const double fits = (0.8 * QualityChoice::kMost / each - work_of(0)) * kUnit, least = std::min(std::max(like_rooms(steps), kFewest), pixels);
        pixels = std::clamp(fits, least, pixels);
    }
    const double part = std::sqrt(pixels / all);
    const auto side = [&](int length) { return std::max(static_cast<int>(std::lround(length * part)), 1); };
    return {side(whole.width), side(whole.height)};
}

}  // namespace beyond
