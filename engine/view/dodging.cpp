#include "view/dodging.h"

#include <algorithm>
#include <cmath>

namespace beyond {

static constexpr double kMost = 50, kDegree = 3.14159265358979323846 / 180;

// Whether something stands between the eye and the place where he is after so many steps
bool Dodging::is_hidden(const Walk& walk, double steps, Sides& sides) {
    constexpr double kBeside = 7, kChest = 12, kBehind = 100, kPast = 1;
    const double x = walk.x + walk.across * steps, y = walk.y + walk.down * steps, back_x = -std::sin(walk.turn * kDegree), back_y = std::cos(walk.turn * kDegree);
    parts_.clear();
    for (const Box& box : boxes_) {
        const double left = box.left - kBeside - x, top = box.top - kBeside - y, right = box.right + kBeside - x, bottom = box.bottom + kBeside - y;
        const double far = std::hypot(std::max({left, -right, 0.0}), std::max({top, -bottom, 0.0}));
        const double sees = walk.floor + kChest + far * walk.rises;
        if (far <= 0 || far > walk.away || box.high < sees || box.low > sees) continue;
        Part part{180, -180};
        for (const double across : {left, right}) {
            for (const double down : {top, bottom}) {
                const double at = std::atan2(back_x * down - back_y * across, back_x * across + back_y * down) / kDegree;
                part = {std::min(part.from, at), std::max(part.to, at)};
            }
        }
        if (part.to - part.from < 180 && part.from < kBehind && part.to > -kBehind) parts_.push_back(part);
    }
    const auto free_from = [&](int way) {
        double at = 0;
        for (size_t tries = 0; tries <= parts_.size(); tries++) {
            const auto before = std::find_if(parts_.begin(), parts_.end(), [&](const Part& part) { return part.from < at && part.to > at; });
            if (before == parts_.end()) return std::fabs(at);
            at = way > 0 ? before->to + kPast : before->from - kPast;
        }
        return 2 * kMost;
    };
    sides = {free_from(-1), free_from(1)};
    return sides.right > 0;
}

void Dodging::update(const Walk& walk) {
    constexpr struct { double steps, much; } kMoments[] = {{0, 1}, {8, 0.85}, {16, 0.65}, {24, 0.45}};
    constexpr double kKeeps = 14;  // degrees that it goes further on the side where it is already
    degrees_ = 0;
    for (const auto& moment : kMoments) {
        Sides sides;
        if (!is_hidden(walk, moment.steps, sides)) continue;
        const int side = sides.right - (side_ > 0 ? kKeeps : 0) <= sides.left - (side_ < 0 ? kKeeps : 0) ? 1 : -1;
        const double far = side > 0 ? sides.right : sides.left;
        if (far > kMost) continue;
        side_ = side;
        degrees_ = side * far * moment.much;
        return;
    }
    side_ = 0;
}

}  // namespace beyond
