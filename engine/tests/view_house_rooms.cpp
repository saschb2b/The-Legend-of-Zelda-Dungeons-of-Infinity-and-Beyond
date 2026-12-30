// The houses of the village from inside: walls that are built of what the game draws there (house_walls.h), what somebody has put around the windows (house_windows.h),
// what hangs on the walls (house_things.h) and from the beams over them (storey_house.h), and the boards of the floor (ground_boards.h).
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "system_checks.h"
#include "view/all_around.h"
#include "view/chance.h"
#include "view/ground_boards.h"
#include "view/hall.h"
#include "view/height_map.h"
#include "view/house_rooms.h"
#include "view/house_things.h"
#include "view/house_windows.h"
#include "view/leaning.h"
#include "view/prop_builder.h"
#include "view/storey_house.h"
#include "view/wall_faces.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

constexpr double kHigh = static_cast<double>(kWallHeight);
constexpr int kRooms[] = {8, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21};
constexpr int kWood = Matter::kWood, kPlaster = Matter::kPlaster;

int matter_of(const Corner& corner) { return static_cast<int>(corner.v / Relief::kMatter); }
int matter_of_body(const Corner& corner) { return static_cast<int>(corner.colour >> 24 & 31); }

// What the wall in the north is of between two heights, in parts of its own: the share of its faces that have this matter
double share(const Relief& relief, double low, double high, int matter) {
    int all = 0, those = 0;
    for (const Relief::Part& part : relief.parts) {
        if (part.pass != Relief::kUpper || part.layer != Relief::kSteep) continue;
        for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
            const Corner* const at = &relief.corners[quad * 4];
            double z = 0, y = 0;
            for (int i = 0; i < 4; i++) z += static_cast<double>(at[i].z) / 4, y += static_cast<double>(at[i].y) / 4;
            const bool is_north = y < (kHallRoof + kHallWall + 0.5) * kTile && static_cast<int>(at[0].colour >> 8 & 0xff) > 128 + 40;
            if (!is_north || z < low * kHigh || z > high * kHigh) continue;
            all++;
            those += matter_of(at[0]) == matter;
        }
    }
    return all ? static_cast<double>(those) / all : -1;
}

// In so many places, behind the foot of the wall in the north and over it, lie the corners of what is of wood up there. One straight beam has few of them, and one with lumps many.
size_t outline(const Relief& relief, double low) {
    std::set<std::pair<long, long>> places;
    for (const Relief::Part& part : relief.parts) {
        if (part.pass != Relief::kUpper || part.layer != Relief::kSteep) continue;
        for (uint32_t at = part.first * 4; at < (part.first + part.count) * 4; at++) {
            const Corner& corner = relief.corners[at];
            const double y = static_cast<double>(corner.y), z = static_cast<double>(corner.z);
            const bool is_north = y < (kHallRoof + kHallWall + 0.5) * kTile && static_cast<int>(corner.colour >> 8 & 0xff) > 128 + 40;
            if (is_north && z > low * kHigh && matter_of(corner) == kWood) places.insert({std::lround(y * 10), std::lround(z * 10)});
        }
    }
    return places.size();
}

void check_the_walls() {
    for (int kind = kHouseWalls; kind < kHouseWalls + kHouseKinds; kind++) {
        const std::string name = "house " + std::to_string(kind - kHouseWalls);
        const BuiltHall built(make_hall(kind, false));
        check(built.cells.grid.wall_kind == kind && built.cells.grid.beam == 0, name + ": its walls are built");
        const double crown = share(built.relief, 0.84, 1.05, kWood), middle = share(built.relief, 0.42, 0.60, kPlaster), foot = share(built.relief, 0.02, 0.22, kWood);
        const bool is_plaster = kind == kHouseWalls, is_red = kind == kHouseWalls + 2;
        check(is_plaster || is_red ? crown > 0.9 : crown == 0, name + ": along the top there is a beam where the game draws one, " + std::to_string(crown));
        const size_t edges = outline(built.relief, 0.74);
        check(!is_plaster || (edges > 1 && edges < 9), name + ": and that of plaster is one straight piece, with " + std::to_string(edges) + " edges");
        check(is_plaster ? middle > 0.9 : middle == 0, name + ": and plaster only on a house of plaster, " + std::to_string(middle));
        check(is_plaster ? foot > 0.9 : foot >= 0, name + ": over panels of wood, " + std::to_string(foot));
    }
}

// Whether something lies between the middle of a face and an eye
bool lies_under(const Corner* face, const Relief& relief, const Vector& eye) {
    const auto place = [](const Corner& corner) { return Vector{static_cast<double>(corner.x), static_cast<double>(corner.y), static_cast<double>(corner.z)}; };
    const Vector from = (place(face[0]) + place(face[1]) + place(face[2]) + place(face[3])) * 0.25, way = eye - from;
    const auto meets = [&](const Vector& a, const Vector& b, const Vector& c) {
        const Vector right = b - a, down = c - a, there = from - a, beside = cross(way, down), over = cross(there, right);
        const double all = dot(right, beside);
        if (std::fabs(all) < 1e-9) return false;
        const double across = dot(there, beside) / all, along = dot(way, over) / all, far = dot(down, over) / all;
        return across >= 0 && along >= 0 && across + along <= 1 && far > 1e-6;
    };
    for (size_t quad = 0; quad + 4 <= relief.corners.size(); quad += 4) {
        const Vector at[] = {place(relief.corners[quad]), place(relief.corners[quad + 1]), place(relief.corners[quad + 2]), place(relief.corners[quad + 3])};
        if (meets(at[0], at[1], at[2]) || meets(at[0], at[2], at[3])) return true;
    }
    return false;
}

// In the smallest quality a house goes without the ledges that an eye above never sees. Nothing else is missing, and its shadows know of them.
void check_the_hidden() {
    constexpr double kWide = kHallSize * kTile, kHighAbove = 380, kSouthOf = 257;  // the eye of the game's own view, from the middle of the picture
    for (int kind = kHouseWalls; kind < kHouseWalls + kHouseKinds; kind++) {
        const std::string name = "house " + std::to_string(kind - kHouseWalls);
        const Room room = make_hall(kind, false);
        const CellGrid grid = read_cells(Sheet(), room.tiles()).grid;
        const auto build = [&](bool spares) {
            ReliefBuilder builder(grid, {}, false);
            if (spares) builder.spare_hidden();
            while (builder.step()) {}
            return builder.take();
        };
        const Relief whole = build(false), spared = build(true);
        const size_t hidden = spared.hidden.size() / 4;
        const bool has_beam = kind != kHouseWalls + 1;  // Stones that somebody has broken leave a gap here and there.
        check(whole.hidden.empty() && (has_beam ? hidden > 100 : hidden == 0), name + ": " + std::to_string(hidden) + " ledges lie under something");
        check(whole.corners.size() == spared.corners.size() + spared.hidden.size(), name + ": and all other faces are there");
        size_t seen = 0;
        for (size_t quad = 0; quad < hidden; quad++) {
            for (const double middle : {0.25, 0.5, 0.75}) seen += !lies_under(&spared.hidden[quad * 4], spared, {kWide / 2, kWide * middle + kSouthOf, kHighAbove});
        }
        check(seen == 0, name + ": an eye above sees " + std::to_string(seen) + " of them");
        RoomHeights heights[2];
        const Rectangle place{0, 0, static_cast<float>(kWide), static_cast<float>(kWide)};
        heights[0].begin(whole, grid, place), heights[1].begin(spared, grid, place);
        check(heights[0].upper.sum() == heights[1].upper.sum(), name + ": and it is as high everywhere as with them");
    }
}

// So many faces has the wall in the north.
int count_in_north(const Relief& relief) {
    int all = 0;
    for (const Relief::Part& part : relief.parts) {
        if (part.pass != Relief::kUpper || part.layer != Relief::kSteep) continue;
        for (uint32_t quad = part.first; quad < part.first + part.count; quad++) all += relief.corners[quad * 4].y < static_cast<float>((kHallRoof + kHallWall + 0.5) * kTile);
    }
    return all;
}

// On the map a bottle that stands on a stool covers a part of the wall, and a counter that begins there is drawn instead of its foot. The wall is built behind both.
void check_behind_things() {
    constexpr int kColumn = 14, kFoot = kHallRoof + kHallWall - 1;
    constexpr uint32_t kBottle = 88 * Sheet::kColumns + 52, kCounter = 81 * Sheet::kColumns + 81;
    for (int look = 0; look < 2 * kHouseKinds; look++) {
        const int kind = kHouseWalls + look / 2;
        AllAround::set(look % 2);
        const std::string name = "house " + std::to_string(look / 2) + (look % 2 ? " behind Link" : "");
        const int bare = count_in_north(BuiltHall(make_hall(kind, false)).relief);
        Room with_bottle = make_hall(kind, false), with_counter = with_bottle, with_picture = with_bottle;
        for (int i = 0; i < 2; i++) {
            with_bottle.at(RoomTiles::kDecor, kColumn, kFoot - 1 + i) = kBottle + static_cast<uint32_t>(i * Sheet::kColumns);
            with_counter.at(RoomTiles::kWalls, kColumn + i, kFoot) = kCounter - static_cast<uint32_t>(i);
            with_picture.at(RoomTiles::kDecor, kColumn, kFoot - 1 + i) = with_picture.at(RoomTiles::kWalls, kColumn, kFoot - 1 + i);
        }
        const int behind_bottle = count_in_north(BuiltHall(with_bottle).relief), behind_counter = count_in_north(BuiltHall(with_counter).relief), behind_picture = count_in_north(BuiltHall(with_picture).relief);
        check(behind_bottle == bare, name + ": its wall is whole behind a bottle, " + std::to_string(behind_bottle) + " of " + std::to_string(bare));
        check(behind_counter == bare, name + ": and at the end of a counter, " + std::to_string(behind_counter));
        check(behind_picture != bare, name + ": but what is painted on it stays there");
    }
    AllAround::set(false);
}

// A wall at the side comes in parts, from the north to the south. A block with a ring that lies in two of them is cut there: whole in one of them it would lie over the
// pale slabs of the other, as a black notch in their edge.
void check_the_blocks() {
    constexpr int kBlue = kHouseWalls + 1;
    constexpr double kLow = 0.62, kHigher = 0.90;  // Between them there are only blocks.
    const BuiltHall built(make_hall(kBlue, false));
    int borders = 0;
    for (const bool east : {false, true}) {
        double last = -1e6;
        for (const Relief::Part& part : built.relief.parts) {
            if (part.pass != Relief::kUpper || part.layer != Relief::kSteep) continue;
            double from = 1e6, to = -1e6;
            for (uint32_t quad = part.first; quad < part.first + part.count; quad++) {
                const Corner* const at = &built.relief.corners[quad * 4];
                const int across = static_cast<int>(at[0].colour & 0xff) - 128;
                const auto [low, high] = std::minmax({at[0].z, at[1].z, at[2].z, at[3].z});
                const auto [first, end] = std::minmax({at[0].y, at[1].y, at[2].y, at[3].y});
                const bool is_side = east ? across < -40 : across > 40;
                if (!is_side || static_cast<double>(low) < kLow * kHigh || static_cast<double>(high) > kHigher * kHigh) continue;
                from = std::min(from, static_cast<double>(first)), to = std::max(to, static_cast<double>(end));
            }
            if (to < from) continue;
            borders += last > -1e6;
            check(from > last - 0.05, "no block of a part lies over the part before it, " + std::to_string(from) + " after " + std::to_string(last));
            last = to;
        }
    }
    check(borders >= 2, "both walls have more than one part");
}

// Only where somebody lives and the walls are of stone, dust does not make them pale.
void check_the_dust() {
    for (int kind = 0; kind < kAllWalls; kind++) {
        const float swept = wall_swept(kind);
        check(kind > kHouseWalls ? swept > 0.3f && swept < 1 : swept == 0, "the dust on walls of kind " + std::to_string(kind) + " is " + std::to_string(swept));
    }
}

// The storey is drawn after everybody in the room, so nothing of it may be before a wall. And it may not hide the room.
void check_the_storey() {
    constexpr double kMostLeaning = 0.27, kBefore = 5;
    for (const int room : kRooms) {
        const BuiltHall built(make_hall(kHouseWalls + 2, false));
        size_t faces[2] = {};
        double lowest = 1e6, furthest = 0;
        for (const bool fine : {false, true}) {
            StoreySite site(*built.relief.walls, {}, kHouseWalls + 2);
            site.fine = fine;
            site.room = room;
            std::vector<Corner> made;
            for (int part = 0; hall_of_the_houses().raise(site, part, made); part++) {}
            faces[fine] = made.size() / 4;
            const double crown = built.relief.walls->base() + built.relief.walls->high();
            const auto run = [&](WallFrame::Side side) { return *std::find_if(site.runs.begin(), site.runs.end(), [side](const UpperStorey::Run& one) { return one.side == side; }); };
            const double north = run(WallFrame::kNorth).at, west = run(WallFrame::kWest).at, east = run(WallFrame::kEast).at;
            const double south = run(WallFrame::kWest).to - (kHallWall + 1) * kTile;  // Before the wall in the south. After that comes nothing but the dark.
            for (const Corner& corner : made) {
                const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), up = static_cast<double>(corner.z) - crown;
                if (x > west + 0.5 && x < east - 0.5 && y > north + 0.5 && y < south) lowest = std::min(lowest, up);
                if (x > 80 && x < 176) furthest = std::max(furthest, y - north - kBefore - kMostLeaning * std::max(up, 0.0));
            }
        }
        check(lowest > -0.5, "what is over the walls ends at their crown, " + std::to_string(lowest));
        check(faces[1] > faces[0] && faces[0] > 100, "with fewer faces for the lighter qualities");
        check(furthest < 0.01, "and it does not lean over the room, " + std::to_string(furthest));
    }
}

// Three houses have a wall between two halves, with a way around its end. It goes up to the roof as the others do, for the eye behind him: one sees only the side of it that one is on, and
// what hangs from the beams of the walls around the house does not hang there a second time.
void check_between_two_halves() {
    using Run = UpperStorey::Run;
    constexpr int kKind = kHouseWalls + 2, kFirst = 14, kLast = 19;  // rows of that wall
    constexpr double kNorth = kFirst * kTile, kSouth = (kLast + 1) * kTile, kInMiddle = 23 * kTile, kInPassage = 11 * kTile;
    const Room room = make_recess_hall(kFirst, kLast);
    AllAround::set(true);
    const BuiltHall built(room, {}, CellGrid::kRoof);
    AllAround::set(false);
    double highest = -1e6;
    for (const Relief::Part& part : built.relief.parts) {
        for (uint32_t at = part.first * 4; at < (part.first + part.count) * 4; at++) highest = std::max(highest, static_cast<double>(built.relief.corners[at].z));
    }
    check(highest < built.relief.walls->base() + built.relief.walls->high() + 3, "a wall between two halves ends below its timbers: " + std::to_string(highest));

    const Hall& hall = hall_of_the_houses();
    StoreySite site(*built.relief.walls, {}, kKind);
    const UpperStorey storey = build_upper_storey(site, hall);
    std::map<std::pair<long, long>, int> ends;
    const Run *north = nullptr, *south = nullptr;  // its two sides, that which one sees from the north and that from the south
    for (const Run& run : storey.runs) {
        for (const double end : {run.from, run.to}) ends[run.is_across() ? std::pair{std::lround(end), std::lround(run.at)} : std::pair{std::lround(run.at), std::lround(end)}]++;
        if (run.between) (run.side == WallFrame::kSouth ? north : south) = &run;
    }
    check(storey.runs.size() == 8 && std::all_of(ends.begin(), ends.end(), [](const auto& end) { return end.second == 2; }), "around both halves one wall begins where the other one ends");
    check(north && south && std::fabs(north->at - kNorth - 5) < 0.01 && std::fabs(south->at - kSouth + 5) < 0.01, "that between them has two sides, each right behind the lower wall");
    if (!north || !south) return;

    const auto faces_of = [](const UpperStorey& of, const Run* which) {
        int count = 0;
        for (const UpperStorey::Part& part : of.parts) count += part.first >= of.mass && of.runs[part.run].between && of.runs[part.run].side == which->side ? part.last - part.first : 0;
        return count;
    };
    const auto seen = [&](const UpperStorey::Eye& eye, const Run* which) { return UpperStorey::is_seen(*which, eye, false); };
    check(faces_of(storey, north) > 100 && faces_of(storey, south) > 100, "with timbers on both");
    check(seen({kInMiddle, kNorth - 40}, north) && !seen({kInMiddle, kNorth - 40}, south) && !seen({kInMiddle, kSouth + 40}, north) && seen({kInMiddle, kSouth + 40}, south), "one sees that side of it on which one is");
    check(!seen({kInMiddle, (kNorth + kSouth) / 2}, north) && !seen({kInMiddle, (kNorth + kSouth) / 2}, south) && seen({kInPassage, south->at + 1}, south), "neither from within it, and beside its end each one as soon as it looks at the eye");

    // He stands right before it, and the eye comes over it from there: it leans back, and never is the eye between its timbers.
    for (const Run* which : {north, south}) {
        const int away = which == south ? 1 : -1;  // from the wall to him
        const double face = which == south ? kSouth : kNorth;
        Leaning walls;
        walls.west = (kHallRoof + kHallWall) * kTile, walls.east = (kHallSize - kHallRoof - kHallWall) * kTile, walls.there = true;
        walls.north = which == south ? kSouth : walls.west, walls.south = which == south ? walls.east : kNorth;
        int among = 0;
        bool is_last = false;
        for (double part = 0; part <= 2; part += 0.02) {  // once so close to it that it would touch them, and once not
            const double goes = std::fmod(part, 1), y = face + away * (40 - 60 * goes), z = 50 + 60 * goes;
            const int side = which == south ? Leaning::kNorth : Leaning::kSouth;
            const double need = walls.beyond(kInMiddle, y) + (part < 1 ? 4 : 14);
            walls.sides[side] = walls.needed_low(need, z);
            walls.above[side] = walls.needed_above(need, z, walls.sides[side]);
            const UpperStorey::Eye eye(walls, kInMiddle, y, z);
            if (part > 1.5) is_last = seen(eye, which) && !seen(eye, which == south ? north : south);
            for (const UpperStorey::Part& one : storey.parts) {
                const Run& run = storey.runs[one.run];
                if (one.first < storey.mass || !run.between || !seen(eye, &run)) continue;
                for (size_t at = static_cast<size_t>(one.first) * 4; at < static_cast<size_t>(one.last) * 4; at++) {
                    const Leaning::Point there = walls.at(static_cast<double>(storey.corners[at].x), static_cast<double>(storey.corners[at].y), static_cast<double>(storey.corners[at].z));
                    among += away * (there.y - y) > 0 && std::fabs(there.z - z) < 12;
                }
            }
        }
        check(is_last && among == 0, std::string("an eye over it is never between its timbers, from the ") + (which == south ? "south: " : "north: ") + std::to_string(among) + (is_last ? "" : ", and it is not there"));
    }

    site.room = 18;
    const UpperStorey lived_in = build_upper_storey(site, hall);
    check(lived_in.quads > storey.quads && faces_of(lived_in, north) == faces_of(storey, north) && faces_of(lived_in, south) == faces_of(storey, south), "what hangs on the walls around the house does not hang on that one, too");
    site.room = -1;
    site.hearths = {{kInMiddle, kSouth + 13, 13}};
    const UpperStorey with_hearth = build_upper_storey(site, hall);
    check(faces_of(with_hearth, south) > faces_of(storey, south) + 100 && faces_of(with_hearth, north) == faces_of(storey, north), "the smoke of a hearth that stands there goes up on its own side");
}

// Whoever stands in a house with the eye behind him has walls on all four sides. Over each of them the timbers rise, all around without a gap, and nowhere does the wall below stand
// on itself a second time. Whatever is behind that eye is not there.
void check_all_four_sides() {
    using Run = UpperStorey::Run;
    constexpr int kKind = kHouseWalls + 2;
    const Hall& hall = hall_of_the_houses();
    for (const bool is_stepped : {false, true}) {
        const std::string name = is_stepped ? "a house whose floor ends in two lines: " : "a house: ";
        const Room room = is_stepped ? make_corner_hall(false) : make_hall(kKind, false);
        AllAround::set(true);
        const BuiltHall built(room, {}, CellGrid::kRoof), other(room, {}, CellGrid::kStorey);
        const auto over_south = [](const Relief& relief) {  // so far its wall in the south goes on over the crown
            double highest = -1e6;
            for (const Relief::Part& part : relief.parts) {
                for (uint32_t at = part.first * 4; part.down < 0 && at < (part.first + part.count) * 4; at++) highest = std::max(highest, static_cast<double>(relief.corners[at].z));
            }
            return highest - relief.walls->base() - relief.walls->high();
        };
        check(over_south(built.relief) < 3 && over_south(other.relief) > 40, name + "in the south its wall ends below the timbers, not as in a dungeon: " + std::to_string(over_south(built.relief)) + ", " + std::to_string(over_south(other.relief)));
        const StoreySite site(*built.relief.walls, {}, kKind);  // where nobody has hung anything
        const UpperStorey storey = build_upper_storey(site, hall);
        std::map<std::pair<long, long>, int> ends;
        size_t south = 0;
        bool are_closed = true;
        for (const Run& run : storey.runs) {
            for (const double end : {run.from, run.to}) ends[run.is_across() ? std::pair{std::lround(end), std::lround(run.at)} : std::pair{std::lround(run.at), std::lround(end)}]++;
            are_closed = are_closed && run.begins != 0 && run.ends != 0 && run.to > run.from;
            south += run.side == WallFrame::kSouth;
        }
        check(are_closed && south == (is_stepped ? 2 : 1) && std::all_of(ends.begin(), ends.end(), [](const auto& end) { return end.second == 2; }), name + "where one of its walls ends the next one begins, all around it");
        // Of each side: its faces, how many of them look into the room, and how bright those over the crown are
        struct Side {
            int faces = 0, outside = 0, inward = 0;
            double light = 0;
        } sides[4];
        for (const UpperStorey::Part& part : storey.parts) {
            if (part.first < storey.mass) continue;
            const Run& run = storey.runs[part.run];
            Side& side = sides[run.side];
            side.faces += part.last - part.first;
            for (size_t at = static_cast<size_t>(part.first) * 4; at < static_cast<size_t>(part.last) * 4; at++) {
                const Corner& corner = storey.corners[at];
                const double up = static_cast<double>(corner.z) - storey.crown, out = run.out() * (static_cast<double>(run.is_across() ? corner.y : corner.x) - run.at);
                side.outside += up < -0.5 || out < -3 || out > 8 + 0.27 * up;
                if (up > 32 || run.out() * (static_cast<int>(corner.colour >> (run.is_across() ? 8 : 0) & 255) - 128) < 90) continue;
                side.light += static_cast<double>(corner.colour >> 16 & 255), side.inward++;
            }
        }
        for (const WallFrame::Side one : {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest, WallFrame::kEast}) {
            const Side &side = sides[one], &north = sides[WallFrame::kNorth];
            const std::string which = name + "side " + std::to_string(one) + " ";
            check(side.faces > 100 && side.outside == 0, which + "has timbers that stand on their wall and not in the room, " + std::to_string(side.faces) + ", " + std::to_string(side.outside));
            check(side.inward > 200 && std::fabs(side.light / side.inward - north.light / north.inward) < 0.06 * 255, which + "looks into the room and is as bright as that in the north: " + std::to_string(side.inward) + ", " + std::to_string(side.light / side.inward));
        }
        const auto seen = [&](const UpperStorey::Eye& eye) {
            int count = 0;
            storey.each_seen(storey.mass, storey.quads, eye, false, [&](int first, int last) { count += last - first; });
            return count;
        };
        const double middle = (kHallRoof + kHallWall + 6) * kTile;
        const auto last = std::max_element(storey.runs.begin(), storey.runs.end(), [](const Run& a, const Run& b) { return (a.is_across() ? a.at : -1e6) < (b.is_across() ? b.at : -1e6); });
        // On its way from the game's own view to him the eye comes in over that wall, and never is it between its timbers.
        Leaning walls;
        walls.west = walls.north = (kHallRoof + kHallWall) * kTile, walls.east = walls.south = (kHallSize - kHallRoof - kHallWall) * kTile, walls.there = true;
        int among = 0;
        bool is_seen = false;
        for (double part = 0; part <= 1; part += 0.01) {
            const double y = 385 + (110 - 385) * part, z = 381 + (62 - 381) * part;
            const double need = walls.beyond(middle, y) + 4 * (1 - part);
            walls.sides[Leaning::kSouth] = walls.needed_low(need, z);
            walls.above[Leaning::kSouth] = walls.needed_above(need, z, walls.sides[Leaning::kSouth]);
            is_seen = seen(UpperStorey::Eye(walls, middle, y, z)) == storey.quads - storey.mass;
            for (const UpperStorey::Part& one : storey.parts) {
                if (!is_seen || one.first < storey.mass || storey.runs[one.run].side != WallFrame::kSouth || storey.runs[one.run].at < last->at) continue;
                for (size_t at = static_cast<size_t>(one.first) * 4; at < static_cast<size_t>(one.last) * 4; at++) {
                    const Leaning::Point there = walls.at(static_cast<double>(storey.corners[at].x), static_cast<double>(storey.corners[at].y), static_cast<double>(storey.corners[at].z));
                    among += there.y < y && std::fabs(there.z - z) < 12;
                }
            }
        }
        check(is_seen && among == 0, name + "an eye that comes in over the wall in the south is never between its timbers, " + std::to_string(among));
        check(seen({middle, middle}) == storey.quads - storey.mass, name + "in the room one sees all of it");
        check(seen({middle, last->at + 20}) == storey.quads - storey.mass - sides[WallFrame::kSouth].faces, name + "and from behind the wall in the south nothing of that one");
        AllAround::set(false);
        const BuiltHall from_above(room);
        const UpperStorey same = build_upper_storey(StoreySite(*from_above.relief.walls, {}, kKind), hall);
        check(std::none_of(same.runs.begin(), same.runs.end(), [](const Run& run) { return run.side == WallFrame::kSouth; }), name + "from above one looks into it over that wall");
    }
}

// The sill of its walls goes down along their ends in the south, where one looks into it from above. Rough stones have none.
void check_the_ends() {
    for (int kind = kHouseWalls; kind < kHouseWalls + kHouseKinds; kind++) {
        const BuiltHall built(make_hall(kind, false));
        const UpperStorey storey = build_upper_storey(StoreySite(*built.relief.walls, {}, kind), hall_of_the_houses());
        int faces = 0, wood = 0;
        for (size_t at = static_cast<size_t>(storey.walls) * 4; at < static_cast<size_t>(storey.rear) * 4; at += 4) faces++, wood += matter_of_body(storey.corners[at]) == kWood;
        check(faces > 0 && wood == (kind == kHouseWalls + 2 ? 0 : faces), "house " + std::to_string(kind - kHouseWalls) + ": its walls end in a beam of oak, or in their own rough stones, " + std::to_string(wood) + " of " + std::to_string(faces));
    }
}

// Over a hearth at a wall a chimney goes up, for its smoke. It stands on the mantel, so nothing of it is before what stands below, and one that stands free in the room has none.
void check_the_chimney() {
    constexpr double kMantel = 44.6, kFromNorth = 18.4, kFromWest = 60, kEyeSouth = 257, kEyeHigh = 381;
    const BuiltHall built(make_hall(kHouseWalls + 2, false));
    const double ground = built.relief.walls->base();
    const auto is_soft = [](const Corner& corner) { return matter_of_body(corner) == Matter::kShade; };
    size_t stones[2] = {};
    for (const bool fine : {false, true}) {
        StoreySite site(*built.relief.walls, {}, kHouseWalls + 2);
        site.fine = fine;
        site.room = 18;
        const auto raise = [&](const std::vector<Vector>& hearths) {
            site.hearths = hearths;
            std::vector<Corner> made;
            for (int part = 0; hall_of_the_houses().raise(site, part, made); part++) {}
            return made;
        };
        const auto at = [&](WallFrame::Side side) { return std::find_if(site.runs.begin(), site.runs.end(), [side](const UpperStorey::Run& one) { return one.side == side; })->at; };
        const double north = at(WallFrame::kNorth), west = at(WallFrame::kWest), east = at(WallFrame::kEast);
        const Vector fire{west + kFromWest, north + kFromNorth, ground + 13};
        const std::vector<Corner> cold = raise({}), warm = raise({fire}), free = raise({{fire.x, north + 70, fire.z}});
        // All of its stones, and not those that every storey has at its foot and in the dark
        const auto more_stones = [&](const std::vector<Corner>& all) {
            std::vector<Corner> more;
            std::copy_if(all.begin(), all.end(), std::back_inserter(more), [&](const Corner& corner) {
                return matter_of_body(corner) == Matter::kStone && std::none_of(cold.begin(), cold.end(), [&](const Corner& other) { return other.x == corner.x && other.y == corner.y && other.z == corner.z; });
            });
            return more;
        };
        const std::vector<Corner> chimney = more_stones(warm);
        check(more_stones(free).empty(), "over a hearth that is not at a wall there is no chimney");
        check(std::none_of(cold.begin(), cold.end(), is_soft) && std::any_of(warm.begin(), warm.end(), is_soft), "and no light of one on the timbers");
        double lowest = 1e6, highest = -1e6, aside = 0, over_floor = -1e6;
        for (const Corner& corner : chimney) {
            const double x = static_cast<double>(corner.x), y = static_cast<double>(corner.y), z = static_cast<double>(corner.z) - ground;
            lowest = std::min(lowest, z), highest = std::max(highest, z), aside = std::max(aside, std::fabs(x - fire.x));
            if (z < kEyeHigh) over_floor = std::max(over_floor, fire.y + kEyeSouth + (y - fire.y - kEyeSouth) * kEyeHigh / (kEyeHigh - z));  // what of the floor it hides from the eye over the room
        }
        stones[fine] = chimney.size() / 4;
        check(!chimney.empty() && std::fabs(lowest - kMantel) < 0.5, "it stands on the mantel, " + std::to_string(lowest));
        check(highest > 100 && aside < 14, "and goes up through the roof, no wider than the hearth: " + std::to_string(highest) + ", " + std::to_string(aside));
        check(over_floor < north, "and hides nothing of the floor, " + std::to_string(over_floor - north));
        const double middle = (west + east) / 2;
        const auto lit = [&](bool in_west) { return std::count_if(warm.begin(), warm.end(), [&](const Corner& corner) { return is_soft(corner) && static_cast<double>(corner.y) > north + 40 && (static_cast<double>(corner.x) < middle) == in_west; }); };
        check(lit(true) > 0 && lit(false) == 0, "the walls beside it get its light, and none that is far away");
    }
    check(stones[1] > stones[0] && stones[0] > 20, "a chimney has fewer faces in the lighter qualities: " + std::to_string(stones[0]) + ", " + std::to_string(stones[1]));
}

void check_the_windows() {
    constexpr double kSill = 2.1;  // so far below the opening its board begins
    const Room room = make_hall(kHouseWalls + 2, false);
    const BuiltHall built(room);
    const RoomWindows windows = find_windows(room.tiles(), built.relief, {}, RoomWindow::kLattice, 5);
    check(!windows.all.empty(), "a house has windows");
    for (const int number : kRooms) {
        uint32_t faces[2] = {};
        for (const bool fine : {false, true}) {
            Props props;
            props.width = props.height = kHallSize;
            props.cells = built.cells.props;
            PropBuilder builder(props, fine);
            trim_windows(builder, windows, house_room(number));
            builder.finish();
            const Props::Range range = props.between(Props::kHungUpper, -1e6, 1e6);
            faces[fine] = range.count;
            int before_glass = 0, far_out = 0;
            double hangs = -1e6;  // so far below the upper side of the sill the cloth goes
            for (size_t at = range.first * 4; at < (range.first + range.count) * 4; at++) {
                const Corner& corner = props.corners[at];
                if (matter_of_body(corner) == Matter::kShade) continue;
                const auto near = std::min_element(windows.all.begin(), windows.all.end(), [&](const RoomWindow& a, const RoomWindow& b) {
                    const auto far = [&](const RoomWindow& one) { return std::hypot(static_cast<double>(corner.x) - one.middle.x, static_cast<double>(corner.y) - one.middle.y); };
                    return far(a) < far(b);
                });
                const RoomWindow::Shape& shape = shape_of(near->style);
                const auto along = [&](const RoomWindow::Way& way) {
                    return (static_cast<double>(corner.x) - near->middle.x) * way.x + (static_cast<double>(corner.y) - near->middle.y) * way.y + (static_cast<double>(corner.z) - near->middle.z) * way.z;
                };
                const double right = along(near->along), down = along(near->down), out = along(near->out);
                before_glass += std::fabs(right) < 0.6 * static_cast<double>(shape.half) && std::fabs(down + 0.3 * static_cast<double>(shape.tall)) < 0.45 * static_cast<double>(shape.tall);
                far_out += out > 7;
                if (matter_of_body(corner) == Matter::kCloth) hangs = std::max(hangs, down - static_cast<double>(shape.tall) - kSill);
            }
            check(before_glass == 0, "room " + std::to_string(number) + ": nothing is before the upper panes of its windows");
            check(far_out == 0, "room " + std::to_string(number) + ": and nobody would walk against its sill");
            check(hangs < 0, "room " + std::to_string(number) + ": and its cloth ends on that, " + std::to_string(hangs));
        }
        check(faces[true] > faces[false] && faces[false] > 40, "room " + std::to_string(number) + ": its windows have frames, simpler ones in the lighter qualities");
    }
}

// For an eye that goes around him furniture makes way, and what somebody has hung on the wall behind it stays there.
void check_what_stays() {
    constexpr float kHalf = 12, kDeep = 9;
    constexpr int kFaces = 5;  // more than a tile has
    AllAround::set(true);
    const Room room = make_hall(kHouseWalls + 2, false);
    const BuiltHall built(room);
    const RoomWindows windows = find_windows(room.tiles(), built.relief, {}, RoomWindow::kLattice, 5);
    Props props;
    props.width = props.height = kHallSize;
    props.cells = built.cells.props;
    PropBuilder builder(props, true);
    trim_windows(builder, windows, house_room(kRooms[0]));
    // A board that leans on a window
    const RoomWindow::Way& at = windows.all.front().middle;
    const float x = static_cast<float>(at.x), y = static_cast<float>(at.y), high = static_cast<float>(at.z);
    const uint32_t wood = body_colour(0, 0, 255, Matter::kWood);
    std::vector<Corner> board;
    for (int i = 0; i < kFaces; i++) {
        for (const Corner& corner : {Corner{x - kHalf, y - kDeep, high, wood, 0, 0}, Corner{x + kHalf, y - kDeep, high, wood, 0, 0}, Corner{x + kHalf, y + kDeep, 0, wood, 0, 0}, Corner{x - kHalf, y + kDeep, 0, wood, 0, 0}}) board.push_back(corner);
    }
    builder.add_body({Props::kOnUpper, builder.row_of(at.y)}, board);
    while (builder.step()) {}
    builder.finish();
    AllAround::set(false);
    int with_board = 0, with_window = 0, with_both = 0;
    for (const Props::Whole& whole : props.wholes) {
        bool stands = false, hangs = false;
        for (uint32_t i = whole.first; i < whole.first + whole.count; i++) (props.quads[i].group == Props::kHungUpper ? hangs : stands) = true;
        with_board += stands, with_window += hangs, with_both += stands && hangs;
    }
    check(with_board > 0 && with_window > 0 && with_both == 0, "what leans on a window makes way without it: " + std::to_string(with_board) + ", " + std::to_string(with_window) + ", " + std::to_string(with_both));
}

// Flat enough to walk along the wall that they hang on, and between its crown and its foot
void check_the_things() {
    for (int kind = HouseRoom::kNothing + 1; kind < HouseRoom::kKinds; kind++) {
        const std::string name = "thing " + std::to_string(kind);
        size_t faces[2] = {};
        for (const bool fine : {false, true}) {
            ModelSpace space;
            space.right = {1, 0, 0}, space.down = {0, 0, -1}, space.out = {0, 1, 0};
            std::vector<Corner> corners;
            Modeller model(space, fine, corners);
            add_thing(model, static_cast<HouseRoom::Kind>(kind), fine);
            faces[fine] = corners.size() / 4;
            double wide = 0, highest = -1e6, lowest = 1e6, out = 0;
            std::set<long> folds;  // how far out the cloth of a cloak is at its lower end
            for (const Corner& corner : corners) {
                if (matter_of_body(corner) == Matter::kCloth && static_cast<double>(corner.z) < -25) folds.insert(std::lround(static_cast<double>(corner.y) * 10));
                wide = std::max(wide, std::fabs(static_cast<double>(corner.x)));
                highest = std::max(highest, static_cast<double>(corner.z));
                lowest = std::min(lowest, static_cast<double>(corner.z));
                out = std::max(out, static_cast<double>(corner.y));
            }
            check(wide <= wide_of(static_cast<HouseRoom::Kind>(kind)) / 2 + 0.5, name + ": it is as wide as it says, " + std::to_string(wide));
            check(highest <= 0 && lowest >= -30, name + ": it hangs between the beam and the skirting, " + std::to_string(highest) + " to " + std::to_string(lowest));
            check(out < 7, name + ": it is flat, " + std::to_string(out));
            check(kind != HouseRoom::kCloak || *folds.rbegin() - *folds.begin() > 15, name + ": and yet a cloak hangs in folds that one sees");
        }
        check(faces[true] > faces[false] && faces[false] > 5, name + ": with fewer faces for the lighter qualities");
    }
}

// The mugs of the pub hang from their hooks by the handles. So each handle lies in its hook, and nothing else of the mug is as high.
void check_the_mugs() {
    for (const bool fine : {false, true}) {
        ModelSpace space;
        space.right = {1, 0, 0}, space.down = {0, 0, -1}, space.out = {0, 1, 0};
        std::vector<Corner> corners;
        Modeller model(space, fine, corners);
        add_thing(model, HouseRoom::kMugs, fine);
        // What hangs together from corner to corner, and how far it goes to the left, to the right, down and up
        struct Part {
            float left = 1e6f, right = -1e6f, low = 1e6f, high = -1e6f;
        };
        std::vector<size_t> part(corners.size() / 4);
        const auto first_of = [&](size_t face) {
            while (part[face] != face) face = part[face];
            return face;
        };
        std::map<std::array<long, 3>, size_t> known;
        for (size_t at = 0; at < corners.size(); at++) {
            const Corner& corner = corners[at];
            if (at % 4 == 0) part[at / 4] = at / 4;
            const auto [found, is_new] = known.insert({{std::lround(corner.x * 50), std::lround(corner.y * 50), std::lround(corner.z * 50)}, at / 4});
            if (!is_new) part[first_of(at / 4)] = first_of(found->second);
        }
        std::map<size_t, Part> parts;
        for (size_t at = 0; at < corners.size(); at++) {
            Part& its = parts[first_of(at / 4)];
            its = {std::min(its.left, corners[at].x), std::max(its.right, corners[at].x), std::min(its.low, corners[at].z), std::max(its.high, corners[at].z)};
        }
        std::map<long, std::pair<float, float>> hooks;  // where each is, how low it goes, and how high the mug below it
        for (const auto& [face, its] : parts) {
            if (its.right - its.left > 1) continue;
            auto& [low, high] = hooks.insert({std::lround((its.left + its.right) * 5), {0.0f, -1e6f}}).first->second;
            low = std::min(low, its.low);
            for (const auto& [other, mug] : parts) {
                if (mug.right - mug.left > 1 && mug.right - mug.left < 8 && mug.left < its.left && mug.right > its.right) high = std::max(high, mug.high);
            }
        }
        check(hooks.size() == 4, "the pub has four hooks for its mugs, " + std::to_string(hooks.size()));
        for (const auto& [place, hook] : hooks) {
            const float over = hook.second - hook.first;  // the two are so thick, one upon the other
            check(over > 0.6f && over < 1.5f, "the mug at " + std::to_string(place / 10) + " hangs in its hook by the handle, " + std::to_string(over));
        }
    }
}

void check_the_people() {
    const auto same = [](const HouseRoom& a, const HouseRoom& b) {
        int things = 0, both = 0;
        for (const HouseRoom::Thing& one : a.things) {
            things += one.kind != HouseRoom::kNothing;
            both += one.kind != HouseRoom::kNothing && std::any_of(std::begin(b.things), std::end(b.things), [&](const HouseRoom::Thing& other) { return other.kind == one.kind; });
        }
        return things > 0 && both == things;
    };
    for (const int room : kRooms) {
        const HouseRoom& home = house_room(room);
        check(home.room == room, "somebody lives in room " + std::to_string(room));
        for (const int other : kRooms) check(other == room || !same(home, house_room(other)), "and rooms " + std::to_string(room) + " and " + std::to_string(other) + " are not those of one person");
    }
    check(house_room(0).room == -1, "nobody lives in the street");
}

void check_the_boards() {
    int knots = 0, splits = 0, proud = 0, warped = 0, loose = 0;
    float lowest = 1, highest = 0;
    for (int number = 0; number < 300; number++) {
        const float wide = 8 + static_cast<float>(number % 14), tall = 3.8f;
        const Board board = saw_board(wide, tall, [&](int which) { return static_cast<float>(chance(number, 7, which)); });
        knots += board.knot > 0;
        for (int i = 0; i < 2; i++) splits += board.splits[i] > 0, lowest = std::min(lowest, board.splits[i] > 0 ? board.splits[i] / Board::kLongestSplit : 1);
        check(board.knot <= 0 || (std::fabs(board.knot_x) < wide - 1 && std::fabs(board.knot_y) < tall), "a branch has grown inside of its board");
        proud += board.proud > 0, warped += std::fabs(board.cups) > 0.1f, loose += board.curls[0] > 0 || board.curls[1] > 0;
        highest = std::max(highest, std::fabs(board.cups) + board.proud + std::max(board.curls[0], board.curls[1]));
        for (const auto& nail : board.nails) check(nail[0] > 1 && nail[0] < wide && nail[1] > 1 && nail[1] < tall, "and its nails go through it");
    }
    check(proud > 20 && proud < 90 && warped > 30 && warped < 110 && loose > 40 && loose < 130, "most lie flat, and here and there one has come up, warped or let go of its nails: " + std::to_string(proud) + ", " + std::to_string(warped) + ", " + std::to_string(loose));
    check(highest < 0.85f, "none so far that its height has no room in the picture, " + std::to_string(highest));
    check(knots > 60 && knots < 180 && splits > 60 && splits < 300 && lowest > 0.2f, "some boards have a knot, and some have split: " + std::to_string(knots) + ", " + std::to_string(splits));
}

}  // namespace

int main() {
    check_the_walls();
    check_the_hidden();
    check_behind_things();
    check_the_blocks();
    check_the_dust();
    check_the_storey();
    check_all_four_sides();
    check_between_two_halves();
    check_the_ends();
    check_the_chimney();
    check_the_windows();
    check_what_stays();
    check_the_things();
    check_the_mugs();
    check_the_people();
    check_the_boards();
    return result();
}
