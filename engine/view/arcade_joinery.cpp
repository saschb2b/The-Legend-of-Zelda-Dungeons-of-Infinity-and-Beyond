#include "view/arcade_joinery.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/all_around.h"
#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kRound = 8;  // from so many pieces around on, one sees how something bends
double mix(double a, double b, double part) { return a + (b - a) * part; }
size_t place_in(double part, size_t steps) { return static_cast<size_t>(std::lround(part * static_cast<double>(steps))); }

Vector place_of(const Corner& corner) { return {corner.x, corner.y, corner.z}; }
// Which way a face looks. It is as long as twice its size.
Vector way_of(const Corner* face) { return cross(place_of(face[3]) - place_of(face[0]), place_of(face[2]) - place_of(face[1])); }

ModelSpace space_of(double x, double y, double z, double u, double v) {
    ModelSpace space = space_on_floor(x, y, z, u, v);
    space.whole = AllAround::is_on();
    return space;
}

// The way that the edge of a board goes, from its back over the top to the foot, and which way it looks at each place
struct Rim {
    Side at, out;
};
Rim rim_of(const Side& line, double back) {
    Rim rim{line, {}};
    rim.at.insert(rim.at.begin(), {back, line.front().y});
    const size_t count = rim.at.size();
    for (size_t i = 0; i < count; i++) {
        const Dot &before = rim.at[i > 0 ? i - 1 : 0], &after = rim.at[std::min(i + 1, count - 1)];
        const double size = std::max(Joinery::length(before, after), 1e-6);
        rim.out.push_back({(before.y - after.y) / size, (after.x - before.x) / size});
    }
    rim.out.back() = {1, 0};  // it stands on the floor
    return rim;
}
// So far from either side of a board its edge is round.
double round_of(double left, double right) { return std::min(0.6, (right - left) / 4); }

}  // namespace

Joinery::Joinery(const SolidPlace& place, bool fine, ShapeFaces& to)
    : fine_(fine), place_(place), room_(space_of(place.x, place.y, place.z, place.u, place.v), fine, to.seen), to_(to) {}

void Joinery::board(const Side& line, double left, double right, double back, const Paint& paint) {
    const Rim rim = rim_of(line, back);
    // From the south its edge lies over it. An eye that goes around it would see the inner side of all that reaches out beyond the round of that edge.
    const double round = fine_ && AllAround::is_on() ? round_of(left, right) : 0;
    const size_t steps = line.size() - 1;
    for (const bool east : {false, true}) {
        room_.surface(1, static_cast<int>(steps), paint, [&](double across, double below) {
            const size_t i = place_in(below, steps) + 1;
            const bool before = (across < 0.5) == east;
            const double high = before || i > 1 ? rim.at[i].y - rim.out[i].y * round : rim.at[0].y - round;
            return Vector{east ? right : left, before ? rim.at[i].x - rim.out[i].x * round : back, high};
        });
    }
}

void Joinery::edge(const Side& line, double left, double right, double back, const Paint& paint) {
    const Rim rim = rim_of(line, back);
    const double round = round_of(left, right);
    const size_t steps = line.size();
    room_.surface(fine_ ? 3 : 1, static_cast<int>(steps), paint, [&](double across, double below) {
        const size_t i = place_in(below, steps);
        // Its outer columns are narrow: they are the round of the edge.
        const bool outer = across < 0.01 || across > 0.99;
        const double x = outer ? mix(left, right, across) : across < 0.5 ? left + round : right - round, way = !fine_ ? 0 : outer ? -round : 0.1;
        return Vector{x, rim.at[i].x + rim.out[i].x * way, rim.at[i].y + rim.out[i].y * way};
    });
}

void Joinery::close(double left, double right, double back, double high, double foot, const Paint& paint) {
    if (!AllAround::is_on()) return;
    const double round = fine_ ? round_of(left, right) : 0;
    room_.surface(fine_ ? 3 : 1, 1, paint, [&](double across, double below) {
        const bool outer = across < 0.01 || across > 0.99;
        const double x = outer ? mix(right, left, across) : across < 0.5 ? right - round : left + round;
        return Vector{x, back, below > 0.5 ? foot : !fine_ ? high : outer ? high - round : high + 0.1};
    });
}

double Joinery::length(const Dot& upper, const Dot& lower) { return std::hypot(lower.x - upper.x, lower.y - upper.y); }

Modeller Joinery::on(double left, const Dot& upper, const Dot& lower) const {
    return room_.leaning({left, upper.x, upper.y}, std::atan2(lower.x - upper.x, upper.y - lower.y));
}

Modeller Joinery::lying(double y, double z) const {
    return {space_of(place_.x, place_.y + y, place_.z + z, place_.u, place_.v), fine_, to_.seen};
}

Modeller Joinery::panel(double left, double right, const Dot& upper, const Dot& lower, const Paint& paint) {
    Modeller there = on(left, upper, lower);
    glass(there, {0, 0, right - left, length(upper, lower)}, 0, 0, paint);
    return there;
}

void Joinery::show(Modeller& to, const Picture& picture, const Picture& where, double z, double bulge, const Paint& paint) {
    to.show(picture);
    glass(to, where, z, bulge, paint);
}

void Joinery::glass(Modeller& to, const Picture& where, double z, double bulge, const Paint& paint) {
    const bool bends = bulge > 0 && to.is_fine();
    to.surface(bends ? 5 : 1, bends ? 3 : 1, paint, [&](double across, double below) {
        const double a = across * 2 - 1, b = below * 2 - 1;
        const double in = bends ? 0.045 * a * a * b * b : 0;  // its corners are round
        return Vector{mix(where.left, where.right, across - in * a), mix(where.top, where.bottom, below - in * b), z + bulge * (1 - a * a) * (1 - b * b)};
    });
}

void Joinery::dome(Modeller& to, double x, double y, double z, double radius, double high, const Paint& paint, int pieces) {
    const bool fine = to.is_fine();
    to.surface(fine ? pieces : 5, fine && pieces >= kRound ? 2 : 1, paint, [&](double across, double below) {
        const double angle = -2 * kPi * across, up = (1 - below) * kPi / 2, out = std::cos(up) * radius;
        return Vector{x + std::cos(angle) * out, y + std::sin(angle) * out, z + std::sin(up) * high};
    });
}

void Joinery::bar(Modeller& to, const Picture& where, double from, double till, const Paint& paint) {
    const double round = std::min({0.45, (where.right - where.left) / 2, (where.bottom - where.top) / 2, till - from});
    to.block({where.left, where.top, from}, {where.right, where.bottom, till}, round, paint);
}

void Joinery::tube(Modeller& to, const std::vector<Dot>& line, double z, double half, const Paint& paint) {
    const size_t last = line.size() - 1;
    const auto way_of = [&](size_t i) {  // from there to the next
        const double size = std::max(length(line[i], line[i + 1]), 1e-6);
        return Dot{(line[i + 1].x - line[i].x) / size, (line[i + 1].y - line[i].y) / size};
    };
    to.surface(to.is_fine() ? 2 : 1, static_cast<int>(last), paint, [&](double across, double below) {
        const size_t i = place_in(below, last);
        const Dot before = way_of(i > 0 ? i - 1 : 0), after = way_of(std::min(i, last - 1));
        const double x = before.x + after.x, y = before.y + after.y, wide = 2 / std::max(x * x + y * y, 0.5), part = (across * 2 - 1) * half * wide;
        return Vector{line[i].x + y * part, line[i].y - x * part, z + (across == 0.5 ? half : 0)};
    });
}

void Joinery::puff(Modeller& to, const Vector& middle, const Vector& size, const Paint& paint, int pieces) {
    const int columns = to.is_fine() ? pieces : 6;
    to.surface(columns, columns / 2, paint, [&](double across, double below) {
        const double angle = -2 * kPi * across - kPi / 2, up = (0.5 - below) * kPi, out = std::cos(up);
        return Vector{middle.x + std::cos(angle) * out * size.x, middle.y + std::sin(angle) * out * size.y, middle.z + std::sin(up) * size.z};
    });
}

void Joinery::foot(double x, double y, double wide, double deep, bool round) {
    to_.feet.push_back({place_.x + x, place_.y + y, place_.z, wide, deep, round});
}

void Joinery::to_north(const Picture& where, double y, const Paint& paint) {
    room_.surface(1, 1, paint, [&](double across, double below) { return Vector{mix(where.right, where.left, across), y, mix(where.top, where.bottom, below)}; });
}

void Joinery::back(double left, double right, double y, double high, double foot) {
    constexpr double kNailed = 0.15;  // it lies on what else ends there
    to_north({left, high, right, foot}, y - kNailed, painted(PaintBox::kDarkIron, Matter::kClay, 0.62));
    if (!AllAround::is_on()) return;
    // That eye sees its other side as well, through glass and between the legs.
    constexpr double kInner = 0.08;
    room_.surface(1, 1, painted(PaintBox::kSoot, Matter::kClay, 0.45), [&](double across, double below) { return Vector{mix(left, right, across), y - kInner, mix(high, foot, below)}; });
}

void Joinery::vents(double middle, double y, double top, int rows) {
    if (!fine_) return;
    // Each is so small that it is left out where it would only throw a shadow.
    for (int row = 0; row < rows; row++) {
        for (const double left : {middle - 4.7, middle + 0.5}) to_north({left, top - row * 1.5, left + 4.2, top - row * 1.5 - 0.6}, y - 0.2, painted(PaintBox::kSoot, Matter::kClay, 0.3));
    }
    const double under = top - 1.5 * rows - 2;
    to_north({middle + 2.3, under, middle + 4.7, under - 1.2}, y - 0.2, painted(PaintBox::kPaleIron, Matter::kSteel, 0.8));  // who has made it
}

void Joinery::shade(double left, double right, double y, double high, double low) {
    Modeller hidden(space_on_floor(place_.x, place_.y, place_.z, place_.u, place_.v), false, to_.behind);
    hidden.surface(1, 1, {}, [&](double across, double below) { return Vector{mix(right, left, across), y, mix(high, low, below)}; });
}

void finish_joinery(const ShapeFaces& rough, ShapeFaces& to, double smallest, double rocks) {
    constexpr Vector kViewer{0, 0.559, 0.829}, kFromBelow{0, 0.559, -0.829};
    constexpr double kBeside = 0.38;  // the picture shows things from a little to the left or the right, too
    const double away = -0.03 - std::sin(rocks);
    const auto is_turned = [&](const Vector& way, const Vector& viewer) {
        const double turned = dot(way, viewer);
        return turned > away && turned + std::fabs(way.x) * kBeside > 0.01;
    };
    const auto add = [](const std::vector<Corner>& from, size_t face, std::vector<Corner>& kept) {
        const auto first = from.begin() + static_cast<std::ptrdiff_t>(face);
        kept.insert(kept.end(), first, first + 4);
    };
    std::vector<Corner> seen;
    for (size_t i = 0; i + 3 < to.seen.size(); i += 4) {
        const Vector way = way_of(&to.seen[i]);
        if (AllAround::is_on() || is_turned(unit(way), kViewer)) add(to.seen, i, seen);
        else if (length(way) > smallest) add(to.seen, i, to.behind);
    }
    to.seen = std::move(seen);
    std::vector<std::pair<double, size_t>> below;
    for (size_t i = 0; i + 3 < rough.seen.size(); i += 4) {
        if (!is_turned(unit(way_of(&rough.seen[i])), kFromBelow)) continue;
        double depth = 0;
        for (size_t k = i; k < i + 4; k++) depth += dot(place_of(rough.seen[k]), kFromBelow);
        below.push_back({depth, i});
    }
    std::stable_sort(below.begin(), below.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [depth, i] : below) add(rough.seen, i, to.mirrored);
}

}  // namespace beyond
