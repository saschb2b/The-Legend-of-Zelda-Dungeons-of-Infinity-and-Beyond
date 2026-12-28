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

void Trail::go_on(int64_t time) {
    if (count_ > 0 && (time < now_ || time - places_[0].time >= kLies)) clear();
    now_ = time;
}

Trail::Point Trail::at(int which, int most) const {
    constexpr double kLast = 3;       // so many places before the end they begin to make room
    if (count_ == 0) return {};
    const Place& place = places_[std::min(which, count_ - 1)];
    const double age = std::clamp(static_cast<double>(now_ - place.time) / kLies, 0.0, 1.0);
    // The oldest ones make room before they are forgotten.
    const double part = std::min(std::hypot(places_[0].x - places_[1].x, places_[0].y - places_[1].y) / kApart, 1.0);
    const double left = std::clamp((most - 1 - which - part) / std::min(most / kLast, kLast), 0.0, 1.0);
    const double lies = which >= count_ ? 0 : (1 - age * age * (3 - 2 * age)) * left;
    return {static_cast<float>(place.x), static_cast<float>(place.y), static_cast<float>(lies)};
}

Ways lay_ways(const Trails& trails, const Heroes& heroes) {
    constexpr float kAhead = 0.05f;  // pixels: a way begins just before him, or the grass where he stands would lie along the line that comes from the last one
    std::array<const Trail*, Heroes::kMost> all{};
    int count = 0, next = 0;
    for (const Heroes::Place& hero : heroes) all[static_cast<size_t>(count++)] = &trails[static_cast<size_t>(hero.hero)];
    for (int hero = 0; hero < Heroes::kMost && count > 0; hero++) {
        const Trail& trail = trails[static_cast<size_t>(hero)];
        if (!heroes.find(hero) && !trail.empty()) all[static_cast<size_t>(count++)] = &trail;
    }
    Ways ways;
    for (int number = 0; number < count; number++) {
        const Trail& trail = *all[static_cast<size_t>(number)];
        if (next > 0) {
            const Trail::Point here = trail.at(0), last = trail.at(1);
            const float across = here.x - last.x, down = here.y - last.y, way = std::max(std::hypot(across, down), kAhead);
            ways[static_cast<size_t>(next++)] = {here.x + across / way * kAhead, here.y + down / way * kAhead, 0};
        }
        const int others = count - 1 - number, most = (Trail::kPoints - next - others) / (others + 1);
        for (int i = 0; i < most; i++) ways[static_cast<size_t>(next++)] = trail.at(i, most);
    }
    return ways;
}

}  // namespace beyond
