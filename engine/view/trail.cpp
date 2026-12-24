#include "view/trail.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
constexpr double kFarthest = 24;  // that he gets in one picture
constexpr double kApart = 30;     // from one place to the next where he walks straight on
constexpr double kShortest = 5;   // before a bend is a place of its own
constexpr double kBend = 0.94;    // the cosine of the smallest one that counts
}  // namespace

void Trail::follow(double x, double y, int64_t time) {
    if (count_ > 0 && (std::hypot(x - places_[0].x, y - places_[0].y) > kFarthest || time < now_)) clear();
    now_ = time;
    const Place here{x, y, time};
    if (count_ == 0) {
        places_[0] = places_[1] = here;
        count_ = 2;
        return;
    }
    // From the last place that stays to the one of the last picture, and on to this one
    const double way_x = places_[0].x - places_[1].x, way_y = places_[0].y - places_[1].y, length = std::hypot(way_x, way_y);
    const double step_x = x - places_[0].x, step_y = y - places_[0].y, step = std::hypot(step_x, step_y);
    const bool bends = step > 0.1 && length > kShortest && way_x * step_x + way_y * step_y < kBend * length * step;
    if (length > kApart || bends) {
        std::copy_backward(places_, places_ + kPoints - 1, places_ + kPoints);
        count_ = std::min(count_ + 1, kPoints);
    }
    places_[0] = here;
}

Trail::Point Trail::at(int which) const {
    if (count_ == 0) return {};
    const Place& place = places_[std::min(which, count_ - 1)];
    const double age = std::clamp(static_cast<double>(now_ - place.time) / kLies, 0.0, 1.0);
    // The oldest ones make room before they are forgotten.
    const double part = std::min(std::hypot(places_[0].x - places_[1].x, places_[0].y - places_[1].y) / kApart, 1.0);
    const double left = std::clamp((kPoints - 1 - which - part) / 3, 0.0, 1.0);
    const double lies = which >= count_ ? 0 : (1 - age * age * (3 - 2 * age)) * left;
    return {static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(lies)};
}

}  // namespace beyond
