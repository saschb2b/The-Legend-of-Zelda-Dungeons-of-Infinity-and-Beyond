#include "view/wood_skin.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace beyond {

WoodSkin::WoodSkin(const WoodForm& form, const Box& box, double cell, const Vector& eye, double behind) : form_(form), low_(box.low), eye_(eye), cell_(cell), behind_(behind) {
    const auto corners = [&](double from, double to) { return static_cast<int>(std::ceil((to - from) / cell)) + 1; };
    across_ = corners(box.low.x, box.high.x);
    down_ = corners(box.low.y, box.high.y);
    up_ = corners(box.low.z, box.high.z);
    values_.assign(static_cast<size_t>(across_ * down_ * up_), std::numeric_limits<float>::quiet_NaN());
    found_.assign(values_.size(), kUnknown);
}

float WoodSkin::value(int x, int y, int z) {
    float& value = values_[number(x, y, z)];
    if (std::isnan(value)) value = static_cast<float>(form_.far(low_ + Vector{x * cell_, y * cell_, z * cell_}));
    return value;
}

// From a place inside of the wood upwards or towards the eye until the skin comes
void WoodSkin::begin(const Vector& at) {
    const Vector from = (at - low_) * (1 / cell_), way = eye_;
    bool was_inside = false;
    for (double far = 0; far < 14 / cell_; far += 0.5) {
        const Vector there = from + way * far;
        const Cell cell{static_cast<int>(std::floor(there.x)), static_cast<int>(std::floor(there.y)), static_cast<int>(std::floor(there.z))};
        if (cell.x < 0 || cell.y < 0 || cell.z < 0 || cell.x + 1 >= across_ || cell.y + 1 >= down_ || cell.z + 1 >= up_) {
            if (was_inside) return;
            continue;
        }
        was_inside = true;
        int32_t& found = found_[number(cell.x, cell.y, cell.z)];
        if (found != kUnknown) {
            if (found == kNone) continue;
            return;
        }
        visit(cell);
        if (found != kNone) return;
    }
}

void WoodSkin::visit(const Cell& cell) {
    float corners[8];
    bool is_inside = false, is_outside = false;
    for (int i = 0; i < 8; i++) {
        corners[i] = value(cell.x + (i & 1), cell.y + (i >> 1 & 1), cell.z + (i >> 2 & 1));
        (corners[i] < 0 ? is_inside : is_outside) = true;
    }
    int32_t& found = found_[number(cell.x, cell.y, cell.z)];
    if (!is_inside || !is_outside) {
        found = kNone;
        return;
    }
    // The middle of all places where the skin crosses an edge of the cell, and from there on to it
    Vector sum, rises;
    int crossings = 0;
    for (int from = 0; from < 8; from++) {
        for (int axis = 0; axis < 3; axis++) {
            const int to = from | 1 << axis;
            if (to == from) continue;
            (axis == 0 ? rises.x : axis == 1 ? rises.y : rises.z) += static_cast<double>(corners[to] - corners[from]);
            if ((corners[from] < 0) == (corners[to] < 0)) continue;
            const double part = static_cast<double>(corners[from] / (corners[from] - corners[to]));
            sum = sum + Vector{(from & 1) + (axis == 0 ? part : 0), (from >> 1 & 1) + (axis == 1 ? part : 0), (from >> 2 & 1) + (axis == 2 ? part : 0)};
            crossings++;
        }
    }
    const Vector way = unit(rises);
    const double faces = dot(way, eye_);
    Spot spot;
    spot.at = low_ + (Vector{static_cast<double>(cell.x), static_cast<double>(cell.y), static_cast<double>(cell.z)} + sum * (1.0 / crossings)) * cell_;
    spot.normal = way;
    spot.is_seen = faces > behind_ - 0.35;
    if (spot.is_seen) {
        for (int step = 0; step < 2; step++) {
            const double left = form_.far(spot.at, &spot.strand);
            spot.at = spot.at - way * left;
            if (std::fabs(left) < 0.05) break;
        }
        const double flat = std::hypot(way.x, way.y);
        for (int step = 0; step < 2 && spot.at.z < 0 && flat > 0.2; step++) {  // It meets the ground there.
            const double left = form_.far({spot.at.x, spot.at.y, 0}, &spot.strand) / flat;
            spot.at = {spot.at.x - way.x / flat * std::clamp(left, -cell_, cell_), spot.at.y - way.y / flat * std::clamp(left, -cell_, cell_), step == 0 ? -1.0 : 0.0};
        }
        spot.at.z = std::max(spot.at.z, 0.0);
        spot.normal = form_.normal(spot.at);
    }
    found = static_cast<int32_t>(spots_.size());
    spots_.push_back(spot);
    cells_.push_back(cell);
    if (!spot.is_seen) return;  // Further on it only gets darker.
    // On to all cells beside it into which it goes on
    constexpr int kFaces[6][4] = {{0, 2, 4, 6}, {1, 3, 5, 7}, {0, 1, 4, 5}, {2, 3, 6, 7}, {0, 1, 2, 3}, {4, 5, 6, 7}};
    for (int face = 0; face < 6; face++) {
        int inside = 0;
        for (const int corner : kFaces[face]) inside += corners[corner] < 0;
        if (inside == 0 || inside == 4) continue;
        Cell next = cell;
        (face < 2 ? next.x : face < 4 ? next.y : next.z) += face % 2 ? 1 : -1;
        if (next.x < 0 || next.y < 0 || next.z < 0 || next.x + 1 >= across_ || next.y + 1 >= down_ || next.z + 1 >= up_) continue;
        int32_t& there = found_[number(next.x, next.y, next.z)];
        if (there != kUnknown) continue;
        there = kWaits;
        waiting_.push_back(next);
    }
}

bool WoodSkin::step() {
    for (int i = 0; i < 12; i++) {
        if (!waiting_.empty()) {
            const Cell cell = waiting_.back();
            waiting_.pop_back();
            visit(cell);
        } else if (strand_ < form_.count()) {
            const std::vector<WoodForm::Bead>& beads = form_.beads(strand_++);
            for (size_t bead = 0; bead < beads.size(); bead += 4) begin(beads[bead].at);
            begin(beads.back().at);
        } else {
            return false;
        }
    }
    return true;
}

std::vector<WoodSkin::Quad> WoodSkin::quads() const {
    std::vector<Quad> quads;
    for (const Cell& cell : cells_) {
        const bool is_inside = values_[number(cell.x, cell.y, cell.z)] < 0;
        for (int axis = 0; axis < 3; axis++) {
            // The edge that goes from the lowest corner of the cell along this axis, and the cells around it
            const int second = (axis + 1) % 3, third = (axis + 2) % 3;
            int to[3] = {cell.x, cell.y, cell.z};
            to[axis]++;
            const float beyond = values_[number(to[0], to[1], to[2])];
            if (std::isnan(beyond) || (beyond < 0) == is_inside) continue;
            Quad quad;
            bool is_whole = true, is_seen = false, is_above = false;
            for (int k = 0; k < 4 && is_whole; k++) {
                int at[3] = {cell.x, cell.y, cell.z};
                at[second] -= k == 1 || k == 2;
                at[third] -= k >= 2;
                is_whole = at[second] >= 0 && at[third] >= 0;
                if (!is_whole) break;
                const int32_t spot = found_[number(at[0], at[1], at[2])];
                is_whole = spot >= 0;
                if (!is_whole) break;
                quad.spots[k] = static_cast<uint32_t>(spot);
                const Spot& there = spots_[quad.spots[k]];
                is_seen = is_seen || (there.is_seen && dot(there.normal, eye_) > behind_);
                is_whole = there.is_seen;
                is_above = is_above || there.at.z > 0.01;
            }
            if (is_whole && is_seen && is_above) quads.push_back(quad);
        }
    }
    return quads;
}

}  // namespace beyond
