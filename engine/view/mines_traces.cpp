#include "view/mines_traces.h"

#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/ground.h"
#include "view/mines_plan.h"
#include "view/mines_rock.h"
#include "view/storey_mines.h"
#include "view/upper_storey.h"
#include "view/walls.h"

namespace beyond {

namespace {

enum Salt { kFalls = 901, kAside, kLarge, kMuch };  // what a number is thrown for
constexpr double kOften = 0.45;                     // Most of what is bare has stayed where it is.

// The floor at the foot of one wall
class Foot {
public:
    Foot(const StoreySite& site, const UpperStorey::Run& run, std::vector<GroundTrace>& to) : site_(site), run_(run), to_(to) {}

    // So far along the wall, in the ways of the room, and so far before it. A door has none, nor has a wall that goes down into a pit, and nothing lies before anything
    // that hangs or stands there, or before what nobody has found yet.
    void mark(GroundTrace::Kind kind, double along, double out, double radius, double much) {
        if (!site_.is_bare(run_, along - radius, along + radius)) return;
        const bool is_north = run_.side == WallFrame::kNorth;
        const double inside = run_.side == WallFrame::kEast ? 1 : -1;  // into the wall
        Walls::Place foot;
        if (along < run_.from || along > run_.to || !site_.walls.find_foot(is_north ? along : run_.at + inside, is_north ? run_.at + inside : along, foot)) return;
        GroundTrace trace;
        trace.kind = kind;
        trace.x = static_cast<float>(is_north ? along : foot.x - inside * out);
        trace.y = static_cast<float>(is_north ? foot.y - inside * out : along);
        trace.radius = static_cast<float>(radius);
        trace.much = static_cast<float>(much);
        // In a corner another wall may stand there.
        const auto tile_of = [](double place, double first) { return static_cast<int>(std::floor((place - first) / kTile)); };
        const Walls::Tile& tile = site_.walls.tile(tile_of(static_cast<double>(trace.x), site_.walls.x()), tile_of(static_cast<double>(trace.y), site_.walls.y()));
        if (tile.kind == Walls::kOpen && !tile.pit) to_.push_back(trace);
    }

private:
    const StoreySite& site_;
    const UpperStorey::Run& run_;
    std::vector<GroundTrace>& to_;
};

// Between the houses of the first street it is bare, and here and there some of it has broken off.
void drop_rock(const MinesPlan& plan, bool is_west, Foot& foot) {
    for (const MinesPlan::Lot& lot : plan.streets.front().lots) {
        if (lot.what != MinesPlan::Lot::kRock || chance(lot.dice, 0, kFalls) > kOften) continue;
        const double at = lot.middle() + 0.4 * lot.wide() * (chance(lot.dice, 0, kAside) - 0.5);
        foot.mark(GroundTrace::kRubble, is_west ? -at : at, 5, 8 + 5 * chance(lot.dice, 0, kLarge), 0.35 + 0.4 * chance(lot.dice, 0, kMuch));
    }
}

// Some falls out of every cart that goes by.
void drop_coal(const UpperStorey::Run& street, int dice, Foot& foot) {
    constexpr double kEach = 26, kAlways = 0.7;
    const int many = std::min(static_cast<int>((street.to - street.from) / kEach), 14);
    for (int i = 0; i < many; i++) {
        if (chance(dice, i, kFalls) > kAlways) continue;
        foot.mark(GroundTrace::kSoot, street.from + (i + 0.2 + 0.6 * chance(dice, i, kAside)) * (street.to - street.from) / many, 2, 9 + 6 * chance(dice, i, kLarge), 0.25 + 0.3 * chance(dice, i, kMuch));
    }
}

}  // namespace

void mark_the_mines(const StoreySite& site, std::vector<GroundTrace>& to) {
    const int room = static_cast<int>(site.dice % 1000003);
    const UpperStorey::Run* const street = find_street_of_cart(site.runs, site.marks);
    for (const UpperStorey::Run& run : site.runs) {
        Foot foot(site, run, to);
        const bool is_west = run.side == WallFrame::kWest;  // From the room its north is at the right.
        if (site.kind != kMinesWalls) {  // Into this one they have broken.
            for (const double at : find_breaks(site, run)) {
                const int dice = room + static_cast<int>(at);
                if (chance(dice, 0, kFalls) > kOften) continue;
                foot.mark(GroundTrace::kDust, is_west ? -at : at, 6, 16 + 8 * chance(dice, 0, kLarge), 0.6);
                foot.mark(GroundTrace::kRubble, is_west ? -at : at, 6, 9 + 6 * chance(dice, 0, kLarge), 0.4 + 0.5 * chance(dice, 0, kMuch));
            }
            continue;
        }
        drop_rock(plan_mines(site, run), is_west, foot);
        if (street && &run == street) drop_coal(run, room, foot);
    }
    for (const UpperStorey::Mark& mark : site.marks) {
        if (mark.what != UpperStorey::Mark::kFall) continue;
        for (const UpperStorey::Run& run : site.runs) {
            if (run.side != mark.side) continue;
            Foot foot(site, run, to);
            for (const double beside : {-1.0, 1.0}) foot.mark(GroundTrace::kWet, mark.at + beside * (mark.wide / 2 + 9), 8, 18, 0.9);
        }
    }
}

}  // namespace beyond
