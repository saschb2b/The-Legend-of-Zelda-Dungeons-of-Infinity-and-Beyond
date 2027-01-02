// What one walks on: which tiles are ground (view/ground_reader.h), how stones lie there (view/ground_slabs.h), what lies about on them
// (view/ground_litter.h), what rises from it (view/ground_form.h, view/relief_builder.h), and in which steps all of that comes. What it looks like:
// view_floors.cpp. Without a window.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "ground_room.h"
#include "system_checks.h"
#include "view/ground_edges.h"
#include "view/ground_leaves.h"
#include "view/ground_snow.h"
#include "view/ground_soft.h"
#include "view/ground_use.h"
#include "view/leaf_fall.h"
#include "view/relief_builder.h"

using namespace beyond;

namespace {

void test_tiles() {
    const auto is = [](int column, int row, Style::Kind kind) { return ground_tile(tile(column, row)).ground == kind; };
    check(is(42, 4, Style::kCastle) && is(48, 4, Style::kRose), "the first area has slabs above and others below");
    check(is(43, 5, Style::kCastle) && ground_tile(tile(43, 5)).pattern == 3, "with their place in the pattern");
    check(is(42, 4 + 6 * 6, Style::kDunes) && is(48, 4 + 6 * 10, Style::kVeined), "and so has every other one");
    check(is(42, 6, static_cast<Style::Kind>(Style::kKerbs)) && is(111, 6 + 6 * 3, static_cast<Style::Kind>(Style::kCloths + 3)) && is(110, 8 + 6 * 9, static_cast<Style::Kind>(Style::kHems + 9)),
          "inlays, carpets and hems belong to their area");
    check(is(30, 80, Style::kPavement) && is(37, 78, Style::kTrodden) && is(22, 1, Style::kSpikes) && is(135, 88, Style::kScales), "and what lies elsewhere on the sheet is known, too");
    check(ground_tile(tile(42, 4) | kTileMirrored).ground == Style::kNothing && is(3, 78, Style::kNothing), "but no roof, nor anything that is turned around");
    check(is_part_of_ground(tile(32, 80)) && is_part_of_ground(tile(34, 81)) && !is_part_of_ground(tile(35, 81)) && !is_part_of_ground(0), "stones that lie alone are known");
    check(!is_part_of_ground(tile(42, 82)) && !is_part_of_ground(tile(104, 0)), "but no bones");
}

void test_reading() {
    Room room(16, 12);
    room.lay(Map::kFloor, 1, 1, 14, 10, 42, 4);
    room.lay(Map::kWater, 5, 4, 6, 4, 52, 2);
    room.at(Map::kWalls, 12, 3) = tile(110, 80);
    GroundPlan plan = room.read();
    check(plan.ground(20, 20) == Style::kCastle && plan.ground(6 * kTile, 6 * kTile) == Style::kPlates && plan.ground(2, 2) == Style::kNothing, "what lies on top counts, and a wall is no ground");
    const auto is_bare = [&](int column, int row) { return plan.bare[static_cast<size_t>(row * plan.columns + column)] != 0; };
    check(is_bare(3, 3) && !is_bare(12, 3) && !is_bare(0, 0), "a tile with something on it is not bare");
    room.cells.props.resize(static_cast<size_t>(3 * 16 * 12));
    room.cells.props[static_cast<size_t>((RoomTiles::plane_of(Map::kWalls) * 12 + 3) * 16 + 12)].prop.shape = Prop::kStand;
    check(room.read().bare[3 * 16 + 12], "but one with a body on it is");
    const auto count = [&](uint8_t kind) { return std::count_if(plan.stones.begin(), plan.stones.end(), [&](const GroundPlan::Stone& stone) { return stone.ground == kind; }); };
    check(count(Style::kPlates) >= 6 && count(Style::kPlates) <= 12 && count(Style::kCastle) > 20, "every stone of the drawing is found once");
    check(Room(16, 12).read().empty(), "a room without any ground has none");

    Room village(16, 12);
    village.lay(Map::kFloor, 1, 1, 14, 10, 44, 4 + 6 * 5);
    village.lay(Map::kDecor, 6, 4, 2, 2, 33, 80);
    check(village.read(true).ground(40, 40) == Style::kGarden && village.read().ground(40, 40) == Style::kClay, "under the sky a floor of clay is a garden");
    plan = village.read(true);
    check(plan.stones.size() == 1 && plan.stones[0].ground == Style::kSteps && std::fabs(plan.stones[0].x - 56) < 1 && std::fabs(plan.stones[0].y - 40) < 1 && plan.bare[4 * 16 + 6],
          "with one stone that lies alone there, and nothing else on it");
    village.lay(Map::kDecor, 6, 4, 2, 2, 30, 82);
    village.lay(Map::kDecor, 10, 4, 2, 1, 30, 83);
    plan = village.read(true);
    check(plan.stones.size() == 2 && plan.stones[0].corner_y[4] - plan.stones[0].corner_y[0] > 12 && plan.stones[1].corner_y[4] - plan.stones[1].corner_y[0] < 7, "the two halves of a slab are one stone, a half alone is a small one");
}

// The last kerb in one room, the sandy way in the next. Both must see the same stones.
void test_end_of_street() {
    Room both(32, 16);
    both.lay(Map::kFloor, 0, 0, 32, 16, 44, 34);
    both.lay(Map::kFloor, 1, 5, 13, 6, 30, 80);
    for (const int row : {4, 11}) both.lay(Map::kWater, 1, row, 14, 1, 32, 80, 1, 1);
    both.lay(Map::kWater, 14, 5, 1, 6, 32, 80, 1, 1);
    both.lay(Map::kWater, 17, 6, 14, 4, 37, 78, 1, 1);
    Room side(16, 16);
    const auto read = [&](int first, bool outdoors) {
        RoomTiles tiles = both.tiles(outdoors);
        tiles.column = first;
        tiles.x = first * kTile;
        tiles.columns = side.columns;
        return read_ground(Sheet(), pictures(), tiles, side.cells, true, first);
    };
    const GroundPlan west = read(0, true), east = read(16, true);
    check(west.ends.size() == 1 && east.ends.size() == 1, "both rooms see where the street ends");
    check(west.ground(127, 64) == Style::kTrodden && east.ground(0, 64) == Style::kTrodden && east.ground(0, 44) == Style::kGarden, "feet have worn a narrow way across the border");
    int first = 116, widest = 0;
    for (int x = 8; x < 116; x++) {
        int wide = 0;
        for (int y = 40; y < 88; y++) wide += west.ground(x, y) == Style::kTrodden;
        if (wide > 0) first = std::min(first, x);
        widest = std::max(widest, wide);
    }
    check(116 - first >= 90 && widest <= 24, "the way reaches far back into the joints but takes at most half the width");
    int loose = 0;
    for (const GroundPlan::Stone& one : west.stones) {
        if (one.x < 120 || one.buried == 0) continue;
        loose++;
        check(std::any_of(east.stones.begin(), east.stones.end(), [&](const GroundPlan::Stone& other) {
            return std::fabs(one.x - (128 + other.x)) < 0.001f && one.y == other.y && one.buried == other.buried;
        }), "each loose stone is the same one on both sides");
    }
    check(loose > 0, "some of the last stones have rolled on");
    check(read(0, false).ends.empty(), "the same paving indoors stays whole");
    both.at(Map::kDecor, 15, 8) = tile(15, 80);
    check(read(0, true).ends.empty() && read(16, true).ends.empty(), "the kerb before a doorstep stays whole");
}

// Before a door in the mines, and the curtains before that of the golden shop
void test_doors() {
    Room room(16, 12);
    room.lay(Map::kFloor, 1, 1, 14, 10, 44, 58);
    const GroundPlan bare = room.read();
    room.at(Map::kDecor, 7, 5) = tile(15, 80), room.at(Map::kDecor, 8, 5) = tile(16, 80);
    const GroundPlan plan = room.read();
    const Grit grit;
    constexpr int kTop = 5 * kTile, kLeft = 7 * kTile;
    GroundEdges edges(plan, grit, 1, lay_slabs(plan));
    edges.find(kTop, kTop + kTile);
    int own = 0;
    for (int at = 0; at < 12 * 5; at++) {
        const Slab* const slab = edges.slab(kLeft + 2 + at % 12, kTop + 1 + at / 12);
        own += slab && slab->ground == Style::kDoorstep;
    }
    check(own == 12 * 5, "all of a doorstep lies on the rock");

    for (const int column : {14, 17}) {
        room.lay(Map::kDecor, 7, 5, 2, 1, column, 88, 1, 1);
        const GroundPlan below = room.read();
        check(is_part_of_ground(tile(column, 88)) && below.drawn == bare.drawn && below.grounds == bare.grounds, "a curtain has no colours for what it stands on");
    }
}

// The one through the mines, which lies over rock
void test_path() {
    Room room(24, 12);
    room.lay(Map::kFloor, 0, 0, 24, 12, 44, 58);
    room.lay(Map::kWater, 9, 0, 6, 12, 37, 78, 1, 1);
    room.at(Map::kWater, 12, 6) = tile(35, 76);
    const GroundPlan plan = room.read();
    bool is_there = true;
    for (int y = 0; y < plan.height(); y++) {
        for (int x = 9 * kTile; x < 15 * kTile; x++) is_there = is_there && plan.ground(x, y) == Style::kTrodden;
    }
    check(is_there && plan.ground(8 * kTile, 40) == Style::kRock, "a path goes on below the stones on it");
    const std::vector<Slab> slabs = lay_slabs(plan);
    check(std::count_if(slabs.begin(), slabs.end(), [](const Slab& slab) { return slab.count > 0; }) > 20 &&
              std::all_of(slabs.begin(), slabs.end(), [](const Slab& slab) { return slab.count == 0 || slab.right < 11 * kTile || slab.left > 13 * kTile; }),
          "and nothing of the rock below it shows");
}

// Floors go on below walls, and a whole one lies below the upper floor. Nobody sees them there, so they need no paint.
void test_hidden() {
    constexpr int kSide = 34, kHall = 14;  // a hall in one corner, and wall everywhere else
    Room room(kSide, kSide);
    room.lay(Map::kFloor, 0, 0, kSide, kSide, 42, 4);
    room.lay(Map::kFloorLower, 0, 0, kSide, kSide, 46, 4);
    for (uint16_t& cell : room.cells.grid.cells) cell = kCellWall | kCellCover;
    for (int at = 0; at < square_of(kHall); at++) room.cells.grid.cell(at % kHall + 1 + kRim, at / kHall + 1 + kRim) = kCellCover | kCellInner;
    const auto is_painted = [](const Painted& floor, int column, int row) {
        int count = 0;
        for (int at = 0; at < square_of(kTile); at++) count += floor.picture.rgba[static_cast<size_t>(((row * kTile + at / kTile) * floor.picture.width + column * kTile + at % kTile) * 4 + 3)] == 1;
        return count == square_of(kTile);
    };
    const Painted upper = paint(room.read());
    check(is_painted(upper, 1, 1) && is_painted(upper, kHall, kHall) && is_painted(upper, kHall + 3, 5), "a floor is painted as far as one sees it, and a little below the walls");
    check(!is_painted(upper, kHall + 6, 5) && !is_painted(upper, 5, kSide - 1), "but not where nobody ever sees it");
    check(room.read(false, false).empty(), "a lower floor that is covered everywhere is none");
    check(!room.read(true, false).empty() && is_painted(paint(room.read(true)), 5, kSide - 1), "under the sky everything is painted");

    // The upper floor breaks away in one place. Below its edge one sees some tiles of the lower one that lie behind it.
    for (const int column : {5, 6}) room.cells.grid.cell(column + kRim, 6 + kRim) = kCellInner;
    const Painted lower = paint(room.read(false, false));
    check(is_painted(lower, 5, 6) && is_painted(lower, 6, 9) && !is_painted(lower, 5, 14) && !is_painted(lower, 14, 6), "through a hole one sees the lower floor, and it is painted around there");
    // What is painted looks as if everything were.
    GroundPlan all = room.read(true, false);
    all.whole = all.number;  // As under the sky, but with the stones of this room
    const Painted whole = paint(all);
    bool all_same = true;
    for (int at = 0; at < square_of(3 * kTile * 3); at++) {
        const size_t texel = static_cast<size_t>(((5 * kTile * 3 + at / (3 * kTile * 3)) * whole.skin.width + 4 * kTile * 3 + at % (3 * kTile * 3)) * 4 + 2);
        all_same = all_same && lower.skin.rgba[texel] == whole.skin.rgba[texel];
    }
    check(all_same, "with the same stones as if all of it were");
}

// A floor from which a tile is missing, because it broke away or a hole is there, is the same floor everywhere else.
void test_missing_tile() {
    bool all_stay = true;
    for (const auto& [column, row] : {std::pair(42, 4), {42, 10}, {42, 16}, {42, 22}, {42, 28}, {42, 34}, {42, 46}, {42, 64}, {135, 88}}) {
        Room room(20, 16);
        room.lay(Map::kFloor, 1, 1, 18, 14, column, row);
        const std::vector<Slab> whole = lay_slabs(room.read());
        room.at(Map::kFloor, 9, 8) = 0;
        const std::vector<Slab> less = lay_slabs(room.read());
        for (const Slab& slab : whole) {
            if (std::hypot(slab.x - 76, slab.y - 68) < 44) continue;
            const auto same = [&](const Slab& other) { return other.x == slab.x && other.y == slab.y && other.wide == slab.wide && other.lift == slab.lift && other.colour.red == slab.colour.red; };
            all_stay = all_stay && std::any_of(less.begin(), less.end(), same);
        }
    }
    check(all_stay, "stones far from a missing tile stay as they lie");
}

// Blood and bones lie on the floor, and as often as not they are the mirrored picture of others.
void test_remains() {
    Room room(12, 10);
    room.lay(Map::kFloor, 1, 1, 10, 8, 42, 4 + 6 * 11);
    const GroundPlan bare = room.read();
    room.at(Map::kWater, 4, 4) = tile(104, 0);
    room.at(Map::kWater, 7, 4) = tile(104, 0) | kTileMirrored;
    const GroundPlan plan = room.read();
    const auto shade = [&](int column, int x) { return static_cast<int>(plan.lies_at(column * kTile + x, 4 * kTile + 3) & 255); };
    check(shade(4, 0) == 30 && shade(4, 7) == 120 && shade(7, 0) == 120 && shade(7, 7) == 30 && shade(5, 3) == 0, "what lies on a floor lies there as it is drawn, or mirrored");
    check(plan.grounds == bare.grounds && plan.stones.size() == bare.stones.size(), "and the floor goes on below it");
}

// What lies about lies on its own ground, along the walls, and stays flat.
void test_litter() {
    static const Grit grit;
    Room room(30, 24);
    room.lay(Map::kFloor, 1, 1, 28, 22, 42, 4 + 6 * 2);
    for (int i = 0; i < 6 * 6; i++) room.at(Map::kFloor, 12 + i % 6, 9 + i / 6) = tile(111, 6 + 6 * 2);
    const GroundPlan plan = room.read();
    const GroundUse use(plan);
    const std::vector<GroundPiece> pieces = scatter(plan, use);
    bool all_there = true, all_aside = true, all_low = true;
    for (const GroundPiece& piece : pieces) {
        for (const float end : {-1.0f, 0.0f, 1.0f}) {
            const float x = piece.x + end * piece.half * piece.across, y = piece.y + end * piece.half * piece.down;
            all_there = all_there && plan.ground(static_cast<int>(x), static_cast<int>(y)) == Style::kPrison;
        }
        const float beside = std::min({piece.x, piece.y, static_cast<float>(plan.width()) - piece.x, static_cast<float>(plan.height()) - piece.y}) - kTile;
        all_aside = all_aside && (beside < 30 || piece.what == Style::kChip) && use.walked()[static_cast<size_t>(static_cast<int>(piece.y) / GroundUse::kStep * use.across() + static_cast<int>(piece.x) / GroundUse::kStep)] < 0.95f;
        GroundPlace here;
        GroundTexel texel;
        const GroundTouch middle = touch(piece, piece.x - piece.bend * piece.down, piece.y + piece.bend * piece.across);
        lay_piece(piece, middle, here, texel);
        all_low = all_low && middle.in > 0.9f && texel.high > 0 && texel.high < 0.6f && touch(piece, piece.left - 1, piece.top - 1).in < 0;
    }
    check(pieces.size() > 8 && pieces.size() < 600, "straw has gathered in a cell");
    check(all_there, "no straw lies over a carpet or a wall");
    check(all_aside, "nor in the middle of the room, where only a chip of the stone may lie");
    check(all_low, "and all of it is flat");

    Room ruins(40, 30);
    ruins.lay(Map::kFloor, 1, 1, 38, 28, 42, 4 + 6 * 7);
    const GroundPlan old = ruins.read();
    int roots = 0, astray = 0;
    for (const GroundPiece& piece : scatter(old, GroundUse(old))) {
        if (piece.what != Style::kRoot) continue;
        roots++;
        for (const float along : {-0.6f, 0.0f, 0.6f, 1.0f}) {
            astray += old.ground(static_cast<int>(piece.x + along * piece.half * piece.across), static_cast<int>(piece.y + along * piece.half * piece.down)) == Style::kNothing;
        }
    }
    check(roots > 4 && astray == 0, "roots grow over the floor of the ruins, and nowhere else");
}

void test_form() {
    Room room(20, 16);
    room.lay(Map::kFloor, 1, 1, 18, 14, 42, 4 + 6 * 6);
    for (int i = 0; i < 4 * 4; i++) room.at(Map::kFloor, 8 + i % 4, 6 + i / 4) = tile(111, 6 + 6 * 6);
    for (int row = 6; row < 10; row++) room.at(Map::kFloor, 0, row) = room.at(Map::kFloor, 19, row) = tile(42, 4 + 6 * 6);
    room.at(Map::kWater, 9, 7) = tile(104, 0);
    const GroundPlan plan = room.read();
    check(plan.sort(9 * kTile + 4, 7 * kTile + 4) == Style::kCloth && plan.lies_at(9 * kTile + 4, 7 * kTile + 4) && !plan.lies_at(7 * kTile, 7 * kTile + 4), "blood lies on a carpet, which goes on below it");
    const GroundForm form = find_form(plan, GroundUse(plan));
    check(std::fabs(form.height_at(10 * kTile, 8 * kTile) - GroundForm::kCloth) < 0.01f && form.is_cloth(8, 6) && !form.is_cloth(7, 6), "a carpet has its thickness");
    const auto [least, most] = std::minmax_element(form.heights.begin(), form.heights.end());
    check(*least >= 0 && *most > 1.5f && *most < 16, "sand lies in heaps");
    bool all_open = true;
    for (int row = 6; row <= 10; row++) all_open = all_open && form.height(0, row) == 0 && form.height(20, row) == 0;
    check(all_open, "but not in the ways through doors");
}

// The model of a room whose walls are solid
Relief build(Room& room) {
    for (uint16_t& cell : room.cells.grid.cells) {
        if (cell & kCellWall) cell |= kCellRoof | kCellAbove;
    }
    const GroundPlan plan = room.read();
    ReliefBuilder builder(room.cells.grid, {}, false);
    builder.set_ground(true, plan.most, find_form(plan, GroundUse(plan)), true);
    while (builder.step()) {}
    return builder.take();
}

void test_heaps() {
    Room room(20, 16);
    room.lay(Map::kFloor, 1, 1, 18, 14, 42, 4 + 6 * 6);
    const Relief relief = build(room);
    // Of the floor, which lies between the walls
    std::vector<const Corner*> quads;
    for (size_t at = 0; at < relief.corners.size(); at += 4) {
        const Corner* const quad = &relief.corners[at];
        const float across = (quad[0].x + quad[1].x) / 2 - relief.x, down = (quad[1].y + quad[2].y) / 2 - relief.y;
        const bool is_floor = std::min(across, down) > (kRim + 1) * kTile && across < (kRim + 19) * kTile && down < (kRim + 15) * kTile && quad[1].z >= 0;
        if (is_floor && quad[0].x > quad[1].x && quad[2].y > quad[1].y && quad[1].x == quad[2].x) quads.push_back(quad);
    }
    int small = 0, apart = 0;
    for (const Corner* const quad : quads) {
        small += quad[0].x - quad[1].x < kTile / 2;
        for (int side = 0; side < 4; side++) {
            const Corner &from = quad[side], &to = quad[(side + 1) % 4];
            const float long_x = to.x - from.x, long_y = to.y - from.y, all = long_x * long_x + long_y * long_y;
            for (const Corner* const other : quads) {
                for (int i = 0; i < 4; i++) {
                    const float x = other[i].x - from.x, y = other[i].y - from.y, part = (x * long_x + y * long_y) / all;
                    if (x * long_y != y * long_x || part < 0 || part > 1) continue;
                    apart += std::fabs(from.z + (to.z - from.z) * part - other[i].z) > 0.01f;
                }
            }
        }
    }
    check(small > 100, "heaps at walls are laid in small pieces");
    check_same(apart, 0, "places where sand gapes");
}

void test_spikes() {
    Room room(14, 12);
    room.lay(Map::kFloor, 1, 1, 12, 10, 42, 70);
    room.lay(Map::kWater, 5, 4, 4, 2, 20, 0, 1);
    const Relief relief = build(room);
    const GroundForm& form = relief.forms[1];
    const Pixels painted = paint(room.read()).picture;
    int blades = 0;
    bool all_own = true, all_steel = true, all_upright = true, in_order = true;
    float last = 0;
    for (size_t at = 0; at < relief.corners.size(); at += 4) {
        const Corner* const quad = &relief.corners[at];
        if (static_cast<int>(quad[0].v / Relief::kMatter) != Matter::kBlade) continue;
        blades++;
        const float x = quad[0].u, y = std::fmod(quad[0].v, Relief::kMatter), foot = quad[2].y;
        const int column = static_cast<int>(std::floor(x / kTile)) - kRim, row = static_cast<int>(std::floor(y / kTile)) - kRim;
        all_own = all_own && form.has_spikes(column, row) && x == std::floor(x) + 0.5f && y == std::floor(y) + 0.5f;
        all_upright = all_upright && quad[0].y == foot && quad[0].z == GroundForm::kBladeQuad && quad[2].z == 0 && quad[0].x - x == x - quad[1].x && quad[3].x == quad[0].x;
        // The blade is high and wide enough to hide that pixel.
        all_upright = all_upright && foot > y + 0.5f && foot - y < 2.5f;
        in_order = in_order && foot > last - kTile / 2;  // those on one row of tiles stand beside each other
        last = foot;
        const uint8_t* const pixel = &painted.rgba[(static_cast<size_t>(y - kRim * kTile) * static_cast<size_t>(painted.width) + static_cast<size_t>(x - kRim * kTile)) * 4];
        all_steel = all_steel && pixel[0] > 220 && pixel[1] > 220 && pixel[2] > 220;
    }
    check_same(blades, 2 * 8, "blades on eight tiles");
    check(all_own, "each reads one pixel of its own tile");
    check(all_steel, "which is painted as bright steel");
    check(all_upright, "they stand upright and turn their broad side to us, before that pixel");
    check(in_order, "and those further back come first");
}

void test_lava() {
    Room room(24, 14);
    for (uint16_t& cell : room.cells.grid.cells) cell &= static_cast<uint16_t>(~kCellCover);  // there is no upper floor
    room.lay(Map::kFloorLower, 1, 1, 22, 12, 44, 4 + 6 * 9);
    room.lay(Map::kFloorLower, 10, 5, 4, 4, 0, 0, 1, 1);
    const GroundPlan cold = room.read(false, false);
    room.lay(Map::kLava, 10, 5, 4, 4, 9, 60);
    const GroundPlan hot = room.read(false, false);
    const auto glowing = [](const GroundPlan& plan, float reach) {
        const GroundSkin skin = paint(plan).skin;
        int count = 0;
        for (int at = 0; at < skin.width * skin.height; at++) {
            const float x = static_cast<float>(at % skin.width) / 3, y = static_cast<float>(at / skin.width) / 3;
            const float far = std::hypot(std::max({10 * kTile - x, x - 14 * kTile, 0.0f}), std::max({5 * kTile - y, y - 9 * kTile, 0.0f}));
            count += far <= reach && skin.rgba[static_cast<size_t>(at) * 4 + 1] < 118;
        }
        return count;
    };
    check(cold.fire.empty() && glowing(cold, 1000) == 0, "rock does not glow by itself");
    check(glowing(hot, 26) > 100 && glowing(hot, 26) == glowing(hot, 1000), "but beside lava its joints do, and only there");
    Room dunes(12, 10);
    dunes.lay(Map::kFloor, 1, 1, 10, 8, 42, 4 + 6 * 6);
    check(dunes.read().keeps == 1 && hot.keeps == 0, "feet sink into sand and not into rock");
    dunes.lay(Map::kWater, 4, 3, 4, 4, 111, 6, 1, 1);
    const Painted carpet = paint(dunes.read());
    const auto loose = [&](int column, int row) { return (0.6f - static_cast<float>(carpet.skin.rgba[static_cast<size_t>(((row * kTile + 4) * 3 * carpet.skin.width + (column * kTile + 4) * 3) * 4)]) / 255) / 0.14f; };
    check(loose(2, 2) > 0.95f && loose(6, 5) > 0.25f && loose(6, 5) < 0.5f, "and less deep into a carpet that lies on it");
    GroundTexel slab, sand;
    slab.gloss = 0.08f, sand.gloss = 0.05f, sand.bare = 0;
    const Style &tiles = style_of(Style::kTiles), &dune = style_of(Style::kDunes);
    check(loose_at(tiles, slab) == 0 && loose_at(tiles, sand) > 0.9f && loose_at(dune, slab) > 0.9f, "a slab is not loose, however dull it is, and the sand on it is: " + std::to_string(loose_at(tiles, slab)));
}

void test_rails() {
    Room mine(40, 24);
    mine.lay(Map::kFloor, 1, 1, 38, 22, 42, 4 + 6 * 9);
    const auto walked = [&](float x, float y) {
        const GroundUse use(mine.read());
        return use.walked()[static_cast<size_t>(static_cast<int>(y) / GroundUse::kStep * use.across() + static_cast<int>(x) / GroundUse::kStep)];
    };
    const float before = walked(7 * kTile, 5 * kTile);
    mine.lay(Map::kWater, 6, 3, 2, 18, 122, 76);
    check(before < 0.2f && walked(7 * kTile, 5 * kTile) > 0.8f && walked(20 * kTile, 5 * kTile) < 0.2f, "between rails the ground is trodden");
}

// As short as the way from pixel to pixel is, whatever lies in between, and no further than one wants to know
void test_distances() {
    constexpr int kWide = 34, kTall = 22;
    constexpr float kMost = 7;
    std::vector<uint8_t> inside(static_cast<size_t>(kWide * kTall));
    for (int at = 0; at < kWide * kTall; at++) inside[static_cast<size_t>(at)] = (std::hypot(at % kWide - 9, at / kWide - 8) < 6 || (at % kWide > 24 && at / kWide > 15)) && at % 41 != 0;
    EdgeField field(inside, kWide, kTall, kMost);
    while (field.step(40)) {}
    const std::vector<float> found = field.take();
    bool all_right = true;
    for (int at = 0; at < kWide * kTall; at++) {
        const bool own = inside[static_cast<size_t>(at)];
        float least = kMost;
        for (int other = 0; other < kWide * kTall; other++) {
            const float across = static_cast<float>(std::abs(at % kWide - other % kWide)), down = static_cast<float>(std::abs(at / kWide - other / kWide));
            if (inside[static_cast<size_t>(other)] != own) least = std::min(least, std::max(across, down) + 0.4142f * std::min(across, down));
        }
        all_right = all_right && std::fabs(found[static_cast<size_t>(at)] - (own ? least - 0.5f : 0.5f - least)) < 0.01f;
    }
    check(all_right, "every pixel knows how far it is to an edge");
}

// A room that is only near is read and painted in short steps, and they are few where there is little to paint.
void test_steps() {
    // Between two of them the game goes on, and may lay its maps somewhere else.
    Room large(60, 50);
    large.lay(Map::kFloor, 1, 1, 58, 48, 42, 4);
    large.lay(Map::kWater, 9, 9, 12, 2, 104, 0, 12, 2);
    const Sheet sheet;
    GroundReader reader(sheet, pictures(), large.cells, true, 7);
    int parts = 0;
    for (bool goes_on = true; goes_on; parts++) {
        const Room now = large;
        goes_on = reader.step(now.tiles());
    }
    const GroundPlan read = reader.take(), at_once = large.read();
    check(parts > 12 && !read.empty() && read.grounds == at_once.grounds && read.drawn == at_once.drawn && read.upon == at_once.upon && read.stones.size() == at_once.stones.size() && read.walls == at_once.walls,
          "a floor that is read in " + std::to_string(parts) + " steps is the same as one that is read at once");

    static const Grit grit;
    const auto count = [](const Room& room) {
        GroundPainter painter(room.read(), grit, 3, false);
        int steps = 0;
        while (painter.step()) steps++;
        return steps;
    };
    Room hall(40, 30), bridge(40, 30);
    hall.lay(Map::kFloor, 1, 1, 38, 28, 42, 4);
    bridge.lay(Map::kFloor, 1, 14, 38, 2, 42, 4);
    const int all = count(hall), few = count(bridge);
    check(all > 40 && few < all / 2, "a large floor is painted in many steps, a bridge in few: " + std::to_string(all) + " and " + std::to_string(few));

    // The graphics processor gets every strip as soon as it is done. What somebody sees comes first, whenever he comes and wherever he goes.
    for (const bool is_lit : {false, true}) {
        const int fine = is_lit ? 2 : 3, width = hall.columns * kTile, height = hall.rows * kTile;
        const Painted whole = paint(hall.read(), fine, is_lit);
        using Lines = GroundPainter::Lines;
        for (const int comes : {-1, 0, 30}) {  // so many lines are finished when he does, or never
            constexpr int kPortion = 6000;  // texels
            constexpr Lines kSeen = {90, 141}, kThen = {70, 121};
            GroundPainter painter(hall.read(), grit, fine, is_lit);
            Lines seen = comes == 0 ? kSeen : Lines();
            std::vector<int> times(static_cast<size_t>(height));  // how often each line has come
            bool all_same = true, is_told = true, is_first = true, is_counted = true;
            int longest = 0;
            const auto go_on = [&] {
                painter.begin_with(seen.top, seen.bottom);
                return painter.step(kPortion);
            };
            for (bool paints = false; const int took = go_on(); paints = painter.paints()) {
                is_counted = is_counted && (paints ? took > 1 && took < 2 * kPortion : took == 1);
                const GroundPainter::Lines fresh = painter.fresh();
                longest = std::max(longest, fresh.bottom - fresh.top);
                for (int line = fresh.top; line < fresh.bottom; line++) {
                    // Whatever is in hand is done to its end.
                    if (seen.any() && !painter.finished(seen.top, seen.bottom).any()) is_first = is_first && line >= seen.top && line < kSeen.bottom;
                    times[static_cast<size_t>(line)]++;
                    for (int x = 0; x < width * fine; x++) all_same = all_same && painter.skin().texel(x, line * fine) == whole.skin.texel(x, line * fine);
                    all_same = all_same && std::equal(&painter.picture().rgba[static_cast<size_t>(line * width * 4)], &painter.picture().rgba[static_cast<size_t>(line * width * 4)] + width * 4, &whole.picture.rgba[static_cast<size_t>(line * width * 4)]);
                }
                for (int line = 0; line < height; line += 13) {
                    const Lines around = painter.finished(line, line + 1);
                    const auto is_done = [&](int at) { return at >= 0 && at < height && times[static_cast<size_t>(at)] > 0; };
                    is_told = is_told && around.any() == is_done(line);
                    if (around.any()) is_told = is_told && around.top <= line && around.bottom > line && is_done(around.top) && is_done(around.bottom - 1) && !is_done(around.top - 1) && !is_done(around.bottom);
                }
                if (comes > 0 && !seen.any() && fresh.bottom >= comes) seen = kSeen;
                else if (seen.top == kSeen.top && fresh.bottom > kSeen.top + 8) seen = kThen;
            }
            const Pixels picture = painter.take_picture();
            const GroundSkin skin = painter.take_skin();
            check(std::count(times.begin(), times.end(), 1) == height && longest < height / 4, "every line comes once, and in strips");
            check(all_same && picture.rgba == whole.picture.rgba && skin.rgba == whole.skin.rgba && skin.small == whole.skin.small, "it stays as it is, and is the same whichever part comes first");
            check(is_told && is_first && seen.top == (comes < 0 ? 0 : kThen.top), "one can ask what is finished, and what is seen is finished first");
            check(is_counted && painter.paints(), "a step says how much it was, and whatever comes before the painting counts as one");
        }
    }
}

}  // namespace

// Winter in the village (view/ground_snow.h)
void test_snow() {
    constexpr int kSide = 40, kHouseLeft = 6, kHouseTop = 6, kHouseWide = 12, kHouseDeep = 6, kDoor = 40;
    constexpr double kLeft = 768, kTop = 512;  // of the room
    Room village(kSide, kSide);
    village.lay(Map::kFloor, 1, 1, kSide - 2, kSide - 2, 44, 4 + 6 * 5);
    village.lay(Map::kWater, 24, 1, 6, kSide - 2, 37, 78, 1, 1);
    GroundPlan plan = village.read(true);
    check(plan.ground(20 * kTile, 30 * kTile) == Style::kGarden && plan.ground(27 * kTile, 30 * kTile) == Style::kTrodden, "a village has a lawn and a path");
    House house;
    house.x = kLeft + kHouseLeft * kTile, house.y = kTop + kHouseTop * kTile;
    house.columns = kHouseWide, house.rows = kHouseDeep, house.door = kDoor;
    const Rectangle rug = {static_cast<float>(kLeft) + 60, static_cast<float>(kTop) + 220, static_cast<float>(kLeft) + 124, static_cast<float>(kTop) + 284};
    const std::vector<float> snow = find_snow(plan, {house}, {rug}, kLeft, kTop);
    const int across = plan.width() / GroundUse::kStep + 2;
    check(snow.size() == static_cast<size_t>(across * (plan.height() / GroundUse::kStep + 2)), "every few pixels have a number");
    const auto level = [&](const std::vector<float>& all, int x, int y) { return all[static_cast<size_t>(y / GroundUse::kStep * across + x / GroundUse::kStep)]; };
    constexpr float kHidden = -1.2f;  // so low that nothing of it is seen
    const int foot = (kHouseTop + kHouseDeep) * kTile, way_in = kHouseLeft * kTile + kDoor + kTile;
    const float lawn = level(snow, 20 * kTile, 30 * kTile), path = level(snow, 27 * kTile, 30 * kTile);
    check(lawn > 0.6f && path < lawn - 0.7f && path > kHidden, "it lies deep on the lawn, and people have trodden it on the path");
    check(level(snow, kHouseLeft * kTile - 3, foot - 24) > lawn + 0.25f, "the wind blows it against the walls of a house");
    check(level(snow, way_in, foot + 4) < kHidden && level(snow, way_in, foot + 12) < kHidden, "before a door that is used there is none");
    check(level(snow, (60 + 124) / 2, (220 + 284) / 2) < kHidden, "nor on the rug of somebody who sells something");
    house.door = -1;
    check(level(find_snow(plan, {house}, {}, kLeft, kTop), way_in, foot + 12) > kHidden, "but it lies before a house that has no door");

    const auto brightness = [](const Painted& all, int x, int y) {
        constexpr int kAround = 8;
        int sum = 0;
        const int fine = all.picture.width / (kSide * kTile);
        for (int i = 0; i < square_of(kAround * fine); i++) sum += all.picture.rgba[static_cast<size_t>(((y * fine + i / (kAround * fine)) * all.picture.width + x * fine + i % (kAround * fine)) * 4)];
        return sum / square_of(kAround * fine);
    };
    const Painted before = paint(plan);
    plan.snow = snow;
    plan.keeps = std::max(plan.keeps, GroundSnow::kKeeps);
    const Painted after = paint(plan);
    check(brightness(after, 150, 236) > 170 && brightness(after, 150, 236) > brightness(before, 150, 236) + 40, "the lawn is white then: " + std::to_string(brightness(after, 150, 236)));
    check(std::abs(brightness(after, way_in - 4, foot + 6) - brightness(before, way_in - 4, foot + 6)) < 30, "and what is before the door looks as on other days");
}

// Autumn in the village (view/leaf_fall.h, view/ground_leaves.h)
void test_leaves() {
    constexpr int kSide = 40, kHouseLeft = 6, kHouseTop = 6, kHouseWide = 12, kHouseDeep = 6, kDoor = 40;
    constexpr double kLeft = 768, kTop = 512;  // of the room
    Room village(kSide, kSide);
    village.lay(Map::kFloor, 1, 1, kSide - 2, kSide - 2, 44, 4 + 6 * 5);
    village.lay(Map::kWater, 24, 1, 6, kSide - 2, 37, 78, 1, 1);
    const GroundPlan open = village.read(true);
    // A wall in the middle of the garden
    for (int i = 0; i < 8; i++) village.cells.grid.cell(12 + i + kRim, 26 + kRim) = kCellWall | kCellCover;
    GroundPlan plan = village.read(true);
    Props props;
    props.width = props.height = kSide;
    props.x = kLeft, props.y = kTop;
    props.cells.resize(static_cast<size_t>(Props::kPlanes * kSide * kSide));
    House house;
    house.x = kLeft + kHouseLeft * kTile, house.y = kTop + kHouseTop * kTile;
    house.columns = kHouseWide, house.rows = kHouseDeep, house.door = kDoor;
    const Rectangle rug = {static_cast<float>(kLeft) + 60, static_cast<float>(kTop) + 220, static_cast<float>(kLeft) + 124, static_cast<float>(kTop) + 284};
    check(find_leaf_fall(plan, {house}, {rug}, props, kLeft, kTop).much.empty(), "on other days no leaves lie there");
    props.season = {Season::kAutumn, 0.5f};
    const LeafFall fall = find_leaf_fall(plan, {house}, {rug}, props, kLeft, kTop);
    const auto level_of = [](const LeafFall& all, double left, double top, double right, double bottom) {
        float sum = 0;
        int count = 0;
        for (double y = top; y < bottom; y += 4) {
            for (double x = left; x < right; x += 4) sum += all.at(static_cast<float>(x), static_cast<float>(y)), count++;
        }
        return sum / static_cast<float>(count);
    };
    const auto level = [&](double left, double top, double right, double bottom) { return level_of(fall, left, top, right, bottom); };
    const double foot = (kHouseTop + kHouseDeep) * kTile, way_in = kHouseLeft * kTile + kDoor + kTile;
    const float garden = level(130, 240, 180, 300), path = level(196, 60, 236, 300), wall = level(12 * kTile, 27 * kTile, 20 * kTile, 28 * kTile);
    const float without = level_of(find_leaf_fall(open, {house}, {rug}, props, kLeft, kTop), 12 * kTile, 27 * kTile, 20 * kTile, 28 * kTile);
    check(garden > 0.02f && garden < 0.6f && path > 0 && path < garden, "a few lie in a garden, and fewer on a path: " + std::to_string(garden) + " and " + std::to_string(path));
    check(wall > without + 0.05f, "the wind carries them to the foot of a wall: " + std::to_string(wall) + ", and without it " + std::to_string(without));
    check(level(way_in - 6, foot + 2, way_in + 6, foot + 14) < 0.02f && level(70, 230, 114, 274) < 0.02f, "somebody sweeps before a door, and nobody wants them on a rug");
    props.season.far = 0.02f;
    const LeafFall early = find_leaf_fall(plan, {house}, {rug}, props, kLeft, kTop);
    check(early.at(160, 280) <= fall.at(160, 280), "at the beginning of October there are fewer");

    const Painted before = paint(plan);
    plan.fall = std::make_shared<LeafFall>(fall);
    const Painted after = paint(plan), again = paint(plan);
    const auto count_changed = [&](int left, int top, int right, int bottom) {
        const int fine = before.picture.width / (kSide * kTile);
        int changed = 0;
        for (int at = 0; at < (right - left) * (bottom - top) * fine * fine; at++) {
            const size_t place = static_cast<size_t>(((top * fine + at / ((right - left) * fine)) * before.picture.width + left * fine + at % ((right - left) * fine)) * 4);
            for (size_t k = 0; k < 3; k++) {
                if (before.picture.rgba[place + k] == after.picture.rgba[place + k]) continue;
                changed++;
                break;
            }
        }
        return static_cast<double>(changed) / ((right - left) * (bottom - top) * fine * fine);
    };
    const double in_garden = count_changed(130, 240, 180, 300), at_door = count_changed(static_cast<int>(way_in) - 6, static_cast<int>(foot) + 2, static_cast<int>(way_in) + 6, static_cast<int>(foot) + 12);
    check(in_garden > 0.02 && in_garden < 0.9, "one sees them on the ground, and the ground between them: " + std::to_string(in_garden));
    check(at_door < 0.02, "before the door it looks as on other days: " + std::to_string(at_door));
    check(after.picture.rgba == again.picture.rgba, "and each lies at the same place whenever one comes there");
}

void test_edge_field() {
    auto reference = [](const std::vector<uint8_t>& inside, int width, int height, float most) {
        std::vector<float> in(inside.size(), 0.5f - most);
        int left = width, top = height, right = -1, bottom = -1;
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                if (!inside[static_cast<size_t>(y * width + x)]) continue;
                left = std::min(left, x), right = std::max(right, x + 1);
                top = std::min(top, y), bottom = std::max(bottom, y + 1);
            }
        }
        if (right < 0) return in;
        const int reach = static_cast<int>(most) + 1;
        left = std::max(left - reach, 0), top = std::max(top - reach, 0), right = std::min(right + reach, width), bottom = std::min(bottom + reach, height);
        std::vector<float> out = in;
        const int box_w = right - left, box_h = bottom - top;
        for (int y = 0; y < box_h; y++) {
            for (int x = 0; x < box_w; x++) {
                const size_t at = static_cast<size_t>((top + y) * width + left + x);
                in[at] = inside[at] ? most : 0.0f;
                out[at] = inside[at] ? 0.0f : most;
            }
        }
        const auto sweep = [&](std::vector<float>& field) {
            constexpr float kSlant = 1.4142f;
            for (const bool back : {false, true}) {
                for (int y = 0; y < box_h; y++) {
                    float* const here = &field[static_cast<size_t>((back ? bottom - 1 - y : top + y) * width + left)];
                    const float* const before = y > 0 ? here + (back ? width : -width) : nullptr;
                    if (before) {
                        here[0] = std::min({here[0], before[0] + 1.0f, before[box_w > 1] + kSlant});
                        for (int x = 1; x + 1 < box_w; x++) here[x] = std::min(std::min(here[x], before[x] + 1.0f), std::min(before[x - 1], before[x + 1]) + kSlant);
                        if (box_w > 1) here[box_w - 1] = std::min({here[box_w - 1], before[box_w - 1] + 1.0f, before[box_w - 2] + kSlant});
                    }
                    for (int x = 1; !back && x < box_w; x++) here[x] = std::min(here[x], here[x - 1] + 1.0f);
                    for (int x = box_w - 1; back && x-- > 0;) here[x] = std::min(here[x], here[x + 1] + 1.0f);
                }
            }
        };
        sweep(in);
        sweep(out);
        for (int y = 0; y < box_h; y++) {
            for (int x = 0; x < box_w; x++) {
                const size_t at = static_cast<size_t>((top + y) * width + left + x);
                in[at] = inside[at] ? in[at] - 0.5f : 0.5f - out[at];
            }
        }
        return in;
    };
    const auto verify = [&](const std::vector<uint8_t>& mask, int w, int h, float most, const char* label) {
        EdgeField field(mask, w, h, most);
        while (field.step(137)) {}
        const std::vector<float> got = field.take(), want = reference(mask, w, h, most);
        check(got == want, std::string("EdgeField matches two-buffer reference: ") + label);
    };
    verify(std::vector<uint8_t>(40 * 30, 0), 40, 30, 12.0f, "empty");
    {
        std::vector<uint8_t> one(1 * 15, 0);
        one[7] = 1;
        verify(one, 1, 15, 5.0f, "width-1");
    }
    {
        std::vector<uint8_t> border(48 * 36, 0);
        for (int x = 0; x < 6; x++) border[static_cast<size_t>(x)] = 1;
        for (int y = 30; y < 36; y++) border[static_cast<size_t>(y * 48 + 47)] = 1;
        verify(border, 48, 36, 15.0f, "border");
    }
    {
        std::vector<uint8_t> islands(64 * 48, 0);
        uint32_t rng = 0x12345678u;
        for (int y = 4; y < 44; y++) {
            for (int x = 4; x < 60; x++) {
                rng = rng * 1664525u + 1013904223u;
                const bool box = (x >= 8 && x < 24 && y >= 10 && y < 22) || (x >= 34 && x < 50 && y >= 20 && y < 38);
                islands[static_cast<size_t>(y * 64 + x)] = box ? ((rng >> 28) != 0 ? 1 : 0) : ((rng >> 24) < 8 ? 1 : 0);
            }
        }
        verify(islands, 64, 48, 40.0f, "islands");
    }
}

void test_drawn_chunks() {
    GroundPlan plan;
    constexpr size_t kTotal = 40000;  // spans 3 x 16384-pixel chunks on 3DS
    plan.drawn.assign(kTotal, 0x11223344u);
    check(plan.drawn.size() == kTotal && !plan.drawn.empty(), "GroundPlan::drawn assign allocates full size");
    for (size_t i = 0; i < kTotal; i += 257) plan.drawn[i] = static_cast<uint32_t>(i * 2654435761u);
    const GroundPlan copy = plan;
    check(copy.drawn == plan.drawn, "GroundPlan::drawn copy preserves all values across chunk boundaries");
    bool exact = true;
    for (size_t i = 0; i < kTotal; ++i) {
        const uint32_t want = (i % 257 == 0) ? static_cast<uint32_t>(i * 2654435761u) : 0x11223344u;
        if (copy.drawn[i] != want) exact = false;
    }
    check(exact, "GroundPlan::drawn every pixel matches after copy");
    plan.drawn.clear();
    check(plan.drawn.empty() && plan.drawn.size() == 0, "GroundPlan::drawn clear empties storage");
}

int main() {
    test_tiles();
    test_reading();
    test_end_of_street();
    test_doors();
    test_path();
    test_hidden();
    test_missing_tile();
    test_remains();
    test_litter();
    test_form();
    test_heaps();
    test_spikes();
    test_lava();
    test_rails();
    test_distances();
    test_steps();
    test_snow();
    test_leaves();
    test_edge_field();
    test_drawn_chunks();
    return result();
}
