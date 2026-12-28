#include "view/pilasters.h"

#include <algorithm>
#include <cmath>

#include "draw/tiles.h"
#include "view/carvings.h"
#include "view/carving_faces.h"
#include "view/hangings.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/sheet.h"

namespace beyond {

namespace {

// Where the sheet has them: for every kind of dungeon six rows, and there those for the four walls. The feet of the northern and of the
// western one come last, and of the others first.
constexpr int kKindsTop = 4, kKindRows = 6, kLeft = 148, kRight = 156;
constexpr double kWide = 16, kTall = 24, kFoot = 8;  // pixels of the drawing: along the wall, down it, and on the floor

struct Part {
    WallFrame::Side side;
    int column, line;            // its upper left tile
    int foot_column, foot_line;  // that of its foot, and where that lies from there
    int foot_across, foot_down;
};
constexpr Part kParts[] = {
    {WallFrame::kNorth, 152, 0, 152, 3, 0, 3},
    {WallFrame::kSouth, 154, 1, 154, 0, 0, -1},
    {WallFrame::kWest, 152, 4, 155, 4, 3, 0},
    {WallFrame::kEast, 149, 4, 148, 4, -1, 0},
};

// Whether tiles lie together as in the sheet. Those of the northern and of the southern wall may be mirrored.
bool is_whole(const RoomTiles& tiles, int map, int column, int row, int first, int columns, int rows) {
    const bool mirrored = (tiles.at(map, column, row) & kTileNumber) == static_cast<uint32_t>(first + columns - 1) && columns == Pilaster::kAlong;
    for (int at = 0; at < columns * rows; at++) {
        const int across = at % columns, down = at / columns;
        const int number = first + down * Sheet::kColumns + (mirrored ? columns - 1 - across : across);
        if (static_cast<int>(tiles.at(map, column + across, row + down) & kTileNumber) != number) return false;
    }
    return true;
}

bool find_one(const RoomTiles& tiles, int map, int column, int row, Pilaster& found) {
    const int number = static_cast<int>(tiles.at(map, column, row) & kTileNumber), at = number % Sheet::kColumns, line = number / Sheet::kColumns - kKindsTop;
    if (at < kLeft || at >= kRight || line < 0 || line >= kFloorKinds * kKindRows) return false;
    found = {};
    found.kind = line / kKindRows;
    found.lower = map == RoomTiles::kDecorLower;
    found.map = static_cast<uint8_t>(map);
    found.ground = static_cast<uint8_t>(found.lower ? RoomTiles::kWaterLower : RoomTiles::kWater);
    found.column = column;
    found.row = row;
    const int top = (kKindsTop + found.kind * kKindRows) * Sheet::kColumns;
    for (const Part& part : kParts) {
        found.side = part.side;
        if (!is_whole(tiles, map, column, row, top + part.line * Sheet::kColumns + part.column, found.columns(), found.rows())) continue;
        found.foot_column = column + part.foot_across;
        found.foot_row = row + part.foot_down;
        const bool turned = found.is_turned();
        return is_whole(tiles, found.ground, found.foot_column, found.foot_row, top + part.foot_line * Sheet::kColumns + part.foot_column, turned ? 1 : Pilaster::kAlong,
                        turned ? Pilaster::kAlong : 1);
    }
    return false;
}

}  // namespace

std::vector<Pilaster> find_pilasters(const RoomTiles& tiles) {
    std::vector<Pilaster> found;
    Pilaster one;
    for (const int map : {RoomTiles::kDecorLower, RoomTiles::kDecor}) {
        for (int row = 0; row < tiles.rows; row++) {
            for (int column = 0; column < tiles.columns; column++) {
                if (tiles.at(map, column, row) && find_one(tiles, map, column, row, one)) found.push_back(one);
            }
        }
    }
    return found;
}

ModelSpace space_before_wall(const WallFrame& frame, bool upright) {
    const auto vector = [](const WallFrame::Place& place) { return Vector{place.x, place.y, place.z}; };
    ModelSpace space;
    space.corner = vector(frame.at(0, kTall, 0));
    space.right = vector(frame.at(1, kTall, 0)) - space.corner;
    space.down = {-space.right.y, space.right.x, 0};
    const Vector up = vector(frame.at(0, 0, 0)) - space.corner;
    space.out = upright || frame.is_low() ? Vector{0, 0, 1} : up * (1 / up.z);
    const WallFrame::Shown corner = frame.shown(0, 0), right = frame.shown(1, 0), down = frame.shown(0, 1);
    space.u = corner.u;
    space.v = corner.v;
    space.right_u = right.u - corner.u;
    space.right_v = right.v - corner.v;
    space.down_u = down.u - corner.u;
    space.down_v = down.v - corner.v;
    // More light gets to its top, and to what stands out.
    space.light = 0.60 + 0.30 * frame.up(kTall);
    space.light_out = 0.36 * (frame.up(0) - frame.up(kTall)) / up.z;
    space.light_down = 0.012;
    space.least = 0.5;
    if (upright) space.aside = 0.4;
    return space;
}

Modeller laid_on_steps(const Modeller& to, double along, double out) {
    constexpr double kFirst = 2.5, kRise = Walls::kLowRise / (Walls::kDeep * kTile);
    const double level = 1 / std::hypot(1, kRise), rise = kRise * level;
    return to.laid({0, -kFirst, kFirst * kRise}, {0, rise * out, level * out}, {0, -level * along, rise * along});
}

void add_pilaster(PropBuilder& to, const Pilaster& pilaster, const Relief& relief, double x, double y, double tall) {
    constexpr double kLeast = 6;
    const Walls* const walls = relief.walls_of(pilaster.lower);
    const int column = std::min(pilaster.column, pilaster.foot_column), row = std::min(pilaster.row, pilaster.foot_row);
    WallFrame frame(pilaster.side, x + column * kTile, y + row * kTile, kWide, kTall + kFoot);
    if (!walls || !frame.hang(*walls, kWide / 2, kTall)) return;
    // Of one that stands in a corner there has to be more than a rest.
    if (frame.first(kTall) > kLeast || frame.last(kTall) < kWide - kLeast) return;
    const bool is_low = frame.is_low();
    PilasterPlace place;
    place.stand = is_low ? PilasterPlace::kLying : frame.is_aside() ? PilasterPlace::kUpright : PilasterPlace::kLeaning;
    std::vector<Corner> corners;
    constexpr double kAside = 5, kDark = 0.55, kBeforeFoot = 1;
    add_wall_shade({-kAside, 1, kWide + kAside, is_low ? kTall - kBeforeFoot : kTall + 2, kDark}, frame, corners);
    if (!corners.empty()) to.add({pilaster.lower ? Props::kHungLower : Props::kHungUpper, to.row_of(frame.top()), PropBuilder::kBodyTurn, 0, 0}, {corners[0], corners[1], corners[2], corners[3]});
    corners.clear();
    ModelSpace space = space_before_wall(frame, place.stand == PilasterPlace::kUpright);
    place.lean = std::fabs(frame.at(kWide / 2, 0, 0).x - frame.at(kWide / 2, kTall, 0).x);
    space.u += static_cast<double>(Props::kOverhead);
    if (!is_low) {
        const double high = (frame.at(kWide / 2, 0, 0).z - frame.at(kWide / 2, kTall, 0).z + Pilaster::kCrown) / Pilaster::kHead;
        place.goes_on = pilaster.lower || tall > high;
        space.out = space.out * (tall > 1 ? std::max(tall, high) : high);
    }
    Modeller model(space, to.is_fine(), corners);
    build_pilaster(model, pilaster.kind, place);
    frame.cut(corners);
    add_to_wall(to, group_on_wall(frame, relief, pilaster.lower), frame, corners, true);
    if (is_low) return;
    const Vector foot = space.place({kWide / 2, frame.is_aside() ? -2.0 : 3.0, 0});
    constexpr double kAround = 11;
    constexpr int kSoft = 120;
    to.add_foot(to.row_of(foot.y), foot.x, foot.y, foot.z, kAround, kAround, kSoft, true);
}

}  // namespace beyond
