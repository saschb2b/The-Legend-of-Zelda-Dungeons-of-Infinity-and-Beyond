// A tree that stands on the crown of a wall (view/root_tree.h). Its trunk and the roots that leave it are one skin, they find the stems of the curtains below, and
// nothing hangs over the edge where something is on the wall. A root in the joints of a wall begins in one of them and ends in the other.
//
//   test_view_root_tree
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <numeric>
#include <string>
#include <tuple>
#include <vector>

#include "view/all_around.h"
#include "view/matter.h"
#include "view/relief.h"
#include "view/root_tree.h"
#include "view/wall_pictures.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

constexpr int kColumns = 24, kRows = 24, kBeside = 5;  // tiles of a room with a wall around it that is so many deep
constexpr WallFrame::Side kSides[] = {WallFrame::kNorth, WallFrame::kWest, WallFrame::kEast};
constexpr double kLong = 176;  // pixels along a wall
const char* const kNames[] = {"in the north", "", "in the west", "in the east"};

CellGrid make_room() {
    CellGrid grid;
    grid.width = kColumns + 2 * kRim, grid.height = kRows + 2 * kRim;
    for (int at = 0; at < grid.width * grid.height; at++) {
        const int column = at % grid.width - kRim, row = at / grid.width - kRim, out = std::max({kBeside - column, column - kColumns + 1 + kBeside, kBeside - row, row - kRows + 1 + kBeside});
        const bool is_inside = column >= 0 && row >= 0 && column < kColumns && row < kRows;
        grid.cells.push_back(static_cast<uint16_t>((out <= 0 ? kCellCover : out <= Walls::kDeep ? kCellWall | kCellCover | kCellUnder : kCellWall | kCellCover | kCellUnder | kCellRoof | kCellAbove) | (is_inside ? kCellInner : 0)));
    }
    return grid;
}

// A frame like that of a curtain, only as long as a wall
WallFrame frame_on(const Relief& relief, WallFrame::Side side) {
    constexpr double kFirst = (kRim + kBeside) * kTile, kLast = (kRim + kColumns - kBeside) * kTile, kSize = 32;
    const double x = side == WallFrame::kWest ? kFirst - kSize : side == WallFrame::kEast ? kLast : kFirst + kTile, y = side == WallFrame::kNorth ? kFirst - kSize : kFirst + kTile;
    WallFrame frame(side, static_cast<double>(relief.x) + x, static_cast<double>(relief.y) + y, kLong, kSize);
    check(frame.hang(*relief.walls_of(false)), std::string("there is a wall ") + kNames[side]);
    return frame;
}

Vector vector_of(const WallFrame::Place& place) { return {place.x, place.y, place.z}; }
Vector at(const Corner& corner) { return {static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; }
bool is_shade(const Corner& corner) { return static_cast<Matter::Kind>(corner.colour >> 24 & 31) == Matter::kShade; }

// Where a place is, as seen from the wall: so far along it and so far below its edge
class Seen {
public:
    explicit Seen(const WallFrame& frame) : first_(vector_of(frame.at(0, 0, 0))), along_(vector_of(frame.way(1, 0, 0))), low_(first_.z - vector_of(frame.at(0, 1, 0)).z) {}
    double along(const Vector& place) const { return dot(place - first_, along_); }
    double below(const Vector& place) const { return (first_.z - place.z) / low_; }

private:
    Vector first_, along_;
    double low_;
};

RootTree make_tree(int seed, bool fine, bool turned) {
    RootTree tree;
    tree.trunk = 86, tree.curtains = {{turned ? 120.0 : 16.0, turned}}, tree.holds = turned ? -36 : 36, tree.seed = seed, tree.fine = fine;
    return tree;
}

Corners build(const WallFrame& frame, const RootTree& tree) {
    Corners all;
    add_root_tree(frame, tree, all);
    all.erase(std::remove_if(all.begin(), all.end(), is_shade), all.end());
    return all;
}

// The pieces of which it is made: faces that have a corner at the same place belong together. Tells for each face the number of its piece.
std::vector<size_t> find_pieces(const Corners& corners) {
    std::vector<size_t> pieces(corners.size() / 4);
    std::iota(pieces.begin(), pieces.end(), size_t{0});
    const auto root_of = [&](size_t face) {
        while (pieces[face] != face) face = pieces[face] = pieces[pieces[face]];
        return face;
    };
    std::map<std::tuple<long, long, long>, size_t> places;
    for (size_t i = 0; i < corners.size(); i++) {
        const Vector place = at(corners[i]) * 200.0;
        const auto [found, is_new] = places.insert({{std::lround(place.x), std::lround(place.y), std::lround(place.z)}, i / 4});
        if (!is_new) pieces[root_of(i / 4)] = root_of(found->second);
    }
    for (size_t face = 0; face < pieces.size(); face++) pieces[face] = root_of(face);
    return pieces;
}

void test_tree(const WallFrame& frame) {
    constexpr int kSeeds = 24;
    const std::string where = kNames[frame.side()];
    const Seen seen(frame);
    const Vector north = unit(vector_of(frame.way(frame.way(1, 0, 0).y < 0 ? 1 : -1, 0, 0)));
    bool stands = true, one = true, hangs = true, finds = true, spreads = true, finite = true;
    double least = 9;
    size_t near = 0, far = 0;
    for (int seed = 0; seed < kSeeds; seed++) {
        for (const bool turned : {true, false}) {
            for (const bool fine : {true, false}) {
                const RootTree tree = make_tree(seed, fine, turned);
                const Corners all = build(frame, tree);
                (fine ? near : far) = std::max(fine ? near : far, all.size() / 4);
                const double curtain = tree.curtains[0].along, stone = tree.trunk + tree.holds;
                // The trunk at half of its height, and its foot
                double high = 0, foot[2] = {1e9, -1e9}, middle[2] = {1e9, -1e9};
                size_t top = 0;
                const Vector across = frame.side() == WallFrame::kNorth ? Vector{1, 0, 0} : unit(cross(north, {0, 0, 1}));
                const Vector stem = vector_of(frame.at(tree.trunk, 0, 0));
                for (size_t i = 0; i < all.size(); i++) {
                    const Vector place = at(all[i]);
                    finite = finite && std::isfinite(length(place)) && length(place) < 1e4;
                    const double up = -seen.below(place) * (stem.z - vector_of(frame.at(tree.trunk, 1, 0)).z), aside = dot(place - stem, across);
                    if (up > high) high = up, top = i / 4;
                    if (up > 12 && up < 40) middle[0] = std::min(middle[0], aside), middle[1] = std::max(middle[1], aside);
                    if (up > 2 && up < 7) foot[0] = std::min(foot[0], aside), foot[1] = std::max(foot[1], aside);
                    const double along = seen.along(place);
                    if (along < curtain - 3 || along > curtain + 35) hangs = hangs && seen.below(place) < kRootTreeHangs + 0.2;
                }
                stands = stands && std::fabs(high - tree.high) < 1.5;
                least = std::min(least, (foot[1] - foot[0]) / (middle[1] - middle[0]));
                spreads = spreads && middle[1] - middle[0] > 8 && least > 1.25;
                // From the top of its trunk one comes without a gap to where it holds a stone and to a stem of the curtain.
                const std::vector<size_t> pieces = find_pieces(all);
                double to_stone = 1e9, to_stem = 1e9;
                for (size_t i = 0; i < all.size(); i++) {
                    if (pieces[i / 4] != pieces[top]) continue;
                    to_stone = std::min(to_stone, std::fabs(seen.along(at(all[i])) - stone) + std::fabs(seen.below(at(all[i])) - kRootTreeHangs));
                    to_stem = std::min(to_stem, std::fabs(seen.below(at(all[i])) - 3.6) + std::fabs(std::clamp(seen.along(at(all[i])), curtain, curtain + 32) - seen.along(at(all[i]))));
                }
                // At the sides the one behind the trunk has a skin of its own.
                const bool is_behind = frame.side() != WallFrame::kNorth && (tree.holds > 0) == (frame.way(1, 0, 0).y < 0);
                one = one && (is_behind ? to_stem < 1 : frame.side() != WallFrame::kNorth ? to_stone < 2 : to_stem < 1 && to_stone < 2);
                // Each stem that it takes begins in it.
                for (const double wanted : {8.05, 19.9, 28.2}) {
                    const Vector place = vector_of(frame.at(curtain + (turned ? 32 - wanted : wanted), 3.6, 1));
                    finds = finds && std::any_of(all.begin(), all.end(), [&](const Corner& corner) { return length(at(corner) - place) < 1.9; });
                }
            }
        }
    }
    check(finite && stands, "a tree " + where + " stands as high over the crown as it should");
    check(spreads, "its foot is wider than its trunk before it reaches the ground: " + std::to_string(least));
    check(one, "the trunk and its roots are one skin");
    check(finds, "they go on in the stems of the curtain");
    check(hangs, "and beside that nothing of it hangs lower than " + std::to_string(static_cast<int>(kRootTreeHangs)) + " rows");
    check(near < 470 && far <= 150 && 2 * far < near, "close by it has " + std::to_string(near) + " faces at most, and far away " + std::to_string(far));
}

// Over a lamp, a crack or a door
void test_kept(const WallFrame& frame) {
    const Seen seen(frame);
    bool free = true, same = true, hangs = true;
    for (int seed = 0; seed < 24; seed++) {
        for (const bool fine : {true, false}) {
            RootTree tree = make_tree(seed, fine, false);
            const auto count = [&](double from, double to) {
                const Corners all = build(frame, tree);
                return std::count_if(all.begin(), all.end(), [&](const Corner& corner) { return seen.along(at(corner)) > from && seen.along(at(corner)) < to && seen.below(at(corner)) > 0.5; });
            };
            hangs = hangs && count(112, 132) > 0;
            tree.kept = {{94, 130}};
            free = free && count(94, 130) == 0;
            tree.kept = {{48, 176}};
            free = free && count(48, 176) == 0;
            const Corners all = build(frame, tree);
            same = same && std::any_of(all.begin(), all.end(), [&](const Corner& corner) { return std::fabs(seen.along(at(corner)) - 122) < 4; });
        }
    }
    check(hangs && free, std::string("where something is on the wall ") + kNames[frame.side()] + ", nothing hangs over its edge");
    check(same, "but the root that holds the stone still goes there");
}

// Two curtains on the same side of it: one root goes behind the other one, and all of both is there.
void test_two(const WallFrame& frame) {
    bool finds = true;
    double longest = 0;
    size_t most = 0;
    for (int seed = 0; seed < 24; seed++) {
        for (const bool fine : {true, false}) {
            for (const bool is_left : {true, false}) {
                RootTree tree;
                tree.trunk = is_left ? 136 : 40, tree.seed = seed, tree.fine = fine;
                for (const double far : {15.0, 79.0}) tree.curtains.push_back({is_left ? tree.trunk - far - 32 : tree.trunk + far, seed % 2 == 0});
                const Corners all = build(frame, tree);
                if (fine) most = std::max(most, all.size() / 4);
                for (size_t face = 0; face + 3 < all.size(); face += 4) {
                    double high = 0;
                    for (size_t k = 0; k < 4; k++) high = std::max(high, static_cast<double>(all[face + k].z));
                    if (high > vector_of(frame.at(0, 0, 0)).z + 6) continue;  // of the trunk
                    for (size_t k = 0; k < 4; k++) longest = std::max(longest, length(at(all[face + k]) - at(all[face + (k + 1) % 4])));
                }
                for (const RootTree::Curtain& curtain : tree.curtains) {
                    // Seen from the trunk the stems of a curtain that is turned are others.
                    const bool is_other = is_left == curtain.turned;
                    for (const double wanted : {is_other ? 3.9 : 8.05, is_other ? 12.2 : 19.9, is_other ? 24.05 : 28.2}) {
                        const Vector place = vector_of(frame.at(curtain.along + (curtain.turned ? 32 - wanted : wanted), 3.6, 1));
                        finds = finds && std::any_of(all.begin(), all.end(), [&](const Corner& corner) { return length(at(corner) - place) < 1.9; });
                    }
                }
            }
        }
    }
    check(finds && longest < 14, std::string("with two curtains on one side of a trunk ") + kNames[frame.side()] + " none of its roots is lost below another one: a face is " + std::to_string(longest) + " long at most");
    check(most < 560, "and it has " + std::to_string(most) + " faces at most");
}

// An eye that goes around it sees the trunk of one at a side from behind.
void test_back(const WallFrame& frame) {
    const auto looks_north = [&](const Corners& all) {
        const double top = vector_of(frame.at(0, 0, 0)).z;
        return std::any_of(all.begin(), all.end(), [&](const Corner& corner) { return static_cast<double>(corner.z) > top + 20 && (corner.colour >> 8 & 255) < 64; });
    };
    const Corners before = build(frame, make_tree(3, true, false));
    AllAround::set(true);
    const Corners around = build(frame, make_tree(3, true, false));
    AllAround::set(false);
    check(!looks_north(before) && looks_north(around), std::string("a trunk ") + kNames[frame.side()] + " has a back for an eye that goes around it");
}

void test_joint(const WallFrame& frame) {
    const Seen seen(frame);
    const Vector out = vector_of(frame.way(0, 0, 1)), wall = vector_of(frame.at(0, 0, 0));
    bool begins = true, flat = true, finite = true;
    size_t near = 0, far = 0;
    for (int seed = 0; seed < 40; seed++) {
        for (const bool fine : {true, false}) {
            for (const JointRoot& root : {JointRoot{20, 6, 62, 17, seed, fine}, JointRoot{120, 9, 84, 22, seed, fine}}) {
                Corners all;
                add_joint_root(frame, root, all);
                (fine ? near : far) = std::max(fine ? near : far, all.size() / 4);
                double first = 1e9, last = 1e9;
                for (const Corner& corner : all) {
                    const double along = seen.along(at(corner)), below = seen.below(at(corner)), high = dot(at(corner) - wall, out);
                    first = std::min(first, std::hypot(along - root.along, below - root.down)), last = std::min(last, std::hypot(along - root.to_along, below - root.to_down));
                    flat = flat && high > -0.1 && high < 2.4;
                    finite = finite && along > std::min(root.along, root.to_along) - 4 && along < std::max(root.along, root.to_along) + 4 && below > 0 && below < 32;
                }
                begins = begins && first < 1.2 && last < 1.2;
            }
        }
    }
    check(begins, std::string("a root on the wall ") + kNames[frame.side()] + " comes out of one joint and goes back into another");
    check(flat && finite, "and lies flat on it on its way");
    check(near <= 40 && far <= 24, "with few faces: " + std::to_string(near) + " and " + std::to_string(far));
}

}  // namespace

int main() {
    const Relief relief = build_relief(make_room(), {}, false);
    for (const WallFrame::Side side : kSides) {
        const WallFrame frame = frame_on(relief, side);
        test_tree(frame);
        test_kept(frame);
        test_two(frame);
        if (side != WallFrame::kNorth) test_back(frame);
        test_joint(frame);
    }
    return result();
}
