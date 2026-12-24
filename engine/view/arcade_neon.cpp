#include "view/arcade_neon.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>

#include "view/arcade_signs.h"
#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using arcade_signs::Sign;
using arcade_signs::Tube;
constexpr double kBefore = 2.4;  // pixels from the wall to the middle of a tube

const Sign* find_sign(const char* sprite) {
    const Sign* const found = std::find_if(std::begin(arcade_signs::kSignTable), std::end(arcade_signs::kSignTable),
                                           [&](const Sign& sign) { return std::string_view(sign.sprite) == sprite; });
    return found == std::end(arcade_signs::kSignTable) ? nullptr : found;
}

// A place in the middle of a tube, and the way to its right side there: longer where it bends, so that it is as thick as everywhere.
struct Knot {
    Vector at;
    Dot aside;
};

std::vector<Knot> bend(const Tube& tube) {
    constexpr double kBend = 1.5, kInWall = 0.2, kLongest = 1.5, kOverFloor = 0.9;
    std::vector<Vector> places;
    for (int i = 0; i < tube.points; i++) {
        const arcade_signs::Point& point = arcade_signs::kPoints[tube.first + i];
        const double x = static_cast<double>(point.x), y = static_cast<double>(point.y), before = y - arcade_signs::kHigh;
        places.push_back(before > 0 ? Vector{x, arcade_signs::kHigh - kOverFloor, before} : Vector{x, y, kBefore});
    }
    if (tube.ends) {
        const auto after = [&](size_t end, size_t next) {
            const Vector way = places[next] - places[end];
            return places[end] + way * std::min(kBend / std::hypot(way.x, way.y), 0.4);
        };
        const Vector first = after(0, 1), last = after(places.size() - 1, places.size() - 2);
        places.front().z = places.back().z = kInWall;
        places.insert(places.begin() + 1, first);
        places.insert(places.end() - 1, last);
    }
    const size_t count = places.size();
    const bool closed = !tube.ends && std::hypot(places.front().x - places.back().x, places.front().y - places.back().y) < 0.05;
    const auto aside_of = [&](size_t from) {
        const Vector way = places[from + 1] - places[from];
        const double size = std::max(std::hypot(way.x, way.y), 1e-6);
        return Dot{-way.y / size, way.x / size};
    };
    std::vector<Knot> knots;
    for (size_t i = 0; i < count; i++) {
        const Dot before = aside_of(i > 0 ? i - 1 : closed ? count - 2 : 0), behind = aside_of(i + 1 < count ? i : closed ? 0 : count - 2);
        const Dot both{before.x + behind.x, before.y + behind.y};
        const double longer = std::min(2 / std::max(both.x * both.x + both.y * both.y, 1e-6), kLongest / std::max(std::hypot(both.x, both.y), 1e-6));
        knots.push_back({places[i], {both.x * longer, both.y * longer}});
    }
    return knots;
}

// A strip of the side of a tube that one sees, from one place of its half circle to another.
struct Strip {
    double from, to;
};
void add_strip(Modeller& maker, const std::vector<Knot>& knots, size_t first, size_t last, double thick, const Strip& strip, const Modeller::Paint& paint) {
    const double count = static_cast<double>(last - first);
    maker.surface(static_cast<int>(last - first), 1, paint, [&](double across, double below) {
        const Knot& knot = knots[first + static_cast<size_t>(std::lround(across * count))];
        const double turned = below > 0.5 ? strip.to : strip.from, side = std::sin(turned) * thick;
        return Vector{knot.at.x + knot.aside.x * side, knot.at.y + knot.aside.y * side, std::max(knot.at.z + std::cos(turned) * thick, 0.1)};
    });
}

}  // namespace

NeonSize size_of_neon(const char* sprite) {
    const Sign* const sign = find_sign(sprite);
    return sign ? NeonSize{sign->wide, sign->high - arcade_signs::kHigh} : NeonSize{};
}

void add_neon(const char* sprite, const WallFrame& frame, bool fine, std::vector<Corner>& to) {
    constexpr double kHalf = 1.5707963, kLit = 0.72, kUp = -0.8;
    const Sign* const sign = find_sign(sprite);
    if (!sign) return;
    Modeller maker(space_on_wall(frame), fine, to);
    for (int i = sign->first; i < sign->first + sign->tubes; i++) {
        const Tube& tube = arcade_signs::kTubes[i];
        const std::vector<Knot> knots = bend(tube);
        const double thick = 0.55 + 0.5 * static_cast<double>(tube.thick);
        const Modeller::Paint glass{static_cast<double>(tube.glass_x), static_cast<double>(tube.glass_y), Matter::kFire, 1, 1},
            light{static_cast<double>(tube.light_x), static_cast<double>(tube.light_y), Matter::kFire, 1, 1};
        const size_t last = knots.size() - 1, end = tube.ends ? 1 : 0;
        // One sees those on the floor from above.
        const double turn = arcade_signs::kPoints[tube.first].y > arcade_signs::kHigh ? kUp : 0;
        // Its ends are painted black, as they always are: there it only goes through the wall.
        for (const size_t from : {size_t{0}, last - 1}) {
            if (tube.ends) add_strip(maker, knots, from, from + 1, thick, {turn - kHalf, turn + kHalf}, painted(PaintBox::kSoot, Matter::kIron));
        }
        // Without a glow around it a tube has to have its colour itself.
        const double lit = fine ? kLit : kHalf;
        if (fine) {
            add_strip(maker, knots, end, last - end, thick, {turn - kHalf, turn - kLit}, glass);
            add_strip(maker, knots, end, last - end, thick, {turn + kHalf, turn + kLit}, glass);
        }
        add_strip(maker, knots, end, last - end, thick, {turn - lit, turn + lit}, fine ? light : glass);
    }
}

}  // namespace beyond
