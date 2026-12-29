// Winter on the roof of a house (houses.h): a deep blanket on its field and on the upper part of its slopes, whose edge hangs over the lowest row of slates.
// So one still sees which colour a roof has, and the wood or the gold around it. On that the snow lies in short pieces, and icicles hang from the eaves.
#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/houses.h"
#include "view/paint_box.h"
#include "view/snow_caps.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

double ease(double low, double high, double at) {
    const double part = std::clamp((at - low) / (high - low), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

// How far up its slopes a place lies, from 0 behind the rim to 1 at the field. Below 0 it is on the rim.
double up_at(const Props::Roof& roof, double x, double y) {
    const auto part = [&](double in, double till) { return (in / roof.size() - Props::Roof::kFoot) / (till - Props::Roof::kFoot); };
    return std::min({part(std::min(x - roof.left, roof.right - x), roof.slope_aside), part(y - roof.back, Props::Roof::kBack), part(roof.front - y, roof.slope_front)});
}

// Of all lengths, a few side by side, and none over the door
void add_icicles(const House& house, const Props::Roof& roof, std::vector<Corner>& to) {
    ModelSpace space;
    space.corner = {house.x, house.y, house.z};
    space.right = {1, 0, 0};
    space.down = {0, 1, 0};
    space.out = {0, 0, House::tall()};
    // Thinner than two pixels of the screen: a few sides are enough in every quality.
    Modeller maker(space, false, to);
    const Modeller::Paint ice = painted(PaintBox::kIce, Matter::kGlass, 0.95, 0.9);
    // From the round rim they hang a little further back, and where a roof has only boards from the lower edge of the last one (RoofMaker::add_boards).
    constexpr double kEach = 3.1, kAround = 7, kDoorWide = 16, kLastBoard = 3.5, kBoardLow = 3.1;
    const double y = roof.boards ? roof.front + 0.5 : roof.front - 1.1, begins = roof.boards ? 0.1 : 0.6;
    const double high = House::kWall + (roof.boards ? roof.rise(roof.left + 1, roof.front - kLastBoard) - kBoardLow : -1.0);
    for (int i = 0; i * kEach < house.wide() - 2 * kAround; i++) {
        const auto roll = [&](int which) { return chance(house.seed + i, which, 710); };
        const double x = kAround + (i + 0.3 + 0.4 * roll(0)) * kEach, group = 0.5 + 0.5 * std::sin(x * 0.21 + house.seed) * std::sin(x * 0.083 + 2 * house.seed);
        if (house.door >= 0 && std::fabs(x - house.door - kDoorWide / 2.0) < kDoorWide / 2.0 + 3) continue;
        if (roll(1) > ease(0.45, 0.85, group)) continue;
        const double tall = (1.6 + 4.6 * roll(2) * roll(2)) * (0.55 + 0.45 * group), thick = 0.34 + 0.05 * tall;
        maker.rod({{{x, y, high + begins}, thick}, {{x + 0.1 * (roll(3) - 0.5), y + 0.1, high - tall}, 0.06}}, ice);
    }
}

}  // namespace

SnowCap snow_on_roof(bool fine) {
    SnowCap cap;
    cap.thick = 4.4;
    cap.round = 4.6;
    cap.cell = fine ? 2 : 4;
    cap.joins = fine ? 1 : 1.5;
    cap.level = 0.34;
    cap.steep = 2.4;
    cap.broad = 3.5;
    cap.hides = 1.5;
    cap.waves = 0.45;
    cap.wide = 12;
    return cap;
}

void lay_snow_on(const House& house, bool fine, std::vector<Corner>& corners) {
    const Props::Roof roof = roofs_of(house).front();
    const NoiseField broad(16, 16, 700 + house.seed % 97), narrow(16, 16, 701 + house.seed % 97);
    // Of the jeweller's one has to see the chequered strip and the stars, so there it only lies along the beam in the back.
    const bool golden = house.cover == House::Cover::kGolden;
    const double back = roof.corner(false, false, 1).y, front = roof.corner(false, true, 1).y;
    SnowCap cap = snow_on_roof(fine);
    if (golden) cap.thick = 3.2;
    cap.much = [&](const Vector& at) {
        const double x = at.x - house.x, y = at.y - house.y, up = up_at(roof, x, y);
        const double uneven = 0.65 * broad.at((x + 64) / 13, (y + 64) / 11) + 0.35 * narrow.at((x + 64) / 5.5, (y + 64) / 5);
        if (roof.boards) {
            // These have one slope, on which it has slid down here and there.
            const double till_front = roof.front - y - 7 - 20 * ease(0.3, 0.7, broad.at((x + 64) / 19, 3.5)), inside = std::min({x - roof.left, roof.right - x, y - roof.back}) - 3;
            return ease(-1.0, 2.0, std::min(till_front, inside) + 7 * (uneven - 0.5));
        }
        if (up < 0) return golden && y < (back + front) / 2 ? 0 : 0.55 * ease(0.47, 0.60, uneven);
        if (golden) return ease(0.0, 0.16, 0.46 - (y - back) / (front - back) + 1.5 * (uneven - 0.5)) * ease(0.75, 0.95, up);
        return ease(0.0, 0.16, up - 0.36 + 0.5 * (uneven - 0.5));
    };
    cover_with_snow(corners, cap);
    add_icicles(house, roof, corners);
}

}  // namespace beyond
