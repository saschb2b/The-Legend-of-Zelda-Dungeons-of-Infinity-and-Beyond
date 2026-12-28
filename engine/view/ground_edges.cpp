#include "view/ground_edges.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace beyond {

constexpr int kAround = 2;  // pixels outside of a stone in which one wants to know how far it is
constexpr float kNowhere = -9;

GroundEdges::GroundEdges(const GroundPlan& ground, const Grit& grit, int fine, std::vector<Slab> slabs)
    : ground_(ground), grit_(grit), fine_(fine), texels_(ground.width() * fine), slabs_(std::move(slabs)), near_rows_(static_cast<size_t>(ground.height() / kBand)) {
    // Nobody wants to go through all slabs of a room for a few rows.
    const int bands = static_cast<int>(near_rows_.size());
    for (const bool is_laid : {false, true}) {  // Those that lie over others come last.
        for (size_t number = 0; number < slabs_.size(); number++) {
            const Slab& slab = slabs_[number];
            if (slab.count == 0 || GroundStyle::is_laid(slab.ground) != is_laid) continue;
            const int first = std::max(static_cast<int>(slab.top - kAround - 1) / kBand, 0), last = std::min(static_cast<int>(slab.bottom + kAround + 1) / kBand, bands - 1);
            for (int band = first; band <= last; band++) near_rows_[static_cast<size_t>(band)].push_back(static_cast<int>(number));
        }
    }
}

void GroundEdges::find(int top, int bottom) {
    first_ = top;
    edges_.assign(static_cast<size_t>(texels_ * (bottom - top)), kNowhere);
    seconds_.assign(edges_.size(), kNowhere);
    owners_.assign(edges_.size(), -1);
    for (const int number : near_rows_[static_cast<size_t>(top / (kBand * fine_))]) find(number, top, bottom);
    // Two that would lie over each other share the place, with a joint between them.
    float gaps[GroundStyle::kKinds];
    for (int kind = 0; kind < GroundStyle::kKinds; kind++) gaps[kind] = style_of(kind).joint.gap;
    for (size_t i = 0; i < edges_.size(); i++) {
        if (owners_[i] >= 0) edges_[i] = std::min(edges_[i], (edges_[i] - seconds_[i]) * 0.5f - gaps[slabs_[static_cast<size_t>(owners_[i])].ground]);
    }
}

// Of one slab
void GroundEdges::find(int number, int top, int bottom) {
    constexpr float kFurthest = 2.4f;  // pixels from its edge, where no joint is darker or lighter any more
    constexpr float kJoint = 0.5f;     // around one that lies over others
    const Slab& slab = slabs_[static_cast<size_t>(number)];
    const float fine = static_cast<float>(fine_), step = 1 / fine;
    const auto middle_of = [&](int texel) { return (static_cast<float>(texel) + 0.5f) * step; };  // in pixels
    const int from_y = std::max(static_cast<int>((slab.top - kAround) * fine), top), to_y = std::min(static_cast<int>((slab.bottom + kAround) * fine) + 1, bottom);
    const int from_x = std::max(static_cast<int>((slab.left - kAround) * fine), 0), to_x = std::min({static_cast<int>((slab.right + kAround) * fine) + 1, texels_, from_x + Grit::kSide});
    if (from_y >= to_y || from_x >= to_x) return;
    const GroundStyle& style = style_of(slab.ground);
    const float wobble = style.shape.wobble, furthest = -kFurthest - 2.2f * wobble, round = slab.round, at_x = middle_of(from_x);
    const bool is_course = style.laying.way == GroundStyle::kCourses || style.laying.whole, is_laid = GroundStyle::is_laid(slab.ground);
    float mores[Slab::kMost], ways[Slab::kMost];  // of every side: how much further inside of it the next texel is, and how many of them make a pixel
    for (int i = 0; i < slab.count; i++) {
        mores[i] = slab.sides[i].across * step;
        ways[i] = std::fabs(mores[i]) > 0.001f ? 1 / mores[i] : 0;
    }
    float least[Grit::kSide], outside[Grit::kSide];
    for (int y = from_y; y < to_y; y++) {
        const float at_y = middle_of(y);
        // How far inside of each side the row begins, and which part of the row is near enough to the stone
        float starts[Slab::kMost], first = 0, last = static_cast<float>(to_x - from_x - 1);
        for (int i = 0; i < slab.count; i++) {
            const float start = starts[i] = slab.sides[i].at(at_x, at_y), end = (furthest - start) * ways[i];
            if (ways[i] > 0) first = std::max(first, end);
            else if (ways[i] < 0) last = std::min(last, end);
            else if (start < furthest) last = -1;
        }
        if (first > last) continue;
        const int skipped = static_cast<int>(first), count = static_cast<int>(last) + 1 - skipped, from = from_x + skipped;
        // A side that is further away all along the row than another one, and than the round corners, has nothing to say there.
        const float before = static_cast<float>(skipped), behind = static_cast<float>(count - 1);
        float nearest = 1000;
        for (int i = 0; i < slab.count; i++) starts[i] += mores[i] * before, nearest = std::min(nearest, starts[i] + std::max(mores[i] * behind, 0.0f));
        nearest = std::max(nearest, round);
        std::fill_n(least, count, nearest);
        bool has_corner = false;
        for (int i = 0; i < slab.count; i++) {
            const float more = mores[i], low = starts[i] + std::min(more * behind, 0.0f);
            if (low >= nearest) continue;
            for (int x = 0; x < count; x++) least[x] = std::min(least[x], starts[i] + more * static_cast<float>(x));  // no sum: so four of them can be found at once
            has_corner = has_corner || low < round;
        }
        if (has_corner) {
            std::fill_n(outside, count, 0.0f);
            int sides = 0;
            for (int i = 0; i < slab.count; i++) {
                const float more = mores[i];
                // Only that part of the row where it is nearer than that
                float begin = 0, stop = behind;
                if (ways[i] > 0) stop = std::min(stop, (round - starts[i]) * ways[i]);
                else if (ways[i] < 0) begin = std::max(begin, (round - starts[i]) * ways[i]);
                else if (starts[i] >= round) continue;
                if (begin > stop) continue;
                sides++;
                for (int x = static_cast<int>(begin); x <= static_cast<int>(stop); x++) {
                    const float over = std::max(round - starts[i] - more * static_cast<float>(x), 0.0f);
                    outside[x] += over * over;
                }
            }
            // One alone is a straight edge.
            for (int x = 0; sides > 1 && x < count; x++) {
                if (outside[x] > 0) least[x] = std::min(round - std::sqrt(outside[x]), least[x]);
            }
        }
        const float* const wide = grit_.row(Grit::kWide, from + slab.grit_x, y + slab.grit_y);
        const float* const rough = grit_.row(Grit::kRough, from + slab.grit_y, y + slab.grit_x);
        const uint8_t* const grounds = &ground_.grounds[static_cast<size_t>(y / fine_ * ground_.width())];
        const size_t start = place_of(from, y);
        float *const edges = &edges_[start], *const seconds = &seconds_[start];
        int* const owners = &owners_[start];
        int column = from / fine_, part = from % fine_;
        for (int x = 0; x < count; x++) {
            const uint8_t ground = grounds[column];
            if (++part == fine_) part = 0, column++;
            const float own = least[x] + (wide[x] + 0.45f * rough[x]) * wobble;
            // It lies on the rock of the mines, and among the stones of the village.
            if (is_laid && own > -kJoint && owners[x] >= 0 && !style_of(slabs_[static_cast<size_t>(owners[x])].ground).outdoors) {
                edges[x] = seconds[x] = kNowhere, owners[x] = -1;
            }
            if (own <= seconds[x]) continue;
            // A row of stones goes on below whatever else lies there, and ends at its edge.
            if (ground != slab.ground && (is_course || style_of(ground).laying.whole)) continue;
            const bool is_same = owners[x] >= 0 && slabs_[static_cast<size_t>(owners[x])].piece == slab.piece;
            if (own > edges[x]) {
                if (!is_same) seconds[x] = edges[x];
                edges[x] = own;
                owners[x] = number;
            } else if (!is_same) {
                seconds[x] = own;
            }
        }
    }
}

float GroundEdges::inside_of(const Slab& slab, float x, float y) {
    float least = 1000, outside = 0;
    int sides = 0;
    for (int i = 0; i < slab.count; i++) {
        const float inside = slab.sides[i].at(x, y);
        least = std::min(least, inside);
        if (inside < slab.round) outside += (slab.round - inside) * (slab.round - inside), sides++;
    }
    return sides > 1 ? std::min(slab.round - std::sqrt(outside), least) : least;
}

float GroundEdges::edge_of(const Slab& slab, const Grit& grit, int fine, float x, float y) {
    const int column = static_cast<int>(std::floor(x * static_cast<float>(fine))), row = static_cast<int>(std::floor(y * static_cast<float>(fine)));
    const float wide = *grit.row(Grit::kWide, column + slab.grit_x, row + slab.grit_y), rough = *grit.row(Grit::kRough, column + slab.grit_y, row + slab.grit_x);
    return inside_of(slab, x, y) + (wide + 0.45f * rough) * style_of(slab.ground).shape.wobble;
}

}  // namespace beyond
