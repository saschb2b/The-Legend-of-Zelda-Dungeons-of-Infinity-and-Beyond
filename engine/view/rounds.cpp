#include "view/rounds.h"

#include <algorithm>
#include <cmath>

namespace beyond {

float Rounds::arrives(float at_x, float at_y, float at_z) const {
    const float part = std::min(far / std::hypot(at_x - x, at_y - y, at_z - z), 1.0f);
    return part * part * part;
}

RoomWindow Rounds::opening(int number) const {
    RoomWindow window;
    window.style = style;
    window.sunny = true;
    window.middle = {static_cast<double>(row[number]), static_cast<double>(y + behind), static_cast<double>(z - above)};
    window.along = {1, 0, 0};
    window.down = {0, 0, -1};
    window.out = {0, 1, 0};
    return window;
}

float Rounds::through(float at_x, float at_y, float at_z) const {
    constexpr float kSoft = 1.5f, kBars = 0.85f, kBegins = 1.2f;
    const Opening* const opening = opening_of(style);
    if (!is_there() || !opening) return 0;
    const float grown = (at_y - y) / behind;
    if (grown < kBegins) return 0;
    const float along = x + (at_x - x) / grown, down = (z - at_z) / grown - above;
    float outside = 1000;
    for (const float middle : row) outside = std::min(outside, opening->outside_of(along - middle, down));
    return kBars * std::clamp(0.5f - outside / (2 * kSoft), 0.0f, 1.0f) * arrives(at_x, at_y, at_z);
}

Rounds rounds_of(const Lamp& lamp, RoomWindow::Style style, const UpperStorey& storey, double floor) {
    Rounds rounds;
    const Opening* const opening = opening_of(style);
    if (!opening || opening->carried <= 0 || lamp.sum() <= 0) return rounds;
    // The wall right before it
    const double x = static_cast<double>(lamp.x), y = static_cast<double>(lamp.y);
    const auto lets_it_in = [y](const UpperStorey::Opening& one) { return one.side == WallFrame::kNorth && !one.outside && one.across > y; };
    double face = 1e6, middle = 0;
    for (const UpperStorey::Opening& one : storey.openings) {
        if (lets_it_in(one) && one.across < face) face = one.across, middle = one.foot + one.high / 2;
    }
    std::vector<double> nearest;
    for (const UpperStorey::Opening& one : storey.openings) {
        if (lets_it_in(one) && one.across - face < 1) nearest.push_back(one.at);
    }
    std::sort(nearest.begin(), nearest.end(), [&](double a, double b) { return std::fabs(a - x) < std::fabs(b - x); });
    const double behind = face - static_cast<double>(opening->shape.deep) - y, above = static_cast<double>(lamp.z) - middle;
    const double tall = static_cast<double>(opening->shape.tall), high = static_cast<double>(lamp.z) - floor;
    if (nearest.empty() || behind <= 1 || above <= tall + 1) return rounds;
    rounds.style = style;
    rounds.x = lamp.x;
    rounds.y = lamp.y;
    rounds.z = lamp.z;
    rounds.behind = static_cast<float>(behind);
    rounds.above = static_cast<float>(above);
    for (size_t i = 0; i < std::min<size_t>(nearest.size(), Rounds::kMost); i++) rounds.row[i] = static_cast<float>(nearest[i]);
    // Over the foot of an opening it gets to the floor closest to the wall.
    rounds.far = static_cast<float>(std::hypot(behind * high / (above + tall), high));
    rounds.colour = lamp.colour * opening->carried;
    return rounds;
}

}  // namespace beyond
