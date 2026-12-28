// The trees that have grown on what is left of the ancient ruins (storey_ruins.h). The game shows curtains of roots on the walls below, and those have to come from
// something: from one tree each, or from one for two that hang close to each other. With a tree over every single one they would stand there like a fence.
#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

#include "view/corner_light.h"
#include "view/paint_box.h"
#include "view/storey_ruins.h"

namespace beyond {

namespace {

using Run = UpperStorey::Run;
using Taken = Ruins::Taken;

constexpr double kNever = std::numeric_limits<double>::infinity();
constexpr double kCurtain = 32;  // so wide and so tall is the picture of one
constexpr double kTrunk = 7, kFoot = 10;  // half of what a trunk takes, and its foot with the roots that go down into the soil

double way_to(double from, double to, double place) { return std::max({from - place, place - to, 0.0}); }
bool overlap(double from, double to, const Taken& one) { return one.from < to && one.to > from; }

// All of a wall as one drawing, whose rows are those of the curtains on it
WallFrame frame_on(const Run& run, double across, double end) {
    const double top = across - kCurtain / 2, wide = end - run.from;
    return run.side == WallFrame::kNorth ? WallFrame(run.side, run.from, top, wide, kCurtain) : WallFrame(run.side, top, run.from, wide, kCurtain);
}
// Where a place of the room is on that
double along_of(const WallFrame& frame, double place) {
    return frame.side() == WallFrame::kNorth ? place - frame.left() : frame.side() == WallFrame::kEast ? place - frame.top() : frame.top() + frame.wide() - place;
}

}  // namespace

// How far it is along a wall at a side to the nearest one behind it that is cut low: the ground sinks to that, and a tree would stand on its toes there.
double Ruins::way_to_low(const Run& run, double place) const {
    constexpr double kFar = 48, kAside = 32;
    if (run.side == WallFrame::kNorth) return kFar;
    double least = kFar;
    for (double along = -kFar; along <= kFar; along += kTile) {
        for (double out = kTile / 2; out < kAside; out += kTile) {
            if (plan.tile_at(run.at + (run.side == WallFrame::kWest ? -out : out), place + along) == RoomPlan::kLow) least = std::min(least, std::fabs(along));
        }
    }
    return least;
}

// What speaks against a place for the trunk of a tree with these curtains. It stands beside them, rather between two, and best where it can hold the last stone at
// the breach. Nothing of it is over a door. Another place has only so much against it: with more than that here nobody asks for the rest.
double Ruins::against_tree(const Run& run, double place, const Taken& first, const Taken& last, double least) const {
    constexpr double kBest = 14, kCorner = 26, kAway = 10, kHoldsFrom = 18, kHoldsTo = 36, kSunk = 44;
    const double from = std::min(place - kTrunk, first.from), to = std::max(place + kTrunk, last.to);  // so far its roots run
    const double away = std::min(way_to(first.from, first.to, place), way_to(last.from, last.to, place));
    double against = 0.6 * std::fabs(away - kBest);
    if (place > first.to && place < last.from) against -= 10;
    if (std::min(place - run.from, run.to - place) < kCorner) against += 6;
    for (const Taken& one : taken) {
        if (!one.is_on(run) || one.what == Taken::kCrack) continue;
        const double way = way_to(one.from, one.to, place);
        const bool is_own = one.from >= first.from && one.to <= last.to && one.what == Taken::kTree;
        const bool is_passed = !is_own && overlap(from, to, one);
        if (one.what == Taken::kFirm && way < kAway) return kNever;
        if (one.what == Taken::kTree && way < kTrunk) return kNever;
        if (one.what == Taken::kPillar && way < kTrunk - 1) return kNever;
        if (one.what == Taken::kLight && way < kAway) against += 12;
        if (is_passed) against += one.what == Taken::kPillar ? 12 : one.what == Taken::kFirm || one.what == Taken::kTree ? 30 : 0;
    }
    for (const Tree& other : trees) {
        if (other.is_on(run) && from < other.to + kAway && to > other.from - kAway) return kNever;
    }
    if (is_in_breach(run)) {
        const double way = way_to(breach.from, breach.to, place);
        if (way < kTrunk + 1 || (from < breach.to && to > breach.from)) return kNever;
        if (way < kHoldsTo && !(place > breach.to ? overlap(breach.to, place, first) : overlap(place, breach.from, last))) against -= way > kHoldsFrom ? 20 : 8;
    }
    return against < least ? against + 24 * (1 - eased(way_to_low(run, place) / kSunk)) : against;
}

void Ruins::plant_trees(const Walls& walls, uint32_t dice) {
    constexpr double kTogether = 80, kCorner = 16, kStep = 2, kBeside = 4, kHigh = 46, kHighAside = 138;
    for (const Run& run : runs) {
        std::vector<Taken> hung;
        std::copy_if(taken.begin(), taken.end(), std::back_inserter(hung), [&](const Taken& one) { return one.what == Taken::kTree && one.is_on(run); });
        std::sort(hung.begin(), hung.end(), [](const Taken& a, const Taken& b) { return a.from < b.from; });
        const double end = run.ends == 0 ? run.to - UpperStorey::kFades : run.to;
        for (size_t i = 0; i < hung.size();) {
            const Taken& first = hung[i];
            // Where the wall has fallen between two curtains, each needs its own tree on its side of the light.
            const bool together = i + 1 < hung.size() && hung[i + 1].from - first.to < kTogether;
            const bool split = together && is_in_breach(run) && first.to <= breach.from && hung[i + 1].from >= breach.to;
            const Taken& last = together && !split ? hung[i + 1] : first;
            i += &last == &first ? 1 : 2;
            double least = kNever, trunk = 0;
            for (double place = run.from + kCorner; place <= end - kCorner; place += kStep) {
                const double against = against_tree(run, place, first, last, least);
                if (against < least) least = against, trunk = place;
            }
            if (least == kNever) continue;
            Tree tree{run.side, run.at, trunk, std::min(trunk - kFoot, first.from), std::max(trunk + kFoot, last.to), frame_on(run, first.across, end), {}};
            // `along` goes to the north on a wall in the west.
            const auto begin_of = [&](const Taken& one) { return along_of(tree.frame, run.side == WallFrame::kWest ? one.to : one.from); };
            if (!tree.frame.hang(walls, begin_of(first) + kBeside, Walls::kDeep * kTile)) continue;
            tree.frame.gather();
            tree.frame.set_back();
            const auto add = [&](const Taken& one) { tree.body.curtains.push_back({begin_of(one), (std::lround((one.from + one.across - kCurtain / 2) / kCurtain) & 1) != 0}); };
            const bool is_last_nearer = way_to(last.from, last.to, trunk) < way_to(first.from, first.to, trunk);
            add(is_last_nearer ? last : first);
            if (&last != &first) add(is_last_nearer ? first : last);
            tree.body.trunk = along_of(tree.frame, trunk);
            tree.body.high = run.side == WallFrame::kNorth ? kHigh : kHighAside;
            tree.body.seed = static_cast<int>(dice % 997) * 7 + static_cast<int>(trunk + run.at);
            for (const Taken& one : taken) {
                const double begin = along_of(tree.frame, run.side == WallFrame::kWest ? one.to : one.from);
                if (one.is_on(run) && (one.what == Taken::kFirm || one.what == Taken::kLight)) tree.body.kept.push_back({begin, begin + one.to - one.from});
            }
            hold_stone(run, first, last, tree);
            trees.push_back(tree);
        }
    }
}

// For a tree there has to be a place beside its curtains, which a door or a pillar may have.
void Ruins::find_bare() {
    for (const Taken& one : taken) {
        const auto holds = [&](const Tree& tree) { return tree.side == one.side && std::fabs(tree.at - one.across) < kNear && tree.from <= one.from && tree.to >= one.to; };
        if (one.what == Taken::kTree && std::none_of(trees.begin(), trees.end(), holds)) bare.push_back(one);
    }
}

// The one at the breach, if that is close to the tree and nothing between them
void Ruins::hold_stone(const Run& run, const Taken& first, const Taken& last, Tree& tree) const {
    constexpr double kStone = 4, kLeast = 14, kMost = 44;  // its middle is so far beside the breach
    if (!is_in_breach(run)) return;
    const bool is_left = tree.trunk < breach.middle();
    const double stone = is_left ? breach.from - kStone : breach.to + kStone, way = std::fabs(stone - tree.trunk);
    if (way < kLeast || way > kMost || (is_left ? overlap(tree.trunk, stone, last) : overlap(stone, tree.trunk, first))) return;
    tree.body.holds = stone - tree.trunk;
    tree.from = std::min(tree.from, stone);
    tree.to = std::max(tree.to, stone);
}

double Ruins::pushed_back(const Run& run, double place) const {
    constexpr double kMost = 6, kFades = 14;
    double most = 0;
    for (const Tree& tree : trees) {
        if (tree.is_on(run)) most = std::max(most, kMost * (1 - eased(way_to(tree.from, tree.to, place) / kFades)));
    }
    return most;
}

int Ruins::side_of_crown() const {
    double least = kNever;
    int side = 0;
    for (const Tree& tree : trees) {
        const double way = std::fabs(tree.trunk - breach.middle());
        if (tree.side == breach.side && tree.at == breach.at && way < least) least = way, side = tree.trunk < breach.middle() ? -1 : 1;
    }
    if (side) return side;
    for (const Run& run : runs) {
        if (is_in_breach(run)) return breach.middle() - run.from < run.to - breach.middle() ? 1 : -1;
    }
    return 1;
}

// One looks down onto it, so its trunk cannot go up to where it has its crown. It goes out of sight on its way there.
void Ruins::add_tree(const Tree& tree, bool fine, std::vector<Corner>& to) const {
    constexpr double kShade = 0.35, kLost = 0.4, kGone = 0.97;  // so much of the light the crown takes from its trunk, and where that begins to go and where it has gone
    const size_t first = to.size();
    RootTree body = tree.body;
    body.fine = fine;
    add_root_tree(tree.frame, body, to);
    // In the lighter qualities the storey cannot sample the curtain below. Give the trunk the bark of its neighbours in the wood.
    if (!fine) {
        const ShadePaint bark = haze_of(PaintBox::kVioletBark);
        for (size_t i = first; i < to.size(); i++) {
            if ((to[i].colour >> 24 & 31) == Matter::kRoots) to[i].u = bark.u, to[i].v = bark.v;
        }
    }
    const auto up = [&](const Corner& corner) { return (static_cast<double>(corner.z) - crown) / tree.body.high; };
    darken(to, first, [&](const Corner& corner) { return 1 - kShade * eased(up(corner)); });
    dissolve(to, first, [&](const Corner& corner) { return 1 - eased((up(corner) - kLost) / (kGone - kLost)); });
}

}  // namespace beyond
