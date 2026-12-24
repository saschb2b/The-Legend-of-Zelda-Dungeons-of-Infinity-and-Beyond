#include "view/arcade_joinery.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "view/models.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kRound = 8;  // from so many pieces around on, one sees how something bends
double mix(double a, double b, double part) { return a + (b - a) * part; }
size_t place_in(double part, size_t steps) { return static_cast<size_t>(std::lround(part * static_cast<double>(steps))); }

Vector place_of(const Corner& corner) { return {corner.x, corner.y, corner.z}; }
// Which way a face looks. It is as long as twice its size.
Vector way_of(const Corner* face) { return cross(place_of(face[3]) - place_of(face[0]), place_of(face[2]) - place_of(face[1])); }

}  // namespace

Joinery::Joinery(const SolidPlace& place, bool fine, ShapeFaces& to)
    : fine_(fine), place_(place), room_(space_on_floor(place.x, place.y, place.z, place.u, place.v), fine, to.seen), to_(to) {}

void Joinery::board(const Side& line, double left, double right, double back, const Paint& paint) {
    const size_t steps = line.size() - 1;
    for (const bool east : {false, true}) {
        room_.surface(1, static_cast<int>(steps), paint, [&](double across, double below) {
            const Dot& at = line[place_in(below, steps)];
            return Vector{east ? right : left, (across < 0.5) == east ? at.x : back, at.y};
        });
    }
}

// From the back over the top to the foot
void Joinery::edge(const Side& line, double left, double right, double back, const Paint& paint) {
    Side around = line;
    around.insert(around.begin(), {back, line.front().y});
    const size_t count = around.size();
    std::vector<Dot> out;  // the ways there
    for (size_t i = 0; i < count; i++) {
        const Dot &before = around[i > 0 ? i - 1 : 0], &after = around[std::min(i + 1, count - 1)];
        const double size = std::max(length(before, after), 1e-6);
        out.push_back({(before.y - after.y) / size, (after.x - before.x) / size});
    }
    out.back() = {1, 0};  // it stands on the floor
    const double round = std::min(0.6, (right - left) / 4);
    room_.surface(fine_ ? 3 : 1, static_cast<int>(count - 1), paint, [&](double across, double below) {
        const size_t i = place_in(below, count - 1);
        // Its outer columns are narrow: they are the round of the edge.
        const bool outer = across < 0.01 || across > 0.99;
        const double x = outer ? mix(left, right, across) : across < 0.5 ? left + round : right - round, way = !fine_ ? 0 : outer ? -round : 0.1;
        return Vector{x, around[i].x + out[i].x * way, around[i].y + out[i].y * way};
    });
}

double Joinery::length(const Dot& upper, const Dot& lower) { return std::hypot(lower.x - upper.x, lower.y - upper.y); }

Modeller Joinery::on(double left, const Dot& upper, const Dot& lower) const {
    return room_.leaning({left, upper.x, upper.y}, std::atan2(lower.x - upper.x, upper.y - lower.y));
}

Modeller Joinery::lying(double y, double z) const {
    return {space_on_floor(place_.x, place_.y + y, place_.z + z, place_.u, place_.v), fine_, to_.seen};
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

void Joinery::back(double left, double right, double y, double high) {
    Modeller hidden(space_on_floor(place_.x, place_.y, place_.z, place_.u, place_.v), false, to_.behind);
    hidden.surface(1, 1, {}, [&](double across, double below) { return Vector{mix(right, left, across), y, mix(high, 0, below)}; });
}

void finish_joinery(const ShapeFaces& rough, ShapeFaces& to) {
    constexpr Vector kViewer{0, 0.559, 0.829}, kFromBelow{0, 0.559, -0.829};
    constexpr double kBeside = 0.38, kAway = -0.03;  // the picture shows things from a little to the left or the right, too
    constexpr double kSmall = 6;                     // twice the size of what throws no shadow that one sees
    const auto is_turned = [&](const Vector& way, const Vector& viewer) {
        const double turned = dot(way, viewer);
        return turned > kAway && turned + std::fabs(way.x) * kBeside > 0.01;
    };
    const auto add = [](const std::vector<Corner>& from, size_t face, std::vector<Corner>& kept) {
        const auto first = from.begin() + static_cast<std::ptrdiff_t>(face);
        kept.insert(kept.end(), first, first + 4);
    };
    std::vector<Corner> seen;
    for (size_t i = 0; i + 3 < to.seen.size(); i += 4) {
        const Vector way = way_of(&to.seen[i]);
        if (is_turned(unit(way), kViewer)) add(to.seen, i, seen);
        else if (length(way) > kSmall) add(to.seen, i, to.behind);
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
