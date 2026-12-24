#include "view/relief.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/relief_builder.h"

namespace beyond {

namespace {

// Feet stand on the middle of every step and move evenly from one to the next.
double height_of_step(const Stairs& stairs, double y) {
    constexpr int kRows = kStairRows[kStairSteps];
    const double row = (stairs.north ? y : stairs.height - y) * kRows / stairs.height;
    double before = 0, high = 0;
    for (int i = 0; i <= kStairSteps; i++) {
        const double middle = i < kStairSteps ? (kStairRows[i] + kStairRows[i + 1]) / 2.0 : kRows,
            own = static_cast<double>(kLowerFloor) * i / kStairSteps;
        if (row < middle) return i ? high + (own - high) * (row - before) / (middle - before) : 0;
        before = middle, high = own;
    }
    return kLowerFloor;
}

}  // namespace

double Relief::height_at(double at_x, double at_y, bool deep) const {
    const double left = x + kRim * kTile, top = y + kRim * kTile;
    for (const Stairs& stair : stairs) {
        if (!stair.has(at_x - left, at_y - top)) continue;
        if (below) return height_of_step(stair, at_y - top - stair.y);
        deep = true;
    }
    if (const Walls* standing = walls_of(deep)) {
        Walls::Place place;
        return standing->find_place(at_x, at_y, place) ? place.z : deep ? kLowerFloor : 0;
    }
    const std::vector<float>& slopes = deep ? depths : heights;
    const double column = (at_x - x) / kTile, row = (at_y - y) / kTile;
    if (slopes.empty() || !(column >= 0 && row >= 0 && column < width && row < height)) return deep ? kLowerFloor : 0;
    const double across = column - std::floor(column), down = row - std::floor(row);
    const size_t stride = static_cast<size_t>(width) + 1, at = static_cast<size_t>(row) * stride + static_cast<size_t>(column);
    const auto between = [&](size_t point) { return slopes[point] + (slopes[point + 1] - slopes[point]) * across; };
    const double upper = between(at);
    return upper + (between(at + stride) - upper) * down;
}

double Relief::ground_at(double at_x, double at_y, bool deep) const {
    const GroundForm& form = forms[!deep];
    if (form.empty()) return 0;
    const double left = x + kRim * kTile, top = y + kRim * kTile;
    Walls::Place place;
    if (find_place(at_x, at_y, deep, place)) return 0;
    if (std::any_of(stairs.begin(), stairs.end(), [&](const Stairs& stair) { return stair.has(at_x - left, at_y - top); })) return 0;
    return form.height_at(at_x - left, at_y - top);
}

double Relief::rise_at(double at_x, double at_y, bool deep) const {
    if (!walls) return deep && depths.empty() ? 0 : height_at(at_x, at_y, deep) - (deep ? kLowerFloor : 0);
    if (!deep || tall) return walls->height_at(at_x, at_y);
    const double above = walls->height_at(at_x, at_y);
    return above > 0 ? above - kLowerFloor : below ? below->height_at(at_x, at_y) : 0;
}

bool Relief::find_place(double at_x, double at_y, bool deep, Walls::Place& place) const {
    const Walls* standing = walls_of(deep);
    return standing && standing->find_place(at_x, at_y, place);
}

Relief build_relief(const CellGrid& given, std::vector<Stairs> stairs, bool meadow) {
    ReliefBuilder builder(given, std::move(stairs), meadow);
    while (builder.step()) {}
    return builder.take();
}

}  // namespace beyond
