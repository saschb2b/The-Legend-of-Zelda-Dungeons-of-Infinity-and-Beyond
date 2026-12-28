#include "view/stone_outline.h"

#include <algorithm>
#include <cmath>

#include "view/ground_edges.h"

namespace beyond {

namespace {

constexpr float kJoint = 1.5f;  // pixels. Two slabs that are no farther from each other belong together.

}  // namespace

int StoneOutline::rise_at(int x, int y) const {
    if (x < 0 || y < 0 || x >= stands_.width || y >= stands_.height || stands_.rises.empty()) return 0;
    return stands_.rises[static_cast<size_t>(y * stands_.width + x)];
}

// Whether something flat lies right there, or on both sides of it: between two slabs is a joint, and no stone reaches into that. It may lie before the end of one.
bool StoneOutline::is_low_at(float x, float y) const {
    struct Side { int across, down; } sides[8];
    const float left = std::floor(x), top = std::floor(y);
    bool is_known = false;
    int count = 0;
    for (const Rectangle& place : beside_) {
        const float west = x - place.right, east = place.left - x, north = y - place.bottom, south = place.top - y, off = std::max({west, east, north, south});
        if (off < 0) return true;
        if (off < kJoint && count < 8) {
            const Side side{(east >= 0) - (west >= 0), (south >= 0) - (north >= 0)};
            for (int i = 0; i < count; i++) {
                if (sides[i].across * side.across + sides[i].down * side.down < 0) return true;
            }
            sides[count++] = side;
        }
        is_known |= left + 1 > place.left && left < place.right && top + 1 > place.top && top < place.bottom;
    }
    // The height map has only whole pixels, and a joint of one between a stone and a slab is a wide one.
    const int rise = is_known ? 0 : rise_at(static_cast<int>(left), static_cast<int>(top));
    return rise > 0 && rise <= kHigh && !(rise & HeightMap::kHasFloor);
}

bool StoneOutline::begin(const Slab& slab, float& x, float& y) {
    slab_ = &slab;
    beside_.clear();
    for (const Rectangle& place : footing_.lying) {
        const Rectangle here{place.left - stands_.x, place.top - stands_.y, place.right - stands_.x, place.bottom - stands_.y};
        if (here.left < slab.right + kJoint && here.right > slab.left - kJoint && here.top < slab.bottom + kJoint && here.bottom > slab.top - kJoint) beside_.push_back(here);
    }
    x = slab.x, y = slab.y;
    if (!is_low_at(x, y)) return true;
    constexpr int kAcross = 7, kFew = 5;
    float all_x = 0, all_y = 0;
    int seen = 0;
    for (int i = 0; i < kAcross * kAcross; i++) {
        const float at_x = slab.left + (slab.right - slab.left) * (static_cast<float>(i % kAcross) + 0.5f) / kAcross, at_y = slab.top + (slab.bottom - slab.top) * (static_cast<float>(i / kAcross) + 0.5f) / kAcross;
        if (is_low_at(at_x, at_y) || GroundEdges::inside_of(slab, at_x, at_y) < 0.3f) continue;
        all_x += at_x, all_y += at_y, seen++;
    }
    if (seen < kFew) return false;
    x = all_x / static_cast<float>(seen), y = all_y / static_cast<float>(seen);
    return !is_low_at(x, y);
}

void StoneOutline::find(const GroundCast::Stone& stone, const GroundCast::Rings& ways, float* far) const {
    constexpr float kFree = 31, kLeast = 0.2f;
    const Slab& slab = *slab_;
    constexpr int kRays = GroundCast::kMostRays;
    const int rays = stone.count, fine = full_ ? 3 : 2;
    const float inner = full_ ? -0.18f : -0.35f;  // It hides all of the painted one, also where its rim runs straight from one ray to the next.
    float ends[kRays], most[kRays];
    const auto halve = [](float low, float high, auto&& is_in) {
        for (int step = 0; step < 5; step++) {
            const float middle = (low + high) / 2;
            (is_in(middle) ? low : high) = middle;
        }
        return (low + high) / 2;
    };
    // Whoever has laid something flat there has cut the stones beside it: how far one is free of that in this direction
    const auto cut_at = [&](int i, float from, float to) {
        constexpr float kStep = 0.5f;
        const auto is_free = [&](float there) { return !is_low_at(stone.x + ways.way_x[i] * there, stone.y + ways.way_y[i] * there); };
        for (float at = from + kStep; at < to + kStep; at += kStep) {
            if (!is_free(at)) return std::max(halve(at - kStep, at, is_free), kLeast);
        }
        return kFree;
    };
    for (int i = 0; i < rays; i++) {
        const float across = ways.way_x[i], down = ways.way_y[i];
        // Straight to its sides, and from there on to where the painted edge is.
        float reach = 40;
        for (int side = 0; side < slab.count; side++) {
            const float nearer = -(slab.sides[side].across * across + slab.sides[side].down * down);
            if (nearer > 0.01f) reach = std::min(reach, std::max(slab.sides[side].at(stone.x, stone.y), 0.0f) / nearer);
        }
        ends[i] = halve(std::max(reach - 2.2f, 0.4f), reach + 1.2f, [&](float at) { return GroundEdges::edge_of(slab, grit_, fine, stone.x + across * at, stone.y + down * at) > inner; });
        most[i] = cut_at(i, 0, ends[i]);
        ends[i] = std::min(ends[i], most[i]);
    }
    // It is worn: what the drawing has of teeth would flicker a few steps away.
    for (int i = 0; i < rays; i++) far[i] = std::min(std::max((ends[(i + rays - 1) % rays] + 2 * ends[i] + ends[(i + 1) % rays]) / 4, ends[i] - 0.15f), most[i]);
    // But where it is cut it has a corner, and the next direction ends a little further out, or that would stay bare.
    constexpr float kCorner = 1.3f;
    for (int i = 0; i < rays; i++) {
        if (most[i] < kFree || (most[(i + rays - 1) % rays] >= kFree && most[(i + 1) % rays] >= kFree)) continue;
        if (const float cut = cut_at(i, ends[i], ends[i] + kCorner); cut <= ends[i] + kCorner) far[i] = cut;
    }
}

}  // namespace beyond
