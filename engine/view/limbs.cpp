#include "view/limbs.h"

#include <algorithm>
#include <cmath>

#include "view/bark_picture.h"

namespace beyond {

namespace {

constexpr double kPi = 3.14159265358979;

double softly(double from, double to, double at) {
    const double part = std::clamp((at - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}

}  // namespace

std::vector<LimbQuad> grow_limb(const Limb& limb) {
    using Bend = Limb::Bend;
    const std::vector<Bend>& bends = limb.bends;
    std::vector<Bend> line;
    const auto bend = [&](size_t i, int by) -> const Bend& { return bends[static_cast<size_t>(std::clamp(static_cast<int>(i) + by, 0, static_cast<int>(bends.size()) - 1))]; };
    for (size_t i = 0; i + 1 < bends.size(); i++) {
        const Bend &a = bend(i, -1), &b = bend(i, 0), &c = bend(i, 1), &d = bend(i, 2);
        for (int step = 0; step < limb.steps; step++) {
            const double t = static_cast<double>(step) / limb.steps, two = t * t, three = two * t;
            const double before = -0.5 * three + two - 0.5 * t, first = 1.5 * three - 2.5 * two + 1, second = -1.5 * three + 2 * two + 0.5 * t, after = 0.5 * three - 0.5 * two;
            line.push_back({a.at * before + b.at * first + c.at * second + d.at * after, b.thick + (c.thick - b.thick) * t, b.light + (c.light - b.light) * t});
        }
    }
    line.push_back(bends.back());
    const double thickest = std::max_element(bends.begin(), bends.end(), [](const Bend& one, const Bend& other) { return one.thick < other.thick; })->thick;
    double way = limb.along;
    Vector beside{0, 0, 0};
    std::vector<WoodCorner> before, now;
    std::vector<LimbQuad> quads;
    for (size_t i = 0; i < line.size(); i++) {
        const Vector along = unit(line[std::min(i + 1, line.size() - 1)].at - line[i > 0 ? i - 1 : 0].at);
        if (i > 0) way += length(line[i].at - line[i - 1].at) * 1.4;
        beside = i == 0 ? unit(cross(std::fabs(along.z) > 0.9 ? Vector{0, 1, 0} : Vector{0, 0, 1}, along)) : unit(beside - along * dot(beside, along));
        const Vector other = cross(along, beside);
        now.clear();
        for (int side = 0; side <= limb.sides; side++) {
            const double turn = 2 * kPi * side / limb.sides;
            const Vector out = beside * std::cos(turn) + other * std::sin(turn);
            WoodCorner corner;
            corner.at = line[i].at + out * (line[i].thick * (1 + 0.10 * std::sin(3 * turn + static_cast<double>(i))));
            corner.normal = out;
            corner.along = along;
            corner.light = line[i].light * (0.45 + 0.55 * softly(-0.6, 0.7, out.z));
            corner.around = limb.around + turn * std::max(line[i].thick, 1.0) * 1.5;
            corner.way = way;
            corner.moss = limb.moss * softly(-0.1, 0.8, out.z + 0.25 * out.y) * softly(0.25, 0.75, line[i].thick / thickest);  // Thin wood has none.
            corner.high = limb.is_on_ground ? std::clamp(corner.at.z, 0.0, WoodCorner::kHighest) : WoodCorner::kHighest;
            corner.sort = limb.bark;
            corner.kind = limb.kind;
            corner.is_aloft = limb.is_aloft;
            now.push_back(corner);
        }
        for (size_t side = 0; i > 0 && side < static_cast<size_t>(limb.sides); side++) {
            LimbQuad quad{{before[side], before[side + 1], now[side + 1], now[side]}, {}, (line[i].at + line[i - 1].at) * 0.5, line[i].thick, i};
            // A long one goes on where the picture of its bark begins again.
            const double over = std::ceil(std::max(way - WoodCorner::kLongest * 0.998, 0.0) / kBarkAlong) * kBarkAlong;
            for (WoodCorner& corner : quad.corners) corner.way = std::max(corner.way - over, 0.0);
            quad.facing = before[side].normal + before[side + 1].normal + now[side].normal + now[side + 1].normal;
            quads.push_back(quad);
        }
        std::swap(before, now);
    }
    return quads;
}

void add_limb(const Limb& limb, std::vector<Corner>& to) {
    for (const LimbQuad& quad : grow_limb(limb)) {
        for (const WoodCorner& corner : quad.corners) to.push_back(corner.packed());
    }
}

}  // namespace beyond
