#include "view/water_sight.h"

#include <algorithm>
#include <cmath>

namespace beyond {

namespace {
constexpr double kHalfTurn = 3.14159265358979;
}  // namespace

WaterSight::Place WaterSight::place_of(const Rectangle& part) const {
    const double left = part.left - eye_.x, right = part.right - eye_.x, top = part.top - eye_.y, bottom = part.bottom - eye_.y;
    Place place{0, kHalfTurn, 0, 0};
    place.near = std::hypot(std::max({left, -right, 0.0}), std::max({top, -bottom, 0.0}));
    if (place.near > 0) place.side = std::atan2(top + bottom, left + right), place.half = 0;
    for (const double x : {left, right}) {
        for (const double y : {top, bottom}) {
            place.far = std::max(place.far, std::hypot(x, y));
            if (place.near > 0) place.half = std::max(place.half, std::fabs(std::remainder(std::atan2(y, x) - place.side, 2 * kHalfTurn)));
        }
    }
    return place;
}

// From the water the way goes up as steeply as it has come down: after so much of the same way once more it is as high as the thing.
bool WaterSight::meet(const Place& water, const Place& thing, double steep) {
    if (thing.far <= water.near || thing.near >= water.far * (1 + steep)) return false;
    return std::fabs(std::remainder(water.side - thing.side, 2 * kHalfTurn)) <= water.half + thing.half;
}

void WaterSight::begin(const TiltedCamera::Way& eye) {
    eye_ = eye;
    waters_.clear();
}

bool WaterSight::shows(const Rectangle& thing, double high) const {
    double steep = 0;
    for (const double surface : {static_cast<double>(kLowerFloor), 0.0}) {
        if (eye_.z > surface) steep = std::max(steep, (high - surface) / (eye_.z - surface));
    }
    if (steep <= 0) return false;
    const Place there = place_of(thing);
    return std::any_of(waters_.begin(), waters_.end(), [&](const Place& water) { return meet(water, there, steep); });
}

std::vector<Rectangle> waters_of(const CellGrid& grid) {
    std::vector<Rectangle> found;
    for (int top = 0; top < grid.height; top += kWaterPiece) {
        for (int left = 0; left < grid.width; left += kWaterPiece) {
            int from_x = grid.width, from_y = grid.height, to_x = 0, to_y = 0;
            for (int row = top; row < std::min(top + kWaterPiece, grid.height); row++) {
                for (int column = left; column < std::min(left + kWaterPiece, grid.width); column++) {
                    if (!(grid.cell(column, row) & kCellWater)) continue;
                    from_x = std::min(from_x, column), to_x = std::max(to_x, column + 1);
                    from_y = std::min(from_y, row), to_y = std::max(to_y, row + 1);
                }
            }
            if (from_x >= to_x) continue;
            found.push_back({static_cast<float>(grid.x + from_x * kTile), static_cast<float>(grid.y + from_y * kTile), static_cast<float>(grid.x + to_x * kTile), static_cast<float>(grid.y + to_y * kTile)});
        }
    }
    return found;
}

bool is_shown_in(const Rectangle& water, double surface, const TiltedCamera::Way& eye, const Rectangle& thing, double high) {
    if (eye.z <= surface) return false;
    WaterSight sight;
    sight.begin(eye);
    return WaterSight::meet(sight.place_of(water), sight.place_of(thing), high / (eye.z - surface));
}

}  // namespace beyond
