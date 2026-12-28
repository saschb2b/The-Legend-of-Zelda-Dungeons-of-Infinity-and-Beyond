// What is made of the stone of a dungeon's walls: doors, pilasters, rails, borders, low walls, stairs. Every kind of floor has all of them.
#include <cmath>
#include <utility>

#include "catalogue/gather.h"
#include "catalogue/hall.h"
#include "view/borders.h"
#include "view/carvings.h"
#include "view/door_frames.h"
#include "view/door_leaves.h"
#include "view/jails.h"
#include "view/parapets.h"
#include "view/pilasters.h"
#include "view/rails.h"
#include "view/rims.h"
#include "view/stairs.h"

namespace beyond {

namespace {

constexpr int kFirstRow = 4, kRows = 6, kSeed = 1234;  // of the sheet: for every kind of floor six rows
constexpr const char* kSides[] = {"", "in a southern wall", "in a western wall", "in an eastern wall"};

// Everything goes from left to right as one looks at its wall, and begins at the wall's upper edge there. Its drawing does so on the floor.
void lay_before(WallFrame::Side side, GameDrawing& drawing) {
    if (side == WallFrame::kSouth || side == WallFrame::kEast) drawing.x = -drawing.wide;
    if (side == WallFrame::kSouth || side == WallFrame::kWest) drawing.y = -drawing.tall;
}

// What stands before the wall of the hall and has the colours of a drawing `wide` pixels long
template <typename Make>
Build before_wall(WallFrame::Side side, double wide, double along, Make make) {
    return [=](bool fine, Built& to) {
        const Dot at = middle_of(side, wide);
        WallFrame frame(side, at.x, at.y, wide, kDeep);
        frame.hang(walls_of_hall(), along, kDeep);
        make(frame, fine, to.seen);
        bring_home(frame, to, true);
    };
}

void add_doors(Bodies& to) {
    // The first tile of the beam, for a door in the north, the south, the west and the east (doorways.cpp)
    constexpr int kBeams[4][4][2] = {{{50, 0}, {50, 1}, {62, 0}, {63, 0}}, {{58, 0}, {58, 0}, {58, 0}, {58, 0}}, {{62, 4}, {62, 5}, {66, 0}, {67, 0}}, {{62, 4}, {62, 5}, {66, 0}, {67, 0}}};
    constexpr std::pair<DoorLook, const char*> kLooks[] = {{DoorLook::kFramed, ""}, {DoorLook::kExit, "to the stairs"}, {DoorLook::kBlown, "blown open"}};
    constexpr std::pair<DoorLeaf::Part, const char*> kLeaves[] = {{DoorLeaf::kShutter, "a shutter"}, {DoorLeaf::kLocked, "a locked door"}};
    // What lies between the posts: the way through, a shutter, a lock. For each wall the first tile (door_drawing.cpp)
    enum Between { kNothing, kWay, kShutter, kLock };
    constexpr int kFirsts[][4][2] = {{}, {{74, 4}, {82, 4}, {80, 0}, {84, 0}}, {{70, 4}, {78, 4}, {78, 0}, {82, 0}}, {{86, 0}, {86, 4}, {90, 0}, {94, 0}}};
    const auto drawing_of_door = [&](int kind, WallFrame::Side side, int look, Between between) {
        const bool turned = side == WallFrame::kWest || side == WallFrame::kEast, first = side == WallFrame::kNorth || side == WallFrame::kWest;  // the beam, and then the rest
        const int columns = turned ? 3 : 4, rows = turned ? 4 : 3, top = kFirstRow + kind * kRows;
        std::vector<int> tiles;
        for (int at = 0; at < columns * rows; at++) {
            const int column = at % columns, row = at / columns, away = turned ? column : row, along = turned ? row : column, beam = first ? 0 : 2;
            const auto tile = [&](const int (&from)[2], int across, int down) { return (top + from[1] + down) * Sheet::kColumns + from[0] + across; };
            if (away == beam) tiles.push_back(turned ? tile(kBeams[look][side], 0, along) : tile(kBeams[look][side], along, 0));
            else if (between == kNothing) tiles.push_back(0);
            else tiles.push_back(turned ? tile(kFirsts[between][side], away - first, along) : tile(kFirsts[between][side], along, away - first));
        }
        return drawing_of(std::move(tiles), columns);
    };
    const auto add = [&](int kind, const std::string& what, const std::string& state, WallFrame::Side side, int look, Between between, auto make) {
        Body body;
        body.key = what + " " + std::to_string(kind);
        body.state = state;
        if (*kSides[side]) body.state += (state.empty() ? "" : ", ") + std::string(kSides[side]);
        body.drawing = drawing_of_door(kind, side, look, between);
        lay_before(side, body.drawing);
        constexpr double kPost = 4;
        body.build = before_wall(side, 32, kPost, make);
        to.push_back(std::move(body));
    };
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (const WallFrame::Side side : {WallFrame::kNorth, WallFrame::kSouth, WallFrame::kWest}) {
            for (const auto& [look, state] : kLooks) {
                // All stairs down of a floor are in the same wall, and the sheet has the sign over them only the way it hangs there.
                if (look == DoorLook::kExit && side != (kind % 2 ? WallFrame::kSouth : WallFrame::kNorth)) continue;
                for (const bool lower : {false, true}) {
                    if (lower && (look != DoorLook::kFramed || side == WallFrame::kWest)) continue;
                    const DoorFrame door{kind, look, lower, side};
                    add(kind, "door", lower ? "on the lower floor" : state, side, static_cast<int>(look), look == DoorLook::kFramed ? kWay : kNothing, [door](const WallFrame& frame, bool fine, std::vector<Corner>& corners) {
                        Modeller model(space_before_wall(frame), fine, corners);
                        build_door_piers(model, door);
                        build_door_lintel(model, door);
                    });
                }
            }
            for (const auto& [part, state] : kLeaves) {
                const DoorLeaf leaf{kind, part, side};
                add(kind, "door leaf", state, side, 0, part == DoorLeaf::kLocked ? kLock : kShutter, [leaf](const WallFrame& frame, bool fine, std::vector<Corner>& corners) {
                    Modeller model(leaf_space(frame), fine, corners);
                    build_door_leaf(model, leaf);
                });
            }
        }
    }
    add(0, "breach", "", WallFrame::kNorth, 2, kNothing, [](const WallFrame& frame, bool fine, std::vector<Corner>& corners) {
        Modeller model(space_before_wall(frame), fine, corners);
        build_door_piers(model, {0, DoorLook::kBreach, false, WallFrame::kNorth});
        build_door_lintel(model, {0, DoorLook::kBreach, false, WallFrame::kNorth});
    });
}

void add_pilasters(Bodies& to) {
    // As seen against a wall in the north, along one at a side, and on a low one in the south
    constexpr struct { WallFrame::Side side; PilasterPlace::Stand stand; int column, line, columns, rows; const char* state; double front; } kStands[] = {
        {WallFrame::kNorth, PilasterPlace::kLeaning, 152, 0, 2, 3, "", 0},
        {WallFrame::kWest, PilasterPlace::kUpright, 152, 4, 3, 2, "at a western wall", -90},
        {WallFrame::kSouth, PilasterPlace::kLying, 154, 1, 2, 3, "at a southern wall", 180},
    };
    for (int kind = 0; kind < kFloorKinds; kind++) {
        for (const auto& stand : kStands) {
            Body body;
            body.key = "pilaster " + std::to_string(kind);
            body.state = stand.state;
            body.place = Body::kLeans, body.front = stand.front;
            body.drawing = drawing_of(stand.column, kFirstRow + kind * kRows + stand.line, stand.columns, stand.rows);
            lay_before(stand.side, body.drawing);
            if (stand.side == WallFrame::kWest) body.also = {drawing_of(149, kFirstRow + kind * kRows + stand.line, stand.columns, stand.rows)};
            body.build = before_wall(stand.side, 16, 8, [kind, how = stand.stand](const WallFrame& frame, bool fine, std::vector<Corner>& corners) {
                const WallFrame::Place foot = frame.at(0, kDeep, 0), top = frame.at(0, 0, 0);
                Modeller model(space_before_wall(frame, how != PilasterPlace::kLeaning), fine, corners);
                build_pilaster(model, kind, {how, std::fabs(foot.x - top.x)});
            });
            to.push_back(std::move(body));
        }
    }
}

// Several tiles, each built in its own space, with the drawing that they have together
template <typename Make>
void add_tiles(Bodies& to, const char* what, int kind, const char* state, GameDrawing drawing, Make make) {
    Body body;
    body.key = std::string(what) + " " + std::to_string(kind);
    body.state = state;
    body.drawing = std::move(drawing);
    body.build = [make](bool fine, Built& built) { make(fine, built.seen); };
    to.push_back(std::move(body));
}

void add_low_walls(Bodies& to) {
    constexpr int kRail = 113, kLong = 3;  // the column of rails, and so many tiles of one are enough to see how it goes on
    constexpr int kVillage = 5;            // In its place are the stakes along the river (outdoors.cpp).
    for (int kind = 0; kind < kFloorKinds; kind++) {
        const int top = kFirstRow + kind * kRows, seed = kSeed + kind;
        // A post in the corner, and from there a rail to the east and one to the south
        std::vector<int> tiles;
        for (int at = 0; at < (kLong + 1) * (kLong + 1); at++) {
            const int column = at % (kLong + 1), row = at / (kLong + 1);
            tiles.push_back(column && row ? 0 : (top + (!column && !row ? 0 : column ? 2 : 1)) * Sheet::kColumns + kRail);
        }
        if (kind != kVillage) add_tiles(to, "rail", kind, "", drawing_of(tiles, kLong + 1), [kind, seed](bool fine, std::vector<Corner>& corners) {
            constexpr double kLowFront = 3, kSize = 0.86;  // where a post stands in its tile, and how large it is there (PropBuilder::add_low)
            for (int at = 0; at < 2 * kLong + 1; at++) {
                const int column = at > kLong ? at - kLong : 0, row = at > kLong ? 0 : at;
                ModelSpace space = space_on_floor(column * kTile, row * kTile, 0, column * kTile, row * kTile);
                RailTile rail{kind, !column && !row ? RailTile::kPost : column ? RailTile::kAcross : RailTile::kAlong, 0, kTile, seed + at};
                if (rail.form == RailTile::kPost) {
                    space.corner = space.corner + Vector{kTile / 2.0, kTile - kLowFront + 0.6, 0};
                    for (Vector* const way : {&space.right, &space.down, &space.out}) *way = *way * kSize;
                } else if (rail.form == RailTile::kAlong) {
                    rail.from = at == 1 ? 0 : kLowFront;
                    rail.to = kTile + (at == kLong ? 0 : kLowFront);
                }
                Modeller model(space, fine, corners);
                build_rail(model, rail);
            }
        });
        // The edge of a platform, which comes down on both sides of its steps: which of the tiles of its drawing lies where (BorderTile)
        constexpr const char* kEdge[] = {"34444445", "6......8", "6......8", "6.2..0.8", "9:;..9:;"};
        const auto platform = std::make_shared<Plot>(8, static_cast<int>(std::size(kEdge)));
        for (int row = 0; row < static_cast<int>(std::size(kEdge)); row++) {
            for (int column = 0; kEdge[row][column]; column++) {
                const int place = kEdge[row][column] - '0';
                if (place >= 0) platform->put(Props::kUpper, column, row, kRail - 3 + place % BorderTile::kColumns, top + place / BorderTile::kColumns);
            }
        }
        add_land(to, "border " + std::to_string(kind), "", platform);
        std::vector<int> steps(8, top * Sheet::kColumns + kRail - 2);
        add_tiles(to, "steps", kind, "", drawing_of(steps, 4), [kind, seed](bool fine, std::vector<Corner>& corners) {
            Modeller model(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            build_platform_steps(model, {kind, 4, 2, seed});
        });
        // A low wall with a pillar at its end
        std::vector<int> stones;
        for (int at = 0; at < 6 * 3; at++) stones.push_back((top + 3 + at / 6) * Sheet::kColumns + kRail + (at % 6 < 4 ? 0 : at % 6 - 3));
        add_tiles(to, "parapet", kind, "", drawing_of(stones, 6), [kind, seed](bool fine, std::vector<Corner>& corners) {
            Modeller model(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            build_parapet(model, {kind, Parapet::kAcross, 4, seed});
            Modeller pillar(space_on_floor(4 * kTile, 0, 0, 4 * kTile, 0), fine, corners);
            build_parapet(pillar, {kind, Parapet::kPillar, 1, seed});
        });
        std::vector<int> along;
        for (int at = 0; at < 2 * 7; at++) along.push_back((top + (at < 8 ? 2 : at / 2 - 1)) * Sheet::kColumns + kRail + 1 + at % 2);
        add_tiles(to, "parapet", kind, "from north to south", drawing_of(along, 2), [kind, seed](bool fine, std::vector<Corner>& corners) {
            Modeller model(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            build_parapet(model, {kind, Parapet::kAlong, 4, seed});
            Modeller pillar(space_on_floor(0, 4 * kTile, 0, 0, 4 * kTile), fine, corners);
            build_parapet(pillar, {kind, Parapet::kPillar, 1, seed});
        });
        for (const bool north : {true, false}) {
            std::vector<int> flight;  // its two sides stand apart from its steps on the sheet
            for (int at = 0; at < 4 * 4; at++) flight.push_back((top + 2 + at / 4) * Sheet::kColumns + (north ? 50 : 52) + (at % 4 == 0 ? 0 : at % 4 == 3 ? 1 : at % 4 + 3));
            add_tiles(to, "stairs", kind, north ? "to the north" : "to the south", drawing_of(flight, 4), [kind, seed, north](bool fine, std::vector<Corner>& corners) {
                Modeller model(space_on_floor(0, 0, 0, 0, 0), fine, corners);
                build_flight(model, {kind, north, seed});
                build_flight_ends(model, {kind, north, seed});
            });
        }
    }
}

void add_others(Bodies& to) {
    for (const bool is_open : {false, true}) {
        // As the game lays it: which columns of its drawing lie where. The bars before a prisoner have a lock in the middle, and an open cell has a way there.
        constexpr int kLeft = 56, kWide = 12, kSill = 3;  // its last row on the sheet, for both of its last ones here
        constexpr const char* kLaid[2][Jail::kRows] = {{"011111111115", "..11111111..", ".0111211115.", "..11121111..", "...055550..."},
                                                       {"011111111115", "..111..444..", ".0111..3335.", "..111..333..", "...00..00..."}};
        const Jail jail{kWide, is_open};
        const auto tile = [](int row, char column) { return column == '.' ? 0 : (row < kSill ? row : kSill) * Sheet::kColumns + kLeft + column - '0'; };
        std::vector<int> tiles, over;
        for (int at = 0; at < kWide * Jail::kRows; at++) {
            const int row = at / kWide;
            const char column = kLaid[is_open][row][at % kWide];
            tiles.push_back(tile(row, column));
            over.push_back(row == 2 && column == '2' ? tile(row, '1') : 0);  // the bars go on before the lock
        }
        Body body;
        body.key = "jail";
        body.state = is_open ? "open" : "";
        body.drawing = drawing_of(std::move(tiles), jail.tiles);
        body.drawing.over = std::move(over);
        body.build = modelled([jail](Modeller& model) { build_jail(model, jail); });
        to.push_back(std::move(body));
    }
    constexpr int kSewers = 4, kHoleLeft = 124, kHoleTop = kFirstRow + kSewers * kRows, kSide = 4;
    add_tiles(to, "rim", kSewers, "", drawing_of(kHoleLeft, kHoleTop, kSide, kSide), [](bool fine, std::vector<Corner>& corners) {
        for (int at = 0; at < kSide * kSide; at++) {
            const int column = at % kSide, row = at / kSide;
            const bool between = column == 1 || column == 2;
            if (between && (row == 1 || row == 2)) continue;
            const RimTile rim{column == 0 ? RimTile::kLeft : between ? RimTile::kBetween : RimTile::kRight, row == 0 ? RimTile::kTop : row == kSide - 1 ? RimTile::kBottom : RimTile::kSide};
            Modeller model(space_on_floor(column * kTile, row * kTile, 0, column * kTile, row * kTile), fine, corners);
            build_rim(model, rim, column * 7 + row * 13);
        }
    });
}

}  // namespace

void add_stonework(Bodies& to) {
    add_doors(to);
    add_pilasters(to);
    add_low_walls(to);
    add_others(to);
}

}  // namespace beyond
