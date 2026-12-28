// The mines (view/rocks.h, view/crystals.h, view/tracks.h, view/logs.h, view/coal_pits.h).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/bridges.h"
#include "view/coal_pits.h"
#include "view/crystals.h"
#include "view/logs.h"
#include "view/models.h"
#include "view/pieces.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/rocks.h"
#include "view/tracks.h"
#include "view_scenery.h"

using namespace beyond;

namespace {

void test_rocks() {
    for (const bool fine : {true, false}) {
        for (int seed = 0; seed < 40; seed++) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            add_rock(to, {40, 30, 5}, {6, 4, 9}, painted(PaintBox::kDark, Matter::kRough), seed);
            const Extent size = extent_of(corners);
            check(!corners.empty() && size.left > 33.5 && size.right < 46.5 && size.back > 25.5 && size.front < 34.5 && size.low > 4.9 && size.high < 14.6, "a rock has its place" + told(size));
            check(size.right - size.left > 8 && size.high - size.low > 6, "and fills it" + told(size));
        }
    }
}

void test_crystals() {
    for (const Small& small : kSmallTable) {
        if (small.is_mushroom()) continue;
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            add_small_crystal(to, small, 11);
            const Extent size = extent_of(corners);
            const double half = (small.right - small.left) / 2.0, high = small.bottom - small.top;
            const std::string name = "the crystal at " + std::to_string(small.column) + ", " + std::to_string(small.row);
            check(!corners.empty() && std::all_of(corners.begin(), corners.end(), is_painted), name + " has colours of its own");
            check(size.left > -half - 3 && size.right < half + 3 && size.high < high * 1.65 + 3 && size.low > -0.1, name + " is about as large as its picture" + told(size));
        }
    }
}

// A track that comes from the south, turns to the east and leaves the floor there, as the game's tiles have it.
void test_tracks() {
    Room room(true);
    const auto put = [&](int column, int row, int from_column, int from_row) {
        PropCell& cell = room.at(Props::kUpper, column, row);
        cell.prop.shape = Prop::kBuilt;
        cell.tile = static_cast<uint16_t>(from_row * Sheet::kColumns + from_column);
    };
    for (int i = 0; i < 4; i++) put(8 + i % 2, 8 + i / 2, 124 + i % 2, 76 + i / 2);  // its bend
    for (int i = 0; i < 2 * 9; i++) put(8 + i % 2, 10 + i / 2, 122 + i % 2, 76);
    for (int i = 0; i < 12 * 2; i++) {
        put(10 + i % 12, 8 + i / 12, 122, 77 + i / 12);
        if (i % 12 >= 4) room.at(Props::kUpper, 10 + i % 12, 8 + i / 12).cover = false;
    }
    const std::vector<TrackRun> runs = find_tracks(room.look(), Props::kUpper);
    check_same(static_cast<int>(runs.size()), 4, "pieces of a track");
    const auto count = [&](Track::Kind kind, int length, bool carried) {
        return std::count_if(runs.begin(), runs.end(), [&](const TrackRun& run) { return run.kind == kind && run.length == length && run.carried == carried; });
    };
    check(count(Track::kBend, 1, false) == 1 && count(Track::kAlong, 9, false) == 1 && count(Track::kAcross, 4, false) == 1 && count(Track::kAcross, 8, true) == 1,
          "each kind has its length, and is carried where no floor is");
    check(find_bridges(room.look(), Props::kUpper).empty(), "a track is no bridge");
    size_t faces[2] = {};
    for (const bool fine : {true, false}) {
        const Props props = room.build(fine);
        const std::vector<Corner> all = bodies(props, Props::kOnUpper);
        faces[fine] = all.size();
        const Extent size = extent_of(all);
        check(!all.empty() && std::all_of(all.begin(), all.end(), is_painted), "it has colours of its own");
        check(size.left > kLeft + 8 * kTile - 3 && size.right < kLeft + 22 * kTile + 3 && size.back > kTop + 8 * kTile - 3 && size.front < kTop + 19 * kTile + 3, "it keeps to its tiles" + told(size));
        check(size.high < 3 && size.low < kLowerFloor + 1 && size.low > kLowerFloor - 8, "one steps over it, and its posts stand on the lower floor" + told(size));
        check(std::all_of(props.cells.begin(), props.cells.end(), [](const PropCell& cell) { return cell.whole == (cell.prop.shape == Prop::kBuilt); }), "all of its tiles are taken");
    }
    check(faces[true] > faces[false], "and it has fewer faces for the lighter qualities");
}

// A track of 22 tiles over a pool of lava that is nine wide and lies in a pit. Its posts stand on the rock of that, none in the lava, and braces go from each to the next.
void test_a_track_over_lava() {
    constexpr int kFrom = 4, kLong = 22, kRow = 12;
    constexpr double kEdge = 8;  // so far from the lava a post stands at least
    const LavaPit pit{kLeft + 11 * kTile, kTop + 8 * kTile, kLeft + 20 * kTile, kTop + 20 * kTile};
    for (const bool along : {false, true}) {
        Room room;
        for (int i = 0; i < kLong * 2; i++) {
            const int way = kFrom + i % kLong, beside = kRow + i / kLong;
            PropCell& cell = along ? room.at(Props::kUpper, beside, way) : room.at(Props::kUpper, way, beside);
            cell.prop.shape = Prop::kBuilt;
            cell.tile = static_cast<uint16_t>(along ? 76 * Sheet::kColumns + 122 + i / kLong : (77 + i / kLong) * Sheet::kColumns + 122);
        }
        Props props = room.look();
        props.pits.push_back(pit);
        PropBuilder builder(props);
        while (builder.step()) {}
        builder.finish();
        const std::vector<Corner> all = bodies(props, Props::kOnUpper);
        int hanging = 0, in_lava = 0, on_rock = 0;
        for (const Corner& corner : all) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z);
            if (z > static_cast<double>(kLowerFloor) + 1) continue;
            // The foot of a post is as wide as that. One that leans stands further out.
            in_lava += pit.from_lava(x, y) < kEdge - 3;
            hanging += std::fabs(z - pit.height_at(x, y)) > 8;
            on_rock += pit.has(x, y);
        }
        const std::string name = along ? "to the south" : "to the east";
        check(!all.empty() && on_rock > 0 && hanging == 0, name + ": posts over the pit stand on its rock, " + std::to_string(hanging) + " corners do not");
        check(in_lava == 0, name + ": and none in the lava, but " + std::to_string(in_lava) + " corners");
    }
}

// From below, the foot of every crystal and the lowest cut of each supporting rock face down.
void test_undersides() {
    const auto small = std::find_if(std::begin(kSmallTable), std::end(kSmallTable), [](const Small& one) { return !one.is_mushroom(); });
    for (const bool fine : {true, false}) {
        for (const bool around : {false, true}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            AllAround::set(around);
            add_grown_crystals(to, *small, {1, 0, 0}, {0, 1, 0}, 11);
            AllAround::set(false);
            int bases = 0, stones = 0;
            for (size_t i = 0; i + 3 < corners.size(); i += 4) {
                const auto point = [&](size_t n) {
                    const Corner& at = corners[i + n];
                    return Vector{at.x, at.y, at.z};
                };
                const Vector way = unit(cross(point(3) - point(0), point(2) - point(1)));
                if (way.z > -0.85 || point(0).z >= 0) continue;
                if ((corners[i].colour >> 24 & 31) == Matter::kCrystal) bases += way.y > 0.1;
                else stones += way.y < -0.1;
            }
            check(around ? (bases == 4 || (fine && bases == 6)) : bases == 0, "two faces close each hanging crystal only for an eye below it");
            check(around ? stones >= (fine ? 3 : 2) : stones == 0, "the rocks carrying the vein slope back towards the wall");
        }
    }
}

// Two on a wall whose place nobody knows, so they stand on the floor.
void test_grown_crystals() {
    const auto small = std::find_if(std::begin(kSmallTable), std::end(kSmallTable), [](const Small& one) { return !one.is_mushroom(); });
    Props props;
    props.width = kColumns;
    props.height = kRows;
    props.x = kLeft;
    props.y = kTop;
    props.cells.resize(static_cast<size_t>(Props::kPlanes * kColumns * kRows));
    PropBuilder builder(props);
    while (builder.step()) {}
    add_rock_crystals(builder, {{&*small, 10, 12, false, false}, {&*small, 11, 9, false, false}}, Relief(), kLeft, kTop);
    builder.finish();
    const std::vector<Corner> all = bodies(props, Props::kHungUpper);
    const auto shines = [](const Corner& corner) { return is_shade(corner) && (corner.colour >> 24 & kGleams) != 0; };
    const auto till = std::find_if_not(all.begin(), all.end(), shines);
    check(till - all.begin() == 2 * 4 && std::none_of(till, all.end(), shines), "the light of all crystals comes before the first of them");
    const Extent size = extent_of(all);
    check(size.high > 8 && size.high < 40 && size.left > kLeft + 10 * kTile - 8 && size.right < kLeft + 12 * kTile + 8, "and they have grown out of the rock" + told(size));
}

void test_logs() {
    for (const bool across : {true, false}) {
        for (int seed = 0; seed < 20; seed++) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), seed % 2 == 0, corners);
            add_bridge_log(to, 5 * kTile, across, seed);
            const Extent size = extent_of(corners);
            const double from = across ? size.left : size.back, till = across ? size.right : size.front, side = across ? size.back : size.left, other = across ? size.front : size.right;
            check(from > -1 && till < 5 * kTile + 1 && till - from > 4 * kTile, "a log is as long as its picture" + told(size));
            check(side > -1.2 && other < kTile + 1.2, "and lies beside the next one" + told(size));
            check(size.high > kLogHigh - 0.5 && size.high < kLogHigh + 1.3 && size.low > -4, "one walks on its back" + told(size));
        }
    }
}

// One basin, as wide and as deep as the tiles of its edge say.
void test_coal_pits() {
    constexpr int kWide = 7, kDeep = 6, kColumn = 8, kRow = 9;
    Room room(true);
    int tiles = 0;
    for (int at = 0; at < kWide * kDeep; at++) {
        const int column = at % kWide, row = at / kWide;
        if (column > 0 && column < kWide - 1 && row > 0 && row < kDeep - 1) continue;
        room.put(Props::kUpper, kColumn + column, kRow + row, column == 0 ? 118 : column == kWide - 1 ? 121 : 119 + column % 2, row == 0 ? 76 : row == kDeep - 1 ? 79 : 77 + row % 2);
        tiles++;
    }
    const std::vector<CoalPit> pits = find_coal_pits(room.look(), Props::kUpper);
    check(pits.size() == 1 && pits[0].left == kColumn && pits[0].top == kRow && pits[0].columns == kWide && pits[0].rows == kDeep, "a basin with coals is found");
    for (const bool fine : {true, false}) {
        const Props props = room.build(fine);
        const std::vector<Corner> all = bodies(props, Props::kOnUpper);
        const Extent size = extent_of(all);
        const double left = kLeft + kColumn * kTile, top = kTop + kRow * kTile;
        check(!all.empty() && std::all_of(all.begin(), all.end(), is_painted), "it has colours of its own");
        check(size.left > left - 2 && size.right < left + kWide * kTile + 2 && size.back > top - 1 && size.front < top + kDeep * kTile + 2, "it keeps to its tiles" + told(size));
        check(size.low > -0.1 && size.high > 6 && size.high < 9, "its rim is no wall" + told(size));
        double lowest = 1e6, highest = -1e6;
        for (const Corner& corner : all) {
            if ((corner.colour >> 24 & 31) != Matter::kFire) continue;
            lowest = std::min<double>(lowest, corner.z);
            highest = std::max<double>(highest, corner.z);
        }
        check(lowest > 1 && highest > lowest && highest < size.high, "its coals and its edge glow, and it stands on the floor");
        check_same(static_cast<int>(std::count_if(props.cells.begin(), props.cells.end(), [](const PropCell& cell) { return cell.whole; })), tiles, "tiles that are part of it");
    }
}

}  // namespace

int main() {
    test_rocks();
    test_crystals();
    test_grown_crystals();
    test_undersides();
    test_tracks();
    test_a_track_over_lava();
    test_logs();
    test_coal_pits();
    return result();
}
