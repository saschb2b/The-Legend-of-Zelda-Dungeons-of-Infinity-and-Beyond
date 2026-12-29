// Walls that are the rock itself (crags.h), as part of those of a room (wall_courses.h).
#include <algorithm>
#include <cmath>
#include <utility>

#include "view/chance.h"
#include "view/crags.h"
#include "view/wall_courses.h"
#include "view/wall_stones.h"
#include "view/walls.h"

namespace beyond {

namespace {
constexpr double kUpwards = 0.92, kSideways = 0.38;  // of what stands out from a slope
constexpr double kJoint = 16;                        // pixels that the shader makes of what is from one joint to the next (stone_shaders.h)
double mix(double a, double b, double part) { return a + (b - a) * part; }
int whole(double at) { return static_cast<int>(std::floor(at)); }

// The rows of the game's drawings, from the top down: around the village and in caves, below an upper floor, and where one looks at a low wall
// from behind
constexpr Crag::Row kCliff[] = {{13.5, 16, 0.80, 3.6, 1, 4}, {9.5, 8.6, 0.66, 2.8, 1.4, 4}, {8, 8, 0.60, 2.6, 1, 4, true}, {8.5, 8, 0.50, 2.0, 0.6, 2.8}, {8.5, 8, 0.40, 1.6, 0, 1.6, true}};
// Under the same crest, the village cliffs have long shelves broken by smaller stones. Let the joints wander across rows
// and vary how far the stones jut out, so the shade between them does not repeat in little wedges.
constexpr Crag::Row kVillage[] = {kCliff[0], {9.5, 11.4, 0.56, 2.4, 1.4, 4, false, 1.9, 0.17}, {8, 9.2, 0.55, 1.65, 1, 4, true, 2.1, 0.20},
                                  {8.5, 12.6, 0.45, 2.25, 0.6, 2.8, false, 1.7, 0.12}, {8.5, 9.5, 0.40, 1.2, 0, 1.6, true, 1.8, 0.18}};
constexpr Crag::Row kBelow[] = {{8, 8.4, 0.60, 2.0, 1, 4}, {8, 8, 0.55, 2.0, 0.6, 3, true}, {8, 8, 0.45, 1.8, 0, 2}, {8, 8, 0.45, 1.6, 0, 1.4, true}};
constexpr Crag::Row kFromBehind[] = {{12, 15, 0.70, 3.0, 1, 4}, {10, 9, 0.60, 2.4, 1, 3.4, true}, {10, 9, 0.50, 2.0, 0, 2.6}};
template <int kCount>
constexpr Crag::Pattern all_of(const Crag::Row (&rows)[kCount]) { return {rows, kCount}; }
constexpr Crag::Pattern kVillageCliff = all_of(kVillage);
constexpr Crag::Pattern kPatterns[] = {all_of(kCliff), all_of(kBelow), all_of(kFromBehind)};
const Crag::Pattern& pattern_of(WallPart part, bool is_tall) { return kPatterns[part == WallPart::kLow ? 2 : part == WallPart::kLower && !is_tall ? 1 : 0]; }

// Where the light comes from in those drawings: along the wall, out of it, and up
constexpr Vector kLight{-0.50, 0.42, 0.76};
constexpr double kOfEdges = 3.4;  // the lightest tone of a broken edge
}  // namespace

// Low walls are slopes, which one sees from above. A tall wall has two halves with a picture each. They are one rock, or if there is something
// else on one of them, a rock for each.
Crag::Wall WallCourses::crag_of(const Run& run, bool whole_wall) const {
    const double lower = whole_wall ? 0 : run.lower, upper = whole_wall ? 1 : run.upper, all = std::hypot(run.lean, run.high);
    const auto end_of = [&](const End& end, double at, double way) {
        const double moves = (end.kind == End::kInner ? run.other : end.kind == End::kOuter ? -run.other : end.slant * run.high) * way / all;
        return Crag::End{at + moves * all * lower, moves, end.kind == End::kInner ? Crag::kInner : end.kind == End::kOuter ? Crag::kOuter : Crag::kFlat};
    };
    Crag::Wall wall;
    wall.first = end_of(run.first, run.from, -1);
    wall.last = end_of(run.last, run.to, 1);
    wall.begins = all * lower;
    wall.tall = all * (upper - lower);
    wall.all = all;
    wall.pattern = run.cliff ? &kVillageCliff : &pattern_of(run.part, run.lower > 0 || run.upper < 1);
    // The lower half knows nothing of the top.
    wall.top = run.far > 0 ? run.far - run.lean : whole_wall && run.upper < 1 ? Walls::kReach * kTile - Walls::kCut - run.lean : 0;
    // Whoever looks along that edge sees nothing but its splinters.
    wall.ragged = run.way == kEast || run.way == kWest ? 0 : 1;
    wall.sideways = run.part == WallPart::kLow ? kSideways : 1;
    wall.seed = whole(run.line) * 4 + run.way;
    return wall;
}

WallCourses::Node WallCourses::node_of(const Run& run, const Crag::Wall& wall, const Crag::Point& point) {
    const double part = (wall.begins + point.up) / std::hypot(run.lean, run.high), risen = std::clamp(point.up / wall.tall, 0.0, 1.0);
    const bool slope = wall.sideways < 1 && !(point.out < 0 && point.up > wall.tall - 1e-6);  // its top is level
    Node node;
    node.along = point.along;
    node.back = run.lean * part - point.out * (slope ? kSideways : 1);
    node.z = run.high * part + point.raised + (slope ? point.out * kUpwards : 0);
    node.open = (wall.sideways < 1 ? 0.62 + 0.38 * risen : 0.50 + 0.50 * std::sqrt(risen)) * point.open;
    node.across = std::min(point.joint / kJoint, 0.5);
    return node;
}

// The way that a flat face looks: along the wall, out of it, and up
Vector WallCourses::normal_of(const std::vector<Node>& face) {
    Vector normal;
    for (size_t i = 0; i < face.size(); i++) {
        const Node &a = face[i], &b = face[(i + 1) % face.size()];
        normal = normal + cross(Vector{b.along, -b.back, b.z}, Vector{a.along, -a.back, a.z});
    }
    return normal;
}

// What of such a face lies between two places along the wall, and in this half of it
void WallCourses::put_flat(const Run& run, const Stone& stone, std::vector<Node>& face, bool top, bool plain, double from, double to, std::vector<Corner>& corners) const {
    const auto keep = [&](const auto& left) {
        size_t inside = 0;
        for (const Node& node : face) inside += left(node) >= 0;
        if (inside == face.size()) return;
        std::vector<Node> kept;
        for (size_t i = 0; i < face.size() && inside; i++) {
            const Node &here = face[i], &next = face[(i + 1) % face.size()];
            const double own = left(here), other = left(next);
            if (own >= 0) kept.push_back(here);
            if ((own >= 0) == (other >= 0)) continue;
            const double part = own / (own - other);
            kept.push_back({mix(here.along, next.along, part), mix(here.back, next.back, part), mix(here.z, next.z, part), here.normal + (next.normal - here.normal) * part, mix(here.open, next.open, part),
                            mix(here.across, next.across, part), mix(here.up, next.up, part)});
        }
        face = std::move(kept);
    };
    Vector normal = normal_of(face);
    if (length(normal) < 1e-6) return;
    normal = unit(normal);
    for (Node& node : face) node.normal = grid_.snows ? unit(normal + node.normal) : normal;
    keep([&](const Node& node) { return node.along - from; });
    keep([&](const Node& node) { return to - node.along; });
    if (run.lower > 0) keep([&](const Node& node) { return node.z - run.high * run.lower; });
    if (run.upper < 1) keep([&](const Node& node) { return run.high * run.upper - node.z; });
    for (size_t at = 1; at + 1 < face.size(); at += 2) {
        for (const size_t which : {size_t{0}, at, at + 1, std::min(at + 2, face.size() - 1)}) corners.push_back(corner(run, top ? stone.top : stone.front, stone.lit, face[which], plain));
    }
}

// The two halves of a tall wall and its top are built one after the other for all walls in a row of tiles. They have the same lumps.
const std::vector<Crag::Lump>& WallCourses::lumps_of(const Run& run, const Crag::Wall& wall, double from, double to) const {
    constexpr size_t kMost = 28;
    for (const Rock& rock : rocks_) {
        if (rock.from == from && rock.to == to && rock.wall == wall) return rock.lumps;
    }
    if (rocks_.size() < kMost) rocks_.emplace_back();
    Rock& rock = rocks_[next_rock_];
    next_rock_ = (next_rock_ + 1) % kMost;
    rock = {wall, from, to, Crag::build(wall, from, to)};
    if (run.way == kEast || run.way == kWest) {
        // Along such a wall those that are closer to the viewer hide the others.
        const auto near = [&](const Crag::Lump& lump) { return lump.along * 0.559 + lump.up * run.high / std::hypot(run.lean, run.high) * 0.829; };
        std::stable_sort(rock.lumps.begin(), rock.lumps.end(), [&](const Crag::Lump& a, const Crag::Lump& b) { return near(a) < near(b); });
    }
    return rock.lumps;
}

void WallCourses::add_rock(const Run& run, const Crag::Wall& wall, bool on_top, double from, double to, std::vector<Corner>& corners) const {
    const WallStones::Spot tops = WallStones::colour(WallStones::kOfTops);
    const double all = std::hypot(run.lean, run.high), low = all * run.lower - wall.begins, high = all * run.upper - wall.begins;
    std::vector<Node> nodes;
    // The broken edge along the top comes with that, after what lies behind it, or the level part would hide it.
    for (const bool behind : {true, false}) {
        if (behind && !on_top) continue;
        for (const Crag::Lump& lump : lumps_of(run, wall, from, to)) {
            if (lump.most <= from || lump.least >= to || lump.up < low - Crag::kReach || lump.up > high + Crag::kReach) continue;
            Stone stone;
            stone.lit = 0.985 - 0.19 * chance(lump.number, wall.seed, 99);
            stone.top = {tops.x + 0.5 + static_cast<double>(kRoof), tops.y + 0.5};
            Stone::Colour tones[kTones];
            for (int tone = 0; tone < kTones && !on_top; tone++) tones[tone] = colour_of(run, lump.along, tone);
            for (const Crag::Face& face : lump.faces) {
                if (face.is_edge != on_top || face.is_top != behind) continue;
                nodes.clear();
                for (int i = face.first; i < face.first + face.count; i++) {
                    const Crag::Point& point = lump.points[static_cast<size_t>(i)];
                    nodes.push_back(node_of(run, wall, point));
                    if (grid_.snows && !on_top) {
                        // Snow rounds off the shoulder of a stone. Carry the slope across the small faces that meet there.
                        const Vector out{point.along - lump.along, point.out + 1, point.up - lump.up};
                        nodes.back().normal = unit(out) * 0.85;
                    }
                    // It is worn.
                    if (on_top) nodes.back().up = behind ? 0.5 + std::max(-point.out - 1.0, 0.0) / 38 : point.raised > 0.3 ? 0.5 : 0.42;
                }
                const Vector normal = normal_of(nodes);
                if (length(normal) < 1e-6) continue;
                // The broken edge along the top catches the light like the first ledge.
                const double light = on_top ? kOfEdges : lump.row->light;
                const int tone = std::clamp(static_cast<int>(std::lround(mix(lump.row->dark, light, (dot(unit(normal), kLight) - 0.10) / 0.72))), 0, kTones - 1);
                // It is drawn with the tops, whose picture has no pixel of the wall.
                if (!behind) stone.front = !on_top ? tones[tone] : on_top_of(tone > 3 ? WallStones::kOfEdges : tone > 2 ? WallStones::kOfCrests : WallStones::kOfTops);
                put_flat(run, stone, nodes, behind, true, from, to, corners);
            }
        }
    }
}

// Beside a way through a low wall one sees the end of it.
void WallCourses::add_flanks(const Run& run, const WallCourse& course, double from, double to, std::vector<Corner>& corners) const {
    for (const bool last : {false, true}) {
        const End& end = last ? run.last : run.first;
        const double along = last ? run.to : run.from, way = last ? 1 : -1;
        if (end.kind != End::kUpright || end.slant != 0 || along < from || along > to) continue;
        const Vector normal{way, 0, 0};
        Stone stone;
        stone.front = colour_of(run, along - way * kTile / 2.0, course.front);
        for (const Node& node : {Node{along, 0, 0, normal, 0.4}, Node{along, run.lean, 0, normal, 0.4}, Node{along, run.lean, run.high, normal, 0.7}, Node{along, run.lean, run.high, normal, 0.7}}) {
            corners.push_back(corner(run, stone.front, stone.lit, node, true));
        }
    }
}

// Rock wherever the drawing has nothing but the wall. All else that it has there stays flat.
void WallCourses::add_crag(const Run& run, const WallCourse& course, bool on_top, double from, double to, std::vector<Corner>& corners) const {
    const double grid_from = run.way == kEast || run.way == kWest ? grid_.y : grid_.x;
    if (run.part == WallPart::kLow && !on_top) add_flanks(run, course, from, to, corners);
    // The other half of a tall wall
    Run other = run;
    const bool has_other = run.lower > 0 || run.upper < 1;
    other.storey = run.lower > 0 ? CellGrid::kLower : CellGrid::kUpper;
    other.deep = run.lower > 0 ? 0 : Walls::kDeep;
    enum Shows { kNothing, kThis, kBoth };
    const auto look_at = [&](int tile) { return !is_plain(run, tile) ? kNothing : has_other && !is_plain(other, tile) ? kThis : kBoth; };
    const int first = whole((run.from - grid_from) / kTile + 1e-3), last = whole((run.to - grid_from) / kTile - 1e-3);
    for (int tile = first, stops = first; tile <= last; tile = stops) {
        const Shows shows = look_at(tile);
        while (stops <= last && look_at(stops) == shows) stops++;
        Crag::Wall wall = crag_of(run, shows == kBoth);
        if (tile > first) wall.first = {grid_from + tile * kTile};
        if (stops <= last) wall.last = {grid_from + stops * kTile};
        if (shows != kNothing) add_rock(run, wall, on_top, from, to, corners);
        for (int at = tile; at < stops && shows == kNothing && !on_top; at++) {
            const double begins = grid_from + at * kTile;
            std::vector<Node> nodes;
            for (const auto& [across, up] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 1}}) nodes.push_back(node_of(run, wall, {begins + across * kTile, up * wall.tall}));
            put_flat(run, {}, nodes, false, false, from, to, corners);
        }
    }
}

}  // namespace beyond
