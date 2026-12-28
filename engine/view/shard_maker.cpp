#include "view/shard_maker.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace beyond {

namespace {

constexpr double kAround = 2 * 3.14159265358979323846;

}  // namespace

// A corner faces the way of all faces around it.
void ShardMaker::tube(const std::vector<std::vector<Vector>>& rings, const std::vector<const Paint*>& paints) {
    const size_t first = to_.points.size(), sides = rings.front().size(), rows = rings.size() - 1;
    for (const std::vector<Vector>& ring : rings) {
        for (const Vector& at : ring) to_.points.push_back(place_(at));
    }
    const auto number = [&](size_t row, size_t side) { return first + row * sides + side % sides; };
    std::vector<Vector> faces(rings.size() * sides);
    for (size_t row = 0; row < rows; row++) {
        for (size_t i = 0; i < sides; i++) {
            const Vector& a = to_.points[number(row, i)], & b = to_.points[number(row, i + 1)], & c = to_.points[number(row + 1, i + 1)], & d = to_.points[number(row + 1, i)];
            const Vector out = cross(c - a, d - b);
            for (const size_t point : {number(row, i), number(row, i + 1), number(row + 1, i + 1), number(row + 1, i)}) faces[point - first] = faces[point - first] + out;
        }
    }
    const auto add = [&](const std::array<size_t, 4>& points, const Paint& paint, bool is_flat) {
        const auto at = [&](size_t k) { return to_.points[points[k]]; };
        const Vector own = unit(cross(at(2) - at(0), at(3) - at(1)));
        Shard::Face& face = to_.faces.emplace_back();
        face.matter = static_cast<int16_t>(paint.matter);
        for (size_t k = 0; k < 4; k++) {
            const Vector way = is_flat ? own : unit(faces[points[k] - first] + own * 1e-6);
            face.points[k] = static_cast<uint16_t>(points[k]);
            face.x[k] = static_cast<float>(way.x), face.y[k] = static_cast<float>(way.y), face.z[k] = static_cast<float>(way.z);
            face.light[k] = paint.light, face.whole[k] = paint.whole;
            face.u[k] = paint.u, face.v[k] = paint.v;
        }
    };
    for (size_t row = 0; row < rows; row++) {
        for (size_t i = 0; i < sides; i++) add({number(row, i), number(row, i + 1), number(row + 1, i + 1), number(row + 1, i)}, *paints[row], false);
    }
    for (size_t i = 1; i + 1 < sides; i += 2) {
        const size_t last = std::min(i + 2, sides - 1);
        add({number(rows, 0), number(rows, i), number(rows, i + 1), number(rows, last)}, *paints[rows - 1], true);
        add({number(0, last), number(0, i + 1), number(0, i), number(0, 0)}, *paints[0], true);
    }
}

void ShardMaker::turned(const Vector& foot, const std::vector<Ring>& rings, size_t sides, const Paint& paint, double wave, double rise) {
    std::vector<std::vector<Vector>> all;
    std::vector<const Paint*> paints;
    for (const Ring& ring : rings) {
        paints.push_back(ring.paint ? ring.paint : &paint);
        std::vector<Vector>& corners = all.emplace_back();
        for (size_t i = 0; i < sides; i++) {
            const double way = kAround * static_cast<double>(i) / static_cast<double>(sides), far = ring.far * (i % 2 ? 1 - wave : 1);
            corners.push_back(foot + Vector{std::cos(way) * far, std::sin(way) * far, ring.high + (i % 2 ? rise : 0)});
        }
    }
    tube(all, paints);
}

void ShardMaker::ball(const Vector& middle, const Vector& half, size_t sides, size_t rows, const Paint& paint) {
    constexpr double kEnd = 0.08;  // of its half width: there it has a lid
    std::vector<std::vector<Vector>> all;
    for (size_t row = 0; row <= rows; row++) {
        const double up = kAround / 2 * (static_cast<double>(row) / static_cast<double>(rows) - 0.5), far = std::max(std::cos(up), kEnd);
        std::vector<Vector>& corners = all.emplace_back();
        for (size_t i = 0; i < sides; i++) {
            const double way = kAround * static_cast<double>(i) / static_cast<double>(sides);
            corners.push_back(middle + Vector{std::cos(way) * far * half.x, std::sin(way) * far * half.y, std::sin(up) * half.z});
        }
    }
    tube(all, std::vector<const Paint*>(rows, &paint));
}

void ShardMaker::rod(const Vector& from, const Vector& till, double wide, double narrow, size_t sides, const Paint& paint) {
    const Vector way = unit(till - from), aside = unit(std::fabs(way.z) < 0.9 ? Vector{-way.y, way.x, 0} : Vector{0, -way.z, way.y}), over = cross(way, aside);
    std::vector<std::vector<Vector>> all;
    for (const bool is_end : {false, true}) {
        std::vector<Vector>& corners = all.emplace_back();
        for (size_t i = 0; i < sides; i++) {
            const double turn = kAround * static_cast<double>(i) / static_cast<double>(sides);
            corners.push_back((is_end ? till : from) + (aside * std::cos(turn) + over * std::sin(turn)) * (is_end ? narrow : wide));
        }
    }
    tube(all, {&paint});
}

void ShardMaker::add(const Shard& piece) {
    const size_t first = to_.points.size();
    for (const Vector& point : piece.points) to_.points.push_back(point + piece.middle);
    for (Shard::Face face : piece.faces) {
        for (uint16_t& point : face.points) point = static_cast<uint16_t>(point + first);
        to_.faces.push_back(face);
    }
    if (piece.glass != Shard::kNone) to_.glass = Shard::kPartly;
    if (piece.breaks.empty()) return;
    to_.breaks.resize(first);
    to_.breaks.insert(to_.breaks.end(), piece.breaks.begin(), piece.breaks.end());
    to_.breaks.resize(to_.points.size());
}

}  // namespace beyond
