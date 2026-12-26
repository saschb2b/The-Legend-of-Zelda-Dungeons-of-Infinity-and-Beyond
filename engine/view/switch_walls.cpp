#include "view/switch_walls.h"

#include <algorithm>
#include <cmath>

#include "view/arcade_joinery.h"
#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// Strips that go around the wall, from so far inside of its picture and so high to so far and so high. A piece has only the ends that belong to it.
class Bands {
public:
    Bands(Modeller& to, const SwitchWall& wall) : to_(to), wall_(wall) {}

    void add(double from, double low, double until, double high, const Paint& sides, const Paint& far, const Paint& near) {
        if (wall_.first) put(corner(from, false, true), corner(from, true, true), corner(until, false, true), corner(until, true, true), low, high, far);
        put(corner(from, false, false), corner(from, false, true), corner(until, false, false), corner(until, false, true), low, high, sides);
        put(corner(from, true, true), corner(from, true, false), corner(until, true, true), corner(until, true, false), low, high, far);
        if (wall_.last) put(corner(from, true, false), corner(from, false, false), corner(until, true, false), corner(until, false, false), low, high, near);
    }
    void add(double from, double low, double until, double high, const Paint& paint) { add(from, low, until, high, paint, paint, paint); }
    void add_top(double inside, double high, const Paint& paint) {
        put(corner(inside, true, false), corner(inside, false, false), corner(inside, true, true), corner(inside, false, true), high, high, paint);
    }

private:
    // Rows are counted from its near end to the far one.
    Dot corner(double inside, bool is_right, bool is_far) const {
        const double far = wall_.first ? inside : SwitchWall::kJoint - 0.5, near = wall_.last ? wall_.rows - inside : wall_.rows - 2;
        return {is_right ? wall_.wide - inside : inside, (is_far ? far : near) - wall_.rows};
    }
    // From one place on the outer line to another, with what is outside of it to the left, and the two places behind them on the inner one
    void put(const Dot& a, const Dot& b, const Dot& inner_a, const Dot& inner_b, double low, double high, const Paint& paint) {
        to_.surface(1, 1, paint, [&](double across, double below) {
            const Dot &from = below > 0.5 ? a : inner_a, &until = below > 0.5 ? b : inner_b;
            return Vector{until.x + (from.x - until.x) * across, until.y + (from.y - until.y) * across, below > 0.5 ? low : high};
        });
    }

    Modeller& to_;
    const SwitchWall& wall_;
};

void build(Modeller& to, const SwitchWall& wall) {
    // Places of the picture that have the same colour in all of its frames: the line around it, the band inside of that, the light edge and the top. The
    // quarter says that the stone is smooth (paint_box.h).
    constexpr double kRow = 6.25, kIn = SwitchWall::kMargin, kBevel = 0.95, kSoft = 0.22;
    const auto pixel = [](double column, double light, double foot) { return Paint{column, kRow, Matter::kStone, light, foot, 0}; };
    const Paint line = pixel(0.5, 0.74, 0.8), band = pixel(1.5, 1, 1), edge = pixel(4.5, 1, 1), top = pixel(7.5, 1, 1), side = pixel(0.5, 0.74, 0.6);
    // Between a light line or a dark one and what is beside it, or both would have steps on a small screen
    const Paint dim = pixel(4.5, 0.68, 1), dusk = pixel(1.5, 0.5, 1);
    const Paint slot = painted(PaintBox::kBlack, Matter::kStone, 0.5, 0.5);
    const double high = SwitchWall::kHigh * wall.raised / SwitchWall::kSteps, below = std::max(high - kBevel, 0.0), worn = std::min(high, kBevel);
    Bands bands(to, wall);
    bands.add(0, 0, 0.8, 0.45, line);
    bands.add(0.8, 0.45, 2.6, 0.5, band);
    bands.add(2.6, 0.5, 2.6 + kSoft, 0.35, dusk);
    bands.add(2.6 + kSoft, 0.35, kIn + 0.1, 0.02, slot);
    if (below > 0) bands.add(kIn, 0, kIn, below, side);
    // The light comes from the front and from the left, as the game draws it.
    const auto add_edge = [&](double from, double until, const Paint& lit) { bands.add(kIn + worn * from, below + worn * from, kIn + worn * until, below + worn * until, lit, top, lit); };
    add_edge(0, kSoft, dim);
    add_edge(kSoft, 1 - kSoft, edge);
    add_edge(1 - kSoft, 1, dim);
    bands.add_top(kIn + worn, high, top);
}

}  // namespace

// Nobody sees one that lies in the floor, so whatever is between is on its way up.
void SwitchWall::Rising::begin(double now) {
    picture = now;
    until = kUp;
    high = now >= kUp ? kUp : std::max(now - 1, 0.0);
}

void SwitchWall::Rising::go_on(double now, int steps) {
    constexpr double kPace = 1.0 / 3;  // it has twelve steps for four pictures, because one sees that it moves with the first new one
    if (now > picture || now >= kUp) until = kUp;
    else if (now < picture) until = 0;
    picture = now;
    high = std::clamp(until, high - kPace * steps, high + kPace * steps);
}

int SwitchWall::Rising::raised() const { return std::clamp(static_cast<int>(std::lround(high * kSteps / kUp)), 1, kSteps); }

void add_switch_wall(const SwitchWall& wall, const SolidPlace& place, bool fine, ShapeFaces& to) {
    const auto make = [&](bool is_fine, std::vector<Corner>& corners) {
        Modeller maker(space_on_floor(place.x, place.y, place.z, place.u, place.v), is_fine, corners);
        build(maker, wall);
    };
    ShapeFaces rough;
    make(fine, to.seen);
    make(false, rough.seen);
    finish_joinery(rough, to);
    const double wide = wall.wide / 2.0 - 1, deep = wall.rows / 2.0 - 1;
    to.feet.push_back({place.x + wall.wide / 2.0, place.y - wall.rows / 2.0, place.z, wide, deep, false});
}

}  // namespace beyond
