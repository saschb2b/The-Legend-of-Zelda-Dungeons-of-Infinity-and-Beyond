#include "view/hangings.h"

#include <algorithm>
#include <cmath>

#include "draw/tiles.h"
#include "view/carving_faces.h"
#include "view/door_carvings.h"
#include "view/prop_builder.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/swings.h"
#include "view/windows.h"

namespace beyond {

namespace {

// Where the sheet has the decoration of walls: for every kind of floor six rows, and in them for each of two styles the four walls.
constexpr int kKindsTop = 4, kKindRows = 6, kMurals = 132, kStyleColumns = 10, kAlong = 4, kDeep = 3;
// And in its first row for the doors to a boss: three pairs of pillars, and a head on a northern wall and on a southern one.
constexpr int kPillars = 40, kPillarsEnd = 52, kPillarColumns = 2, kHeads = 74, kHeadsEnd = 86, kHeadColumns = 3, kGuardRows = 4;
// The two large ones of the fortress lie below all kinds of floors.
constexpr int kGreatRow = 84, kGreat = 118, kGreatColumns = 8;

struct Found {
    const Carving* carving = nullptr;
    WallFrame::Side side = WallFrame::kNorth;
    int first = 0;  // the number of its upper left tile in the sheet
    int columns = 0, rows = 0;
    Model model = nullptr;
    RoomWindow::Style window = RoomWindow::kNone;
    Swing::Kind swings = Swing::kNone;
};

// The windows among the decoration, by the kind of floor and the style.
RoomWindow::Style window_of(int kind, int style) {
    constexpr int kPrison = 2, kHouses = 5, kTemple = 8;
    if (kind == kPrison && style == 1) return RoomWindow::kBarred;
    if (kind == kTemple && style == 0) return RoomWindow::kStained;
    return kind == kHouses ? RoomWindow::kLattice : RoomWindow::kNone;
}

// How it moves when something goes by: banners, the crest on its knob, who hangs from his rings, and the webs in a niche. What is cut from stone does not.
Swing::Kind swings_of(int kind, int style) {
    constexpr int kCastle = 0, kPrison = 2, kCatacombs = 3;
    if (kind <= kPrison && style == 0) return Swing::kCloth;
    if (kind == kCastle) return Swing::kIron;
    return kind != kCatacombs ? Swing::kNone : style == 0 ? Swing::kBones : Swing::kWeb;
}

Found find_guard(int number) {
    const bool is_head = number >= kHeads && number < kHeadsEnd;
    if (!is_head && (number < kPillars || number >= kPillarsEnd)) return {};
    const int columns = is_head ? kHeadColumns : kPillarColumns, from = number - (is_head ? kHeads : kPillars), at = from / columns;
    if (from % columns) return {};
    const bool south = is_head && at / 2, right = (at % 2 == 1) != south;
    return {nullptr, south ? WallFrame::kSouth : WallFrame::kNorth, number, columns, kGuardRows, find_guard_model(is_head ? GuardLook::kHead : static_cast<GuardLook>(at / 2), right)};
}

// Which decoration begins with a tile.
Found find_first(uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, row = number / Sheet::kColumns - kKindsTop;
    if (number < Sheet::kColumns) return find_guard(number);
    if (row == kGreatRow - kKindsTop && (column - kGreat) % kGreatColumns == 0) {
        const Model great = find_great_mural_model((column - kGreat) / kGreatColumns);
        return great ? Found{nullptr, WallFrame::kNorth, number, kGreatColumns, kDeep, great} : Found{};
    }
    if (row < 0 || row >= kFloorKinds * kKindRows || column < kMurals || column >= kMurals + kMuralStyles * kStyleColumns) return {};
    const int kind = row / kKindRows, line = row % kKindRows, style = (column - kMurals) / kStyleColumns, at = (column - kMurals) % kStyleColumns;
    const RoomWindow::Style window = window_of(kind, style);
    const Carving* const carving = window ? nullptr : find_mural(kind, style);  // a window has a body of its own (window_drawing.h)
    const Model model = window ? nullptr : find_mural_model(kind, style);
    if (!carving && !window) return {};
    const Swing::Kind swings = model ? swings_of(kind, style) : Swing::kNone;
    if (at == 0 && line == 0) return {carving, WallFrame::kNorth, number, kAlong, kDeep, model, window, swings};
    if (at == 0 && line == kDeep) return {carving, WallFrame::kSouth, number, kAlong, kDeep, model, window, swings};
    if (at == kAlong && line == 0) return {carving, WallFrame::kWest, number, kDeep, kAlong, model, window, swings};
    if (at == kAlong + kDeep && line == 0) return {carving, WallFrame::kEast, number, kDeep, kAlong, model, window, swings};
    return {};
}

constexpr double kDark = 0.55;  // the shade behind it

// Its own part of the wall, without the cells that show nothing.
WallShade shade_of(const Carving& carving, const CarvingSpot& spot) {
    int left = carving.columns, right = 0, top = carving.rows, bottom = 0;
    for (int row = 0; row < carving.rows; row++) {
        for (int column = 0; column < carving.columns; column++) {
            if (carving.height(column, row) < 0) continue;
            left = std::min(left, column);
            right = std::max(right, column + 1);
            top = std::min(top, row);
            bottom = std::max(bottom, row + 1);
        }
    }
    constexpr double kCell = Carving::kCell, kAside = 5, kBelow = 6;
    return {left * kCell + spot.along - kAside + 2, top * kCell - kAside + 2, right * kCell + spot.along + kAside, bottom * kCell + kBelow, kDark};
}

}  // namespace

std::vector<Hanging> find_hangings(const RoomTiles& tiles) {
    std::vector<Hanging> hangings;
    constexpr int kMap = RoomTiles::kDecor;
    for (int row = 0; row < tiles.rows; row++) {
        for (int column = 0; column < tiles.columns; column++) {
            const Found found = find_first(tiles.at(kMap, column, row));
            if (!found.carving && !found.window && !found.model) continue;
            bool whole = true;
            for (int at = 0; at < found.columns * found.rows && whole; at++) {
                const int across = at % found.columns, down = at / found.columns;
                whole = static_cast<int>(tiles.at(kMap, column + across, row + down) & kTileNumber) == found.first + down * Sheet::kColumns + across;
            }
            if (!whole) continue;
            const bool turned = found.side == WallFrame::kWest || found.side == WallFrame::kEast;
            hangings.push_back({found.carving, found.side, false, kMap, column, row, (turned ? found.rows : found.columns) * kTile,
                                (turned ? found.columns : found.rows) * kTile, found.model, found.window, found.swings});
        }
    }
    return hangings;
}

int group_on_wall(const WallFrame& frame, const Relief& relief, bool lower) {
    if (frame.is_near() && (!lower || relief.tall)) return Props::kOnWalls;
    return lower ? Props::kHungLower : Props::kHungUpper;
}

void add_to_wall(PropBuilder& to, int group, const WallFrame& frame, const std::vector<Corner>& corners, bool in_order, int number) {
    const bool at_side = frame.side() == WallFrame::kWest || frame.side() == WallFrame::kEast;
    const int first = to.row_of(frame.top()), last = to.row_of(frame.top() + (at_side ? frame.wide() : frame.tall()));
    if (in_order || !at_side) {
        PropBuilder::Order order{group, last, PropBuilder::kBodyTurn, 0, 0};
        order.hung = number;
        to.add_body(order, corners);
        return;
    }
    for (size_t face = 0; face < corners.size(); face += 4) {
        const Corner* const at = &corners[face];
        const int row = std::clamp(to.row_of((at[0].y + at[1].y + at[2].y + at[3].y) / 4.0), first, last);
        to.add({group, row, PropBuilder::kBodyTurn, 0, 0}, {at[0], at[1], at[2], at[3]});
    }
}

bool frame_of(const Hanging& hanging, const Relief& relief, double x, double y, WallFrame& frame) {
    const Walls* const walls = relief.walls_of(hanging.lower);
    frame = WallFrame(hanging.side, x + hanging.column * kTile, y + hanging.row * kTile, hanging.wide, hanging.tall);
    if (!walls || !frame.hang(*walls, hanging.wide / 2.0, kDeep * kTile)) return false;
    // A prisoner has hands at both edges. Leave the wall bare if either would be cut off by a corner.
    if (frame.is_around() && hanging.model == kCatacombsModels.murals[0]) {
        for (const double down : {0.0, frame.tall()}) {
            if (frame.first(down) > 0 || frame.last(down) < frame.wide()) return false;
        }
    }
    frame.set_back();
    return true;
}

void add_hanging(PropBuilder& to, const Hanging& hanging, const Relief& relief, double x, double y, int number) {
    WallFrame frame;
    if ((!hanging.carving && !hanging.model) || !frame_of(hanging, relief, x, y, frame)) return;
    // One looks along a wall at a side: what stands out far there would hide the rest, and be over the floor.
    constexpr double kFlat = 0.4;
    const CarvingSpot spot{0, 0, 0, frame.is_aside() ? kFlat : 1};
    std::vector<Corner> corners;
    add_wall_shade(hanging.carving ? shade_of(*hanging.carving, spot) : WallShade{-3, -3, hanging.wide + 5.0, hanging.tall + 6.0, kDark}, frame, corners);
    if (corners.empty()) return;
    // It lies on the wall below everybody.
    to.add({hanging.lower ? Props::kHungLower : Props::kHungUpper, hanging.row, PropBuilder::kBodyTurn, 0, 0}, {corners[0], corners[1], corners[2], corners[3]});
    corners.clear();
    if (hanging.model) {
        ModelSpace space = space_on_wall(frame);
        space.u += static_cast<double>(Props::kOverhead);
        Modeller model(space, to.is_fine(), corners), flat = model.laid({0, 0, 0}, {0, 1, 0}, {0, 0, frame.is_aside() ? kFlat : 1});
        hanging.model(flat);
        frame.cut(corners);
    } else {
        add_carving(*hanging.carving, frame, spot, static_cast<double>(Props::kOverhead), corners);
    }
    add_to_wall(to, group_on_wall(frame, relief, hanging.lower), frame, corners, hanging.model != nullptr, hanging.swings ? number : -1);
}

}  // namespace beyond
