#include "catalogue/lean.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace beyond {

namespace {

constexpr double kDegree = 3.14159265358979 / 180;
constexpr int kQuarter = 90, kHalf = kQuarter / 2;

// The way up of the wall that it hangs on or stands in. A wall leans back, away from who looks at it.
Vector up_of(const Body& body, const Built& built) { return body.place == Body::kHangs ? built.ground.along * -1 : built.ground.up; }
double lean_of_wall(const Vector& up) { return std::atan2(std::hypot(up.x, up.y), up.z) / kDegree; }

// How much of a body looks so many degrees beside a way that something upright looks. Those are a quarter turn apart, so the numbers begin again after one.
struct Ways {
    std::array<double, kQuarter> sides{}, tops{};
    static size_t at(int degrees) { return static_cast<size_t>((degrees % kQuarter + kQuarter + kHalf) % kQuarter); }
};

int beside(int degrees, int other) { return std::abs((degrees - other + kQuarter + kHalf) % kQuarter - kHalf); }

// The parts of a body have no corner in common.
struct Parts {
    std::vector<size_t> of;  // which one a triangle belongs to
    std::vector<double> areas;
    double least = 0;    // A part that is as large as this holds the body: none much smaller than the largest one, unless many make a good deal of it, like slats.
    size_t plate = 0;    // the largest of those that lie on its wall,
    bool hangs = false;  // if it hangs on more than a hook
};
Parts parts_of(const Body& body, const Built& built, const std::vector<Triangle>& triangles) {
    constexpr double kTrim = 0.05, kMost = 0.85, kAlike = 0.98, kOnWall = 1, kHook = 0.05;
    const auto at = [](int number) { return static_cast<size_t>(number); };
    Places places;
    std::vector<std::array<int, 3>> corners;
    corners.reserve(triangles.size());
    for (const Triangle& one : triangles) corners.push_back({places.of(one.a), places.of(one.b), places.of(one.c)});
    Groups groups(at(places.count()));
    for (const auto& [a, b, c] : corners) groups.join(a, b), groups.join(b, c);

    const Vector out = unit(cross(built.ground.across, built.ground.along));
    Parts all;
    all.areas.resize(at(places.count()));
    std::vector<double> away(all.areas.size(), 1e9);
    double sum = 0, counted = 0;
    for (size_t i = 0; i < triangles.size(); i++) {
        const Triangle& one = triangles[i];
        const size_t part = at(groups.of(corners[i][0]));
        all.of.push_back(part), all.areas[part] += one.area, sum += one.area;
        for (const Vector& corner : {one.a, one.b, one.c}) away[part] = std::min(away[part], dot(corner - built.ground.at, out));
    }
    std::vector<double> sizes = all.areas;
    std::sort(sizes.rbegin(), sizes.rend());
    for (size_t i = 0; i < sizes.size() && counted < sum * kMost; i++) counted += all.least = sizes[i];
    if (!sizes.empty()) all.least = std::min(all.least * kAlike, sizes[0] * kTrim);
    if (body.place != Body::kHangs) return all;
    for (size_t part = 0; part < away.size(); part++) {
        if (away[part] < kOnWall && all.areas[part] > (all.hangs ? all.areas[all.plate] : sum * kHook)) all.plate = part, all.hangs = true;
    }
    return all;
}

// How far these triangles lean, or 0 (lean.h). `holds` says which of them can say so, and `part` how much of them has to. The body may lean as far as the `wall`
// behind it, or less.
int lean_among(const std::vector<Triangle>& triangles, const std::vector<bool>& holds, const Vector& front, double wall, double part) {
    constexpr int kNear = 3, kFree = 5;  // Faces that look within so many degrees of each other lean together, and so little is no lean.
    constexpr double kOther = 0.5;       // What has half as much that looks another way is round, or bulges.
    // The drawings show a front as if it leaned back so far. Whatever does that was built on its drawing, so little more than half of that is enough: the back of a
    // throne.
    constexpr int kDrawing = 56, kAboutThat = 6;
    constexpr double kOfDrawing = 0.57;

    // How a face is turned that looks so far ahead, and so far up: as something upright or level, or so many degrees off that
    struct Turn {
        int quarter;
        double off;
    };
    const auto turn_of = [&](double ahead, double up) {
        const double turn = std::atan2(up, ahead) / kDegree;
        Turn least{0, kQuarter};
        for (int quarter = -2; quarter <= 2; quarter++) {
            const double off = turn - quarter * kQuarter, more = off - std::clamp(off, 0.0, wall);
            if (std::fabs(more) < std::fabs(least.off)) least = {quarter, more};
        }
        return least;
    };
    const auto add = [](std::array<double, kQuarter>& list, double off, double area) { list[Ways::at(static_cast<int>(std::lround(off)))] += area; };

    Ways held, ways;                          // of what holds it, and of all
    std::array<double, kQuarter> narrower{};  // what looks more to the left or right than to the front, turned like that as one sees it from there
    double all = 0;
    for (size_t i = 0; i < triangles.size(); i++) {
        const Triangle& one = triangles[i];
        const double ahead = dot(one.way, front), aside = std::fabs(one.way.x * front.y - one.way.y * front.x), seen = std::hypot(ahead, one.way.z);
        if (std::fabs(ahead) < aside) add(narrower, turn_of(aside, one.way.z).off, one.area * std::hypot(aside, one.way.z));
        if (seen < 0.1) continue;  // It looks to the side.
        const Turn turn = turn_of(ahead, one.way.z);
        for (Ways* const list : {&ways, holds[i] ? &held : nullptr}) {
            if (list) add(turn.quarter % 2 ? list->tops : list->sides, turn.off, one.area * seen);
        }
        all += one.area * seen;
    }
    const auto about = [&](const std::array<double, kQuarter>& list, int degrees) {
        double sum = 0;
        for (int i = -kNear; i <= kNear; i++) sum += list[Ways::at(degrees + i)];
        return sum;
    };
    // More than there is on the other side
    const auto slants = [&](const Ways& of, int degrees) { return about(of.sides, degrees) + about(of.tops, degrees) - about(ways.sides, -degrees) - about(ways.tops, -degrees); };
    // What gets narrower to its left and right as well does so all around, like a bowl that hangs on a wall and has no back.
    const auto leaning = [&](int degrees) { return slants(held, degrees) - std::max(about(narrower, degrees) - about(narrower, -degrees), 0.0); };
    int most = 0;
    for (int degrees = -kHalf; degrees < kHalf; degrees++) {
        if (beside(degrees, 0) >= kFree + kNear && leaning(degrees) > (most ? leaning(most) : 0)) most = degrees;
    }
    if (!most) return 0;
    for (int degrees = -kHalf; degrees < kHalf; degrees++) {
        if (beside(degrees, 0) >= kFree + kNear && beside(degrees, most) > 2 * kNear + 1 && slants(ways, degrees) > leaning(most) * kOther) return 0;
    }
    double sum = 0;
    for (int i = -kNear; i <= kNear; i++) sum += i * (held.sides[Ways::at(most + i)] + held.tops[Ways::at(most + i)]);
    int found = static_cast<int>(std::lround(most + sum / (about(held.sides, most) + about(held.tops, most))));
    // A little forward or far back: its larger faces are its fronts.
    if (found < 0 && found + kQuarter <= kDrawing + kAboutThat && about(held.tops, most) > about(held.sides, most)) found += kQuarter;
    return leaning(most) > all * (std::abs(found - kDrawing) <= kAboutThat ? part * kOfDrawing : part) ? found : 0;
}

}  // namespace

Vector front_of(const Body& body, const Built& built) {
    const Vector up = up_of(body, built), out = cross(built.ground.across, built.ground.along);
    if (lean_of_wall(up) > 1) return unit({-up.x, -up.y, 0});
    return body.place == Body::kHangs ? unit({out.x, out.y, 0}) : Vector{-std::sin(body.front * kDegree), std::cos(body.front * kDegree), 0};
}

int lean_of(const Body& body, const Built& built, const std::vector<Triangle>& triangles) {
    constexpr double kPart = 0.14;  // A smaller part of all that one sees from the front, the back and above may lean: a handle, a leaf, an open lid.
    constexpr double kPlate = 0.5;  // and of the plate on which something hangs, whatever hangs there
    const Vector front = front_of(body, built);
    const double wall = lean_of_wall(up_of(body, built));
    const Parts parts = parts_of(body, built, triangles);
    std::vector<bool> holds(triangles.size());
    for (size_t i = 0; i < holds.size(); i++) holds[i] = parts.areas[parts.of[i]] >= parts.least;
    const int found = lean_among(triangles, holds, front, wall, kPart);
    if (found || !parts.hangs) return found;
    std::vector<Triangle> plate;
    for (size_t i = 0; i < triangles.size(); i++) {
        if (parts.of[i] == parts.plate) plate.push_back(triangles[i]);
    }
    return lean_among(plate, std::vector<bool>(plate.size(), true), front, wall, kPlate);
}

}  // namespace beyond
