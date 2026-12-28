// The tops of walls and the outer sides of the model (wall_faces.h).
#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/rock_shelves.h"
#include "view/wall_faces.h"

namespace beyond {

namespace {
constexpr double kCut = 5;       // pixels less at the outer edge of a top (wall_faces.cpp has the rest of it)
constexpr double kBevel = 1.5;   // and how much of that edge is broken
constexpr double kLit = 0.985;   // The lightest stones of a course (wall_courses.cpp). Whole ones are at 1.

// The outer faces of dungeon masonry. Cliffs, the last passage and the houses have their own tops.
bool is_masonry(const WallCourses* courses, int kind) {
    return courses && kind < kLastWalls && !courses->is_rock(WallPart::kUpper);
}
}  // namespace

double WallFaces::rise_of(int column, int row) const {
    return walls_.kind(column, row) == Walls::kLow ? Walls::kLowRise : walls_.tile(column, row).height;
}

// Whether the top of a tile ends at the next one. A high wall also ends where a low way begins.
bool WallFaces::ends_top(int column, int row, int next_column, int next_row) const {
    const Walls::Kind kind = walls_.kind(column, row);
    if (kind == Walls::kOpen) return drops(next_column, next_row) && !meets_stairs(next_column, next_row);
    const Walls::Tile& next = walls_.tile(next_column, next_row);
    return ends(next_column, next_row) || (kind == Walls::kHigh && next.kind == Walls::kLow && next.way);
}

// So far, in tiles, the face of the next tile on one side reaches over this one, because it leans back further than a tile.
double WallFaces::leans_over(int column, int row, int side) const {
    const int next = column + side;
    if (walls_.kind(column, row) != Walls::kHigh || walls_.kind(next, row) != Walls::kHigh) return 0;
    if (walls_.lies(next, row + 1)) return 0;  // there the wall looks south
    return walls_.lies(next + side, row) || walls_.lies(next + side, row + 1) ? std::max(walls_.lean_aside() - 1, 0.0) : 0;
}

// Whether a ledge is wider than one tile, seen from where it ends.
bool WallFaces::is_wide_ledge(int column, int row) const {
    constexpr int kAround[][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    for (const auto& [across, down] : kAround) {
        if (!ends_top(column, row, column + across, row + down)) continue;
        return (across && is_ledge(column - across, row)) || (down && is_ledge(column, row - down));
    }
    return true;
}

// Tops lose themselves in the dark, away from the floor. Those between two floors do not, and neither do cliffs, behind which the land goes on.
double WallFaces::light_on_top(double column, double row) const {
    const int left = static_cast<int>(std::clamp<double>(std::floor(column), 0, walls_.width() - 1));
    const int top = static_cast<int>(std::clamp<double>(std::floor(row), 0, walls_.height() - 1));
    const bool ledge = walls_.kind(left, top) == Walls::kOpen;
    double light = 0;
    for (int i = 0; i < 4; i++) {
        const Walls::Point& point = walls_.point(left + i % 2, top + i / 2);
        const double part = (i % 2 ? column - left : left + 1 - column) * (i / 2 ? row - top : top + 1 - row);
        const double dark = walls_.is_cliff() || point.near < 2 || point.out > 1 ? 1 : point.near == 2 || point.out == 1 ? 0.62 : point.near == 3 ? 0.30 : 0.16;
        light += part * (ledge ? static_cast<double>(point.open) : dark);
    }
    return light * (0.2 + 0.8 * left_of_day(column, row));
}

// Behind cliffs the land goes on, and so does the day. But where a room with a ceiling lies there, it loses itself in the dark around that.
double WallFaces::left_of_day(double column, double row) const {
    constexpr double kLeft[] = {0, 0.62, 0.9, 1};
    const int left = static_cast<int>(std::clamp<double>(std::floor(column), 0, walls_.width() - 1)), top = static_cast<int>(std::clamp<double>(std::floor(row), 0, walls_.height() - 1));
    if (!walls_.tile(left, top).dusk) return 1;
    double day = 0;
    for (int i = 0; i < 4; i++) day += (i % 2 ? column - left : left + 1 - column) * (i / 2 ? row - top : top + 1 - row) * kLeft[std::min<int>(walls_.point(left + i % 2, top + i / 2).out, 3)];
    return day;
}

void WallFaces::add_top_piece(const Top& top, double left, double right, double upper, double lower, double across, double down,
                              const Four& fall) {
    constexpr double kLevel = 0.77, kDark = 0.35;  // of what lies between boulders: a place on a stone far from its edges, and the light there
    if (right - left < 1e-6 || lower - upper < 1e-6) return;
    // The broken edge of rock belongs to that (crags.h). A cut one would lie over it like a ribbon.
    if (top.is_rock && (across != 0 || down != 0)) return;
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        const double column = i % 2 ? right : left, row = i / 2 ? lower : upper, along = (column - top.column) * kTile, over = (row - top.row) * kTile;
        const double at = top.turned ? over : along, beside = top.turned ? along : over;
        if (top.brick.lit > 0) {
            const Brick::Place on = top.brick.at(at / kTile, top.is_edge ? 0.5 : top.is_ground ? kLevel : beside / kTile);
            const double light = top.is_edge ? (down > 0 ? WallCourses::kToUs : 1) : top.open >= 0 ? top.open : (top.is_ground ? kDark : 1) * light_on_top(column, row);
            quad[i] = corner(room_x(column), room_y(row), top.z - fall.at[i], across, down, light, top.brick.lit,
                             top.stones.x + on.u + kRoof + WallCourses::kPlain, top.stones.y + on.v);
        } else {
            quad[i] = corner(room_x(column), room_y(row), top.z - fall.at[i], across, down, light_on_top(column, row), left_of_day(column, row), top.stones.x + at + kRoof, top.stones.y + beside);
        }
    }
    add(steep_, quad);
}

WallFaces::Brick::Place WallFaces::Brick::at(double along, double beside) const {
    constexpr double kFirst = 0.04, kAll = 0.92, kNoJoint = 0.16;
    if (edge > 0) beside *= 1 - kNoJoint;
    if (edge < 0) beside = kNoJoint + beside * (1 - kNoJoint);
    return {kFirst + kAll * std::clamp(from + along * much, 0.0, 1.0), kFirst + kAll * std::clamp(beside, 0.0, 1.0)};
}

// The bricks of every other course lie half a brick further.
WallFaces::Brick WallFaces::half_a_brick(int along, int course, int seed) {
    const int half = along + (course & 1);
    Brick brick;
    brick.from = 0.5 * (half & 1);
    brick.lit = WallCourses::kLeastOfBricks + (WallCourses::kMostOfBricks - WallCourses::kLeastOfBricks) * chance(half >> 1, course, seed);
    return brick;
}

// The way to the lower floor that is nearest, in tiles
WallFaces::Edge WallFaces::find_edge(int column, int row) const {
    constexpr int kFar = 4;
    Edge edge{0, 0, kFar + 1};
    for (int y = -kFar; y <= kFar; y++) {
        for (int x = -kFar; x <= kFar; x++) {
            const int here = std::max(std::abs(x), std::abs(y));
            // Straight on is nearer than over a corner.
            if (here > edge.far || (here == edge.far && std::abs(x) + std::abs(y) >= std::abs(edge.across) + std::abs(edge.down)) || !walls_.has(column + x, row + y) || !drops(column + x, row + y)) continue;
            edge = {x, y, here};
        }
    }
    return edge.far > kFar ? Edge{0, 1, 1} : edge;  // it has none beside it
}

// The wall around a lower floor is as thick as the game draws it, and its bricks lie around that floor like those of the drawing. Where two of
// its sides meet, a whole one covers a tile.
WallFaces::Brick WallFaces::find_brick(int column, int row, bool& turned) const {
    constexpr int kFar = 4, kSeed = 59;
    const auto [aside, down, far] = find_edge(column, row);
    turned = std::abs(aside) > std::abs(down);
    const int way = turned ? aside : down;
    Brick brick = half_a_brick(turned ? row : column, far, kSeed + (turned ? column : row) + (way > 0 ? kFar : -kFar));
    if (std::abs(aside) == std::abs(down)) brick.from = 0, brick.much = 1;
    brick.row = std::min(far, 3) - 1;
    if (far == 1) brick.edge = way > 0 ? 1 : -1;
    return brick;
}

// Where that wall is of rock, lumps lie on the level above it instead, in two rows: the game draws them lower and darker from row to row towards the floor. Those of the first
// one hang over the edge, and each lies before the gap between two of the second.
void WallFaces::add_boulder(int column, int row) {
    struct Heap { double near, far, low, high, falls, light; int row; };
    constexpr Heap kFirst{-3, 12, -2.4, 2.9, 2.4, 0.86, 1}, kSecond{12, 24, -0.6, 2.4, 0, 1, 2};
    constexpr double kMore = 1.2, kLeast = 0.8, kDiffers = 1.8, kLeastLight = 0.5, kHalf = kTile / 2.0, kEdge = Walls::kLean;
    constexpr int kFew = 5;  // tiles
    const Edge edge = find_edge(column, row);
    const bool turned = std::abs(edge.across) > std::abs(edge.down), first = edge.far == 1;
    if (edge.far == 2) return;  // those of both rows reach over it
    const int ahead = turned ? edge.across : edge.down, line = turned ? column : row, place = turned ? row : column;
    // Whether its row goes on so many tiles further along the wall
    const auto goes_on = [&](int step) {
        const int x = turned ? column : column + step, y = turned ? row + step : row;
        if (walls_.kind(x, y) != Walls::kOpen || !is_ledge(x, y)) return false;
        const Edge next = find_edge(x, y);
        return next.far == edge.far && (std::abs(next.across) > std::abs(next.down)) == turned && ((turned ? next.across : next.down) > 0) == (ahead > 0);
    };
    // On the short side of a terrace that looks away from us one or two of them would lie there as if somebody had left them.
    int many = 1;
    for (int step = 1; step < kFew && goes_on(step); step++) many++;
    for (int step = 1; step < kFew && goes_on(-step); step++) many++;
    if (!turned && ahead < 0 && many < kFew) return;
    const auto lost = [&](int across, int down) { return ends_top(column, row, column + across, row + down) ? kEdge : 0; };
    const auto joint = [&](int step) { return (chance(place + step, line, 67) - 0.5) * kDiffers; };
    const bool before = goes_on(-1), after = goes_on(1), shifted = first && (before ? after || goes_on(-2) : after && goes_on(2));
    const double start = (turned ? room_y(row) : room_x(column)), stop = start + kTile;
    double from = before ? start + joint(0) : start + (turned ? 0 : lost(-1, 0)), to = after ? stop + joint(1) : stop - (turned ? lost(0, 1) : lost(1, 0));
    if (shifted) {
        if (!after) return;
        if (before) from += kHalf;
        to = goes_on(2) ? to + kHalf : stop + kTile;
    }
    // Where two sides of the floor meet, the last one fills the corner.
    const auto is_corner = [&](int step) { const Edge there = find_edge(column + step, row); return first && !turned && std::abs(there.across) == std::abs(there.down); };
    if (!before && is_corner(0) && edge.across > 0) from -= kHalf;
    if (shifted ? !goes_on(2) && is_corner(1) : !after && is_corner(0) && edge.across < 0) to += kHalf;
    WallCourses::Run wall;
    wall.way = turned ? (ahead > 0 ? WallCourses::kEast : WallCourses::kWest) : ahead > 0 ? WallCourses::kSouth : WallCourses::kNorth;
    wall.part = WallPart::kLower;
    wall.base = kLowerFloor;
    wall.high = walls_.base() - kLowerFloor;
    wall.line = turned ? room_x(column + ahead + (ahead < 0)) : room_y(row + ahead + (ahead < 0));
    const Heap& heap = first ? kFirst : kSecond;
    const double level = first ? (ahead > 0 ? (turned ? lost(1, 0) : lost(0, 1)) : turned ? lost(-1, 0) : 0) : 0, further = (std::max(edge.far, 3) - 3) * kTile;
    const double near = std::max(level + heap.near, kLeast) + further, far = heap.far + further;
    const int seed = place * 73 + line * 131;
    courses_->add_boulder(wall, {(from + to) / 2, (near + far) / 2, (to - from) / 2 + kMore, (far - near) / 2 + kMore, heap.low, heap.high * (0.8 + 0.4 * chance(seed, 2, 67)), heap.falls,
                                 (kLeastLight + (1 - kLeastLight) * light_on_top(column + 0.5, row + 0.5)) * heap.light, heap.row, seed}, steep_);
}

// Between the large stones along both sides of a thick wall lie smaller ones, along the side that is nearest.
WallFaces::Brick WallFaces::find_fill(int column, int row, bool& turned) const {
    constexpr int kFar = 6, kSeed = 83;
    const auto far = [&](int across, int down) {
        for (int i = 1; i < kFar; i++) {
            if (walls_.lies(column + across * i, row + down * i)) return i;
        }
        return kFar;
    };
    turned = std::min(far(-1, 0), far(1, 0)) < std::min(far(0, -1), far(0, 1));
    return half_a_brick(turned ? row : column, turned ? column : row, kSeed);
}

// A face of what closes a wall between two floors (wall_ridges.h). Its sides are darker than its top, which looks rounder than it is and is of the
// same stone as the ledge of the wall if that has one. What fills a gap is as light as the crowns beside it.
void WallFaces::add_ridge(int column, int row, const WallRidges::Face& face) {
    constexpr double kAside = 0.6, kAhead = 0.42, kOfLedge = 0.45, kRound = 1.5, kDiffers = 0.06, kGap = 0.02, kNoJoints = 1, kInJoint = 0.5, kBeside = 0.82;  // the last: between two rows of slabs, where a dark line all around would be a hatch
    const double top = walls_.base() + walls_.high();
    if (face.sort == WallRidges::kLedge) return add_ledge(column, row, top, face);
    if (face.sort == WallRidges::kRoofing) {
        bool turned = false;
        const Brick brick = find_fill(column, row, turned);
        Top on{0, 0, 0, 0, top + face.at[0].rise, column, row, WallStones::colour(WallStones::kOfTops), turned, brick};
        if (in_stone_) lighten(on);
        add_top_piece(on, column + face.at[0].x / kTile, column + face.at[3].x / kTile, row + face.at[0].y / kTile, row + face.at[3].y / kTile, 0, 0, Four{});
        return;
    }
    Vector at[4];
    for (int i = 0; i < 4; i++) at[i] = {room_x(column) + face.at[i].x, room_y(row) + face.at[i].y, top + face.at[i].rise};
    Vector normal = unit(cross(at[1] - at[2], at[3] - at[0]));
    const bool is_side = face.sort == WallRidges::kSide, is_joint = face.sort == WallRidges::kJoint, is_slab = face.sort == WallRidges::kSlab, is_filling = face.sort == WallRidges::kFilling || is_joint,
        is_ledge = !is_side && !is_filling && !is_slab && wall_ledge(kind_, Walls::kAside).course;
    if (is_joint) normal = {0, 0, 1};
    else if (!is_side) normal = unit({normal.x * kRound, normal.y * kRound, normal.z});
    const bool is_light = in_stone_ && !is_joint && (is_filling || is_slab || (is_side && kind_ == kMountainStone));  // as those crowns are there
    const double open = is_light || (is_joint && in_stone_) ? WallCourses::light_in_stone(kind_) : is_ledge ? kOfLedge : !is_side ? 1 : normal.y > std::abs(normal.x) ? kAhead : kAside,
        lit = in_stone_ && is_filling ? WallCourses::kOnEdge : is_filling ? kNoJoints : is_ledge || (is_slab && !is_light) ? kLit - kDiffers * face.chance : WallCourses::kOnEdge + kDiffers * (face.chance - 0.5);
    const WallStones::Spot colour = WallStones::colour(is_side ? WallStones::kOfCrests : is_filling || is_slab ? WallStones::kOfTops : is_ledge ? WallStones::kOfLedges : WallStones::kOfEdges);
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        const double along = is_joint ? 0.5 : face.at[i].along;
        const Brick::Place on = Brick{0, 0, 1}.at(along, face.at[i].beside);
        const double gap = is_filling && !is_joint ? 0 : (2 * along - 1) * kGap;  // its stones are long, and a joint as wide as those of the crowns
        const bool is_deep = is_slab && std::abs(along - 0.5) > 0.499;
        quad[i] = corner(at[i].x, at[i].y, at[i].z, normal.x, normal.y, open * (is_joint ? kBeside : is_deep ? kInJoint : 1), lit, colour.x + on.u + gap + kRoof + WallCourses::kPlain, colour.y + on.v);
    }
    add(steep_, quad);
}

// A ledge has the light of the one before it, which one sees from its front, and the same dark joint beside the stones of the top.
void WallFaces::add_ledge(int column, int row, double top, const WallRidges::Face& face) {
    constexpr double kToUs = 0.46, kInside = 0.5;
    const StoneCut& cut = wall_ledge(kind_, Walls::kAside).course->cut;
    const WallStones::Spot colour = WallStones::colour(WallStones::kOfLedges);
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        const WallRidges::Spot& at = face.at[i];
        const Brick::Place on = Brick{0, 0, 1}.at(at.along, at.beside);
        quad[i] = corner(room_x(column) + at.x, room_y(row) + at.y, top + at.rise, 0, kToUs, at.beside > 0.5 ? kInside : 1, cut.seamless ? 1 : kLit - cut.mottled * face.chance,
                         colour.x + on.u + kRoof + WallCourses::kPlain, colour.y + on.v);
    }
    add(steep_, quad);
}

// Those of some rows, over the crowns there.
void WallFaces::add_ridges(int first, int last) {
    for (int row = first; row <= last; row++) {
        for (int column = 0; column < walls_.width(); column++) {
            if (!(*only_)[static_cast<size_t>(row * walls_.width() + column)] || !ridges_.has(column, row)) continue;
            for (const WallRidges::Face& face : ridges_.faces(column, row)) add_ridge(column, row, face);
        }
    }
}

// It has the light of the room, and so much of that is seen that it is like the beams which are drawn on the other walls.
void WallFaces::add_beam(int column, int row) {
    constexpr double kSeen = 0.80;
    const WallStones::Spot picture = WallStones::ledge(column);
    const double top = walls_.base() + rise_of(column, row);
    for (const WallBeams::Face& face : beams_.faces(column, row)) {
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const WallBeams::Spot& at = face.at[i];
            quad[i] = corner(room_x(column) + at.x, room_y(row) + at.y, top + at.rise, face.across, face.down, 1, kSeen, picture.x + at.along + kRoof, picture.y + at.row);
        }
        add(steep_, quad);
    }
}

// So it is as light as the solid stone around the room.
void WallFaces::lighten(Top& top) const {
    constexpr double kDiffers = 0.4, kMean = 0.62;  // see half_a_brick
    top.open = WallCourses::light_in_stone(kind_);
    top.brick.lit = WallCourses::kOnEdge + kDiffers * (top.brick.lit - kMean);
}

// The level top of a wall. Its outer edges are cut back and broken.
void WallFaces::add_top(int column, int row) {
    const Walls::Tile& tile = walls_.tile(column, row);
    const bool open = tile.kind == Walls::kOpen, low = tile.kind == Walls::kLow;
    constexpr double kEdge = kBevel / kTile;
    const double cut = (open ? Walls::kLean : kCut) / kTile;
    const auto missing = [&](int across, int down) { return ends_top(column, row, column + across, row + down); };
    // The side of a floor that looks to the north is only seen by an eye that goes around.
    const bool closed = open && !walls_.is_around(), north = !closed && missing(0, -1), south = missing(0, 1), west = missing(-1, 0), east = missing(1, 0);
    const double beside_west = low ? leaning(column - 1, row, Walls::kLowRise) / kTile : 0,
        beside_east = low ? leaning(column + 1, row, Walls::kLowRise) / kTile : 0;
    // The slabs of a ledge lie along its edge. A wide one is laid like all other tops.
    // On a cliff of rock there is turf, and nobody has laid stones below that.
    const bool is_turf = !open && walls_.is_cliff() && courses_ && courses_->is_rock(WallPart::kUpper);
    const bool is_brick = open ? has_bricks() : courses_ && courses_->has(CellGrid::kUpper) && !is_turf, is_rock = open && courses_ && courses_->is_rock(WallPart::kLower);
    const bool slabs = open && !is_brick && !is_rock && !is_wide_ledge(column, row);
    bool turned = slabs && (west || east) && !south;
    const bool is_ground = open && is_brick && has_lumps(kind_);
    Brick brick = !is_brick ? Brick{} : open ? find_brick(column, row, turned) : find_fill(column, row, turned);
    if (is_ground) brick = {kLit, 0.5, 0, 0, brick.row};
    const bool mountain = in_stone_ && kind_ == kMountainStone && tile.kind == Walls::kHigh && !tile.way;
    if (!open && is_brick && (has_plain_tops(kind_) || mountain)) brick = {0.62, 0.3, 0.4};
    Top top{column + (west ? cut : leans_over(column, row, -1) - beside_west),
                  column + 1 - (east ? cut : leans_over(column, row, 1) - beside_east), row + (north ? cut : 0),
                  row + 1 - (south ? cut : 0),
                  walls_.base() + (open ? 0 : rise_of(column, row)), column, row,
                  is_brick ? WallStones::colour(open ? static_cast<WallStones::Colour>(WallStones::kOfRows + brick.row) : WallStones::kOfTops) : slabs ? WallStones::ledge(turned ? row : column) : WallStones::top(kind_, column, row), turned, brick, is_rock, false, is_ground};
    if (in_stone_ && tile.kind == Walls::kHigh && !tile.way && is_brick) lighten(top);
    // The outer edge is as pale as that of the crown, and goes around the room like that of the drawing. It has no joints, for a little of it may
    // lie over the stones of the next tile. The ways to other rooms are as dark as the game leaves them, and so is what lies behind the crown of
    // a wall that is only its drawing, as in shops. Where the drawing has no such line it is like the rest of the top.
    Top across = top, down = top;
    if (!open && !tile.way && (is_brick || is_turf) && has_outer_line(kind_)) {
        across.is_edge = down.is_edge = down.turned = true;
        across.turned = false;
        across.stones = down.stones = WallStones::colour(WallStones::kOfEdges);
        if (!is_turf) across.brick = down.brick = {WallCourses::kOnEdge, 0.3, 0.4};
    }
    const double left = top.left + (west ? kEdge : 0), right = top.right - (east ? kEdge : 0);
    const double upper = top.top + (north ? kEdge : 0), lower = top.bottom - (south ? kEdge : 0);
    // Where only the next tile over the corner is missing, a corner of this one is.
    const bool corners[4] = {
        !closed && !north && !west && missing(-1, -1),
        !closed && !north && !east && missing(1, -1),
        !south && !west && missing(-1, 1) && !(open && meets_stairs(column - 1, row)),
        !south && !east && missing(1, 1) && !(open && meets_stairs(column + 1, row)),
    };
    constexpr Four kFlat{}, kNorthern{{kBevel, kBevel, 0, 0}}, kSouthern{{0, 0, kBevel, kBevel}}, kWestern{{kBevel, 0, kBevel, 0}},
        kEastern{{0, kBevel, 0, kBevel}};
    const double inner = cut + kEdge, from = corners[0] || corners[1] ? upper + inner : upper, to = corners[2] ||
        corners[3] ? lower - inner : lower;
    add_top_piece(top, left + (corners[0] ? inner : 0), right - (corners[1] ? inner : 0), upper, from, 0, 0, kFlat);
    // Where the pale edge turns onto the level it covers the whole width of a narrow top.
    const bool turns = north && !top.is_rock && !ridges_.has(column, row);
    if (!turns || to > upper + kEdge || !is_masonry(courses_, kind_)) add_top_piece(top, left, right, from, to, 0, 0, kFlat);
    add_top_piece(top, left + (corners[2] ? inner : 0), right - (corners[3] ? inner : 0), to, lower, 0, 0, kFlat);
    for (int i = 0; i < 4; i++) {
        if (!corners[i]) continue;
        // The broken edges of both neighbours meet around it.
        const bool is_right = i % 2, is_lower = i / 2;
        // Along a way it is as dark as that.
        const bool has_way_aside = walls_.tile(column + (is_right ? 1 : -1), row).way, has_way_ahead = walls_.tile(column, row + (is_lower ? 1 : -1)).way;
        const double first_x = is_right ? right - inner : left + cut, last_x = is_right ? right - cut : left + inner;
        const double first_y = is_lower ? lower - inner : upper + cut, last_y = is_lower ? lower - cut : upper + inner;
        Four fall{};
        fall.at[i] = kBevel;
        add_top_piece(across, first_x, last_x, first_y, last_y, is_right ? 0.5 : -0.5, is_lower ? 0.5 : -0.5, fall);
        add_top_piece(has_way_aside ? top : across, is_right ? last_x : left, is_right ? right : first_x, first_y, last_y, 0, is_lower ? 0.7 : -0.7,
                      is_lower ? kSouthern : kNorthern);
        add_top_piece(has_way_ahead ? top : down, first_x, last_x, is_lower ? last_y : upper, is_lower ? lower : first_y, is_right ? 0.7 : -0.7, 0,
                      is_right ? kEastern : kWestern);
    }
    // One hardly sees the edge that falls away from us, so it goes on a little on the level, but not where it would look out from between two stones.
    if (north) add_top_piece(across, left, right, top.top, upper, 0, -0.7, kNorthern);
    if (turns) add_top_piece(across, left, right, upper, upper + kEdge, 0, -0.5, kFlat);
    if (west) add_top_piece(down, top.left, left, upper, lower, -0.7, 0, kWestern);
    if (east) add_top_piece(down, right, top.right, upper, lower, 0.7, 0, kEastern);
    if (south) {
        // Beside a face it goes on down to that one.
        const auto slip = [&](int side, bool ends_there) {
            if (ends_there || tile.kind != Walls::kHigh || !has_face(column + side, row)) return 0.0;
            return (leaning(column + side, row, tile.height) - leaning(column + side, row, tile.height - kBevel)) / kTile;
        };
        add_top_piece(across, left - slip(-1, west), right + slip(1, east), lower, top.bottom, 0, 0.7, kSouthern);
        if (low) add_whole_edges(column, row, top, lower);
    }
    // Two broken edges meet at a corner.
    for (int i = 0; i < 4; i++) {
        const bool is_right = i % 2, is_lower = i / 2;
        if (!(is_right ? east : west) || !(is_lower ? south : north)) continue;
        Four fall{{kBevel, kBevel, kBevel, kBevel}};
        fall.at[3 - i] = 0;
        add_top_piece(across, is_right ? right : top.left, is_right ? top.right : left, is_lower ? lower : top.top,
                      is_lower ? top.bottom : upper, is_right ? 0.5 : -0.5,
                      is_lower ? 0.5 : -0.5, fall);
    }
}

// Where a low wall slopes down beside this one, the broken edge of its top is whole.
void WallFaces::add_whole_edges(int column, int row, const Top& top, double lower) {
    for (const int side : {-1, 1}) {
        if (walls_.kind(column + side, row) != Walls::kLow || is_level(column + side, row)) continue;
        const double x = side > 0 ? top.right : top.left, light = light_on_top(x, lower),
            end = in_stone_ || ends(column + side, row + 1) ? top.bottom : row + 1;  // Such stone lies behind that edge.
        const WallStones::Spot stones = WallStones::side(row);
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const double line = i % 2 ? end : i ? top.bottom : lower, fall = i / 2 ? kBevel : 0;
            quad[i] = corner(room_x(x), room_y(line), top.z - fall, -side, 0, light, 1, stones.x + (line - row) * kTile + kRoof, stones.y + fall);
        }
        add(steep_, quad);
    }
}

// The outer side of the model, which ends in the dark, or where solid stone lies beside it.
void WallFaces::add_side(int column, int row, Side way, double rise) {
    const bool south = way == kSouth, low = walls_.kind(column, row) == Walls::kLow;
    const int ahead = way == kEast ? 1 : -1;
    const bool sunk = walls_.tile(column, row).sunk, on_stone = in_stone_ && !sunk;
    const double base = walls_.base(), top = base + rise, bottom = (sunk ? static_cast<double>(kLowerFloor) : base) + (on_stone ? Walls::kLowRise : Walls::kFall), full = top - bottom;
    // Where it ends on stone one sees it from inside, as light as that is. So it is none of the dark tops, but has the light of their pale edge (kTop in
    // relief_shaders.h).
    constexpr double kInStone = 0.36, kLostThere = 0.35;
    const double at = south ? room_y(row + 1) - kCut : room_x(way == kEast ? column + 1 : column) - ahead * kCut;
    const Walls* const below = walls_.below();
    // At its left and at its right end:
    struct End {
        double at, meets;
        bool leans, over, beside;
    } both[2];
    for (int i = 0; i < 2; i++) {
        const int side = i ? 1 : -1, x = south ? column + side : column, y = south ? row : row + side, next_x = south ? x : column + ahead,
            next_y = south ? row + 1 : y;
        const auto stands = [&](int a, int b) { return walls_.kind(a, b) == Walls::kHigh || walls_.kind(a, b) == Walls::kLow; };
        End& end = both[i];
        end.at = (south ? room_x(column + i) : room_y(row + i)) - (ends_top(column, row, x, y) ? side * kCut : 0);
        // In an inner corner it goes on to the other side, which is cut back too, up to the height of that one.
        end.meets = stands(x, y) && stands(next_x, next_y) ? base + std::min(rise_of(x, y), rise_of(next_x, next_y)) - kBevel : -HUGE_VAL;
        // The face of the wall leans back.
        end.leans = (south || i) && !low && walls_.kind(column, row) == Walls::kHigh && walls_.lies(x, y);
        // So does that of the ledge between the low walls of both floors.
        end.over = south && low && below && ends(x, y) && below->lies(x, y);
        end.beside = south && low && walls_.is_storey() && walls_.kind(x, y) == Walls::kHigh;
    }
    const bool slope = south && low && !walls_.tile(column, row).way && !is_level(column, row);
    // It reaches over the ends of its tile, so its stones are never the first or the last ones of their picture.
    const WallStones::Spot stones = WallStones::side(2 + (south ? column : row) % 4);
    const double start = south ? room_x(column) : room_y(row);
    // Keep the cuts where the wall meets solid stone. They also affect the light through the windows.
    const bool straight = !in_stone_ && !low && !both[0].leans && !both[1].leans && courses_ && kind_ < kLastWalls;
    const auto light_at = [&](double z) {
        const double down = (top - z) / full;
        return on_stone ? kInStone * (1 - kLostThere * down) : 0.85 * (1 - down);
    };
    double lower = 0;
    for (double upper = slope ? top : top - kBevel; upper > bottom; upper = lower) {
        double stop = bottom;
        for (const double at_height : {both[0].meets, both[1].meets, base}) {
            if (at_height < upper) stop = std::max(stop, at_height);
        }
        lower = std::max(upper - kTile, stop);
        // Keep one face while the picture continues and the light changes by the same number of steps in each tile.
        if (straight && lower - kTile >= stop) {
            const auto shade = [&](double z) { return std::lround(255 * light_at(z)); };
            const long change = shade(upper) - shade(lower);
            while (lower - kTile >= stop && WallStones::higher(top - lower) == WallStones::higher(top - lower + kTile) &&
                   shade(lower) - shade(lower - kTile) == change) lower -= kTile;
        }
        const double higher = WallStones::higher(top - lower);
        Corner quad[4];
        for (int i = 0; i < 4; i++) {
            const End& end = both[i % 2];
            const int side = i % 2 ? 1 : -1;
            double z = i / 2 ? lower : upper;
            if (slope) z = std::min(z, base + low_rise(column + i % 2, row + 1));
            const double light = light_at(z), lit = on_stone ? WallCourses::kOnEdge : light;
            double along = end.at + side *
                ((upper <= end.meets ? kCut : 0) - (end.leans ? kTile * (south ? walls_.lean_aside() : walls_.lean()) * std::clamp((z - base) / rise, 0.0, 1.0) : 0));
            if (south && low) along += side * leaning(column + side, row, z - base);
            if (end.over && z < 0) along = room_x(column + i % 2) - side * lean_of_ledge(z);
            if (end.beside) along = room_x(column + i % 2) + side * lean_of_ledge(z);
            const double u = stones.x + along - start + kRoof, v = stones.y + top - z - higher;
            quad[i] = south ? corner(along, at, z, 0, 1, light, lit, u, v) : corner(at, along, z, ahead, 0, light, lit, u, v);
        }
        add(steep_, quad);
    }
}

// The end of a low wall over the side of the lower floor, down to the ledge there. Where that floor has ended too, the outer side of its
// storey goes on into the dark.
void WallFaces::add_low_side(int column, int row, Side way) {
    const Walls& below = *walls_.below();
    const int edge = way == kEast ? column + 1 : column, beside = way == kEast ? column + 1 : column - 1, ahead = way == kEast ? 1 : -1;
    const bool cut = ends(column, row + 1);
    // The low wall of that floor is cut back too. Beside its last row only what is under the floor shows.
    const bool past = below.kind(beside, row) == Walls::kEmpty, stands = below.kind(beside, row) == Walls::kHigh ||
        below.kind(beside, row) == Walls::kLow;
    const bool last = stands && below.has(beside, row + 1) && below.kind(beside, row + 1) == Walls::kEmpty;
    // From there on the dark begins at the top of that wall at one end and at the top of this one at the other, as it does beside them.
    int from = past ? row : row + 1, to = row;
    while (past && walls_.kind(column, from - 1) == Walls::kLow && below.kind(beside, from - 1) == Walls::kEmpty) from--;
    while (walls_.kind(column, to + 1) == Walls::kLow) to++;
    constexpr double kFloor = kLowerFloor, kBottom = kFloor + Walls::kFall;
    const double start = room_y(from) - kCut, length = room_y(to + 1) - kCut - start;
    const auto light = [&](double y, double z) {
        if (!past && !last) return 1.0;
        const double top = kFloor * (1 - std::clamp((y - start) / length, 0.0, 1.0)) + Walls::kLowRise;
        return std::clamp(1 - (top - z) / (Walls::kLowRise - Walls::kFall), 0.0, 1.0);
    };
    const WallStones::Spot stones = WallStones::side(row);
    const auto u_at = [&](double y) { return stones.x + y - room_y(row) + kRoof; };
    Corner quad[4];
    for (int i = 0; i < 4; i++) {
        const double top = low_rise(edge, row + i % 2), z = i / 2 ? -kBevel : top, back = i / 2 ? Walls::kLean : kCut;
        const double y = room_y(row + i % 2) - (i % 2 && cut ? kCut : 0), lit = light(y, z);
        quad[i] = corner(room_x(edge) - ahead * back, y, z, ahead, 0, (i / 2 ? 0.8 : 0.95) * lit, lit, u_at(y), stones.y + top - z);
    }
    add(steep_, quad);
    double lower = 0;
    for (double upper = last ? kFloor : -kBevel; (last || past) && upper > kBottom; upper = lower) {
        lower = upper > kFloor && upper - kTile < kFloor ? kFloor : std::max(upper - kTile, kBottom);
        for (int i = 0; i < 4; i++) {
            const double z = i / 2 ? lower : upper,
                y = i % 2 ? room_y(row + 1) - (cut ? kCut : 0) : last ? room_y(row + 1) - kCut : room_y(row), lit = 0.85 * light(y, z);
            quad[i] = corner(room_x(edge) - ahead * lean_of_ledge(z), y, z, ahead, 0, lit, lit, u_at(y), stones.y - z);
        }
        add(steep_, quad);
    }
}

}  // namespace beyond
