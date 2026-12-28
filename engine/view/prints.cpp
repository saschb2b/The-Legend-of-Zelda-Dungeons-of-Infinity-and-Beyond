#include "view/prints.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {

constexpr double kFarthest = 24;  // that he gets in one picture
constexpr double kStride = 8.5;   // from one foot to the other
constexpr double kAside = 2.4;    // how far each is beside the line that he walks along

double smooth(double part) {
    part = std::clamp(part, 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

void Prints::clear() {
    count_ = 0;
    now_ = -1;
}

void Prints::follow(double x, double y, int64_t time) {
    if (now_ < 0 || time < now_ || std::hypot(x - seen_x_, y - seen_y_) > kFarthest) {
        clear();
        foot_ = {x, y, 0, 1, time};
    }
    seen_x_ = x;
    seen_y_ = y;
    now_ = time;
    forget();
    const double way = std::hypot(x - foot_.x, y - foot_.y);
    if (way < kStride) return;
    const double across = (x - foot_.x) / way, down = (y - foot_.y) / way, aside = left_ ? -kAside : kAside;
    foot_ = {x, y, across, down, time};
    left_ = !left_;
    last_ = (last_ + kMost - 1) % kMost;
    count_ = std::min(count_ + 1, kMost);
    places_[last_] = {x - down * aside, y + across * aside, across, down, time};
}

void Prints::go_on(int64_t time) {
    if (count_ == 0 || time < now_) return clear();
    now_ = time;
    forget();
}

void Prints::forget() {
    while (count_ > 0 && now_ - places_[(last_ + count_ - 1) % kMost].time >= kStays) count_--;
}

Prints::Print Prints::at(int which) const {
    if (which >= count_) return {};
    const Place& place = places_[(last_ + which) % kMost];
    const double age = static_cast<double>(now_ - place.time), closes = smooth((age / kStays - 0.55) / 0.45);
    // The oldest ones close sooner than they are forgotten.
    const double left = std::min((kMost - which) / 8.0, 1.0);
    return {place.x, place.y, place.across, place.down, (1 - closes) * left, smooth((age - 24) / 130)};
}

}  // namespace beyond
