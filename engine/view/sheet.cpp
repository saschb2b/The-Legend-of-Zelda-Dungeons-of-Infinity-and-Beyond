#include "view/sheet.h"

#include "draw/tiles.h"
#include "view/cells.h"
#include "view/parapets.h"
#include "view/pieces.h"
#include "view/rails.h"
#include "view/rims.h"
#include "view/wall_styles.h"

namespace beyond {

namespace {

constexpr uint8_t kOnFloor = 1 << Sheet::kFloor, kOnWall = 1 << Sheet::kWall, kAbove = 1 << Sheet::kOverhead;
constexpr uint8_t kAnywhere = kOnWall | kAbove;

// A rectangle of the sheet, in tiles. What stands has its foot at the rectangle's lower edge.
struct Block {
    uint8_t left, top, width, height;
    Prop::Shape shape;
    uint8_t rows;   // as in Prop. For what stands the empty pixels above that edge
    uint8_t where;  // the uses for which this counts, as bits
    uint8_t crown = 0, crown_width = 1;  // the first number for Prop::across, and for how many tiles
};

// Where two of them overlap, the later one counts.
constexpr Block kBlocks[] = {
    // The village: hedges, then roofs and the walls below them
    {40, 76, 5, 5, Prop::kTop, 1, kAnywhere},
    {40, 81, 5, 1, Prop::kFront, 1, kAnywhere},
    {42, 78, 1, 1, Prop::kFront, 1, kAnywhere},
    {0, 76, 14, 6, Prop::kRoof, 2, kAbove},
    {0, 82, 7, 2, Prop::kFront, 2, kOnWall},
    {18, 79, 7, 6, Prop::kRoof, 2, kAbove},
    {0, 84, 7, 6, Prop::kRoof, 2, kAbove},
    {0, 90, 7, 2, Prop::kFront, 2, kOnWall},
    {7, 84, 4, 4, Prop::kRoof, 2, kAbove},
    {7, 88, 4, 2, Prop::kFront, 2, kOnWall},
    {11, 82, 3, 3, Prop::kTop, 2, kAbove},
    {11, 85, 3, 2, Prop::kFront, 2, kOnWall},
    {11, 87, 2, 2, Prop::kFront, 2, kOnWall},
    {17, 89, 4, 3, Prop::kTop, 3, kAbove},
    {17, 89, 4, 3, Prop::kFront, 0, kOnWall},
    {15, 89, 2, 3, Prop::kFront, 3, kOnWall},
    {15, 86, 2, 1, Prop::kFront, 0, kOnWall},
    // The outer wall of the castle: its top, its front, and the side of the part that runs to the north
    {88, 87, 4, 4, Prop::kTop, 3, kAnywhere},
    {89, 81, 3, 6, Prop::kTop, 3, kAnywhere},
    {92, 81, 1, 4, Prop::kTop, 3, kAnywhere},
    {88, 91, 4, 3, Prop::kFront, 3, kAnywhere},
    {92, 85, 1, 9, Prop::kSlope, 3, kAnywhere},
    // The logs of a bridge over lava
    {134, 94, 1, 4, Prop::kLog, 1, kAnywhere},
    {130, 98, 4, 1, Prop::kLog, 2, kAnywhere},
    // Trees, bushes, flowers, fences, statues, graves and the gate
    {93, 76, 8, 10, Prop::kStand, 0, kAnywhere, 1, 8},
    {34, 82, 8, 4, Prop::kStand, 0, kAnywhere, 9, 4},
    {47, 76, 3, 4, Prop::kStand, 0, kAnywhere},
    {45, 76, 2, 3, Prop::kStand, 0, kAnywhere},
    {45, 79, 2, 3, Prop::kStand, 0, kAnywhere},
    {42, 82, 4, 4, Prop::kStand, 0, kAnywhere},
    {18, 76, 7, 3, Prop::kStand, 0, kAnywhere},
    {26, 82, 4, 2, Prop::kStand, 0, kAnywhere},
    {26, 84, 4, 2, Prop::kStand, 0, kAnywhere},
    {26, 86, 4, 3, Prop::kStand, 2, kAnywhere},
    {27, 89, 3, 3, Prop::kStand, 0, kAnywhere},
    {30, 86, 6, 7, Prop::kStand, 0, kAnywhere},
    {36, 87, 4, 6, Prop::kStand, 0, kAnywhere},
    {40, 86, 4, 7, Prop::kStand, 0, kAnywhere},
    {46, 85, 4, 4, Prop::kStand, 0, kAnywhere},
    {48, 89, 2, 2, Prop::kStand, 0, kAnywhere},
    {48, 91, 2, 2, Prop::kStand, 0, kAnywhere},
    // Counters
    {80, 80, 6, 2, Prop::kTop, 1, kAnywhere},
    {80, 82, 2, 1, Prop::kTop, 1, kAnywhere},
    {82, 82, 3, 1, Prop::kFront, 1, kAnywhere},
    // Furniture
    {50, 76, 16, 4, Prop::kStand, 0, kAnywhere},
    {66, 76, 14, 4, Prop::kStand, 2, kAnywhere},
    {80, 76, 6, 3, Prop::kStand, 0, kAnywhere},
    {50, 80, 8, 6, Prop::kStand, 0, kAnywhere},
    {58, 80, 10, 5, Prop::kStand, 0, kAnywhere},
    {68, 81, 12, 4, Prop::kStand, 0, kAnywhere},
    {58, 85, 23, 5, Prop::kStand, 0, kAnywhere},
    {81, 86, 4, 2, Prop::kStand, 0, kAnywhere},
    {81, 88, 4, 2, Prop::kStand, 0, kAnywhere},
    {58, 90, 28, 3, Prop::kStand, 0, kAnywhere},
    {50, 86, 2, 2, Prop::kStand, 0, kOnFloor},
    {50, 88, 2, 2, Prop::kStand, 0, kOnFloor},
    // A block like those that can be pushed, a plate under a pot, prison bars, a fountain and two pedestals
    {1, 0, 2, 2, Prop::kStand, 0, kOnWall},
    {1, 2, 2, 2, Prop::kStand, 0, kOnFloor}, {9, 2, 2, 2, Prop::kStand, 0, kOnWall},
    {56, 0, 6, 4, Prop::kBars, 0, kAnywhere},
    {28, 0, 12, 4, Prop::kStand, 0, kAnywhere},
    // Statues, tables, rocks and cauldrons, four for the floors of a kind. One of them is a hole
    {116, 4, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 10, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 16, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 22, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 28, 8, 4, Prop::kStand, 0, kAnywhere},
    {128, 28, 4, 4, Prop::kStand, 0, kAnywhere},
    {116, 34, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 40, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 46, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 52, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 58, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 64, 16, 4, Prop::kStand, 0, kAnywhere},
    {116, 70, 16, 4, Prop::kStand, 0, kAnywhere},
    {134, 84, 4, 4, Prop::kStand, 0, kAnywhere},  // a block with a mask on it
    // The bridges of the village
    {26, 76, 4, 5, Prop::kBuilt, 0, kAnywhere},
    {30, 76, 5, 4, Prop::kBuilt, 0, kAnywhere},
};

// Between row 4 and row 76 lie the tiles of twelve kinds of floor, six rows for each, with everything at the same place.
constexpr int kFloorsTop = 4, kFloorKinds = 12, kKindRows = 6, kFloorsBottom = kFloorsTop + kFloorKinds * kKindRows;
constexpr int kSewers = 4;

constexpr int kTiles = Sheet::kColumns * Sheet::kRows;

// What the two walls and the two floors of each kind are made of.
constexpr Matter::Kind kMadeOf[kFloorKinds][4] = {
    {Matter::kPlaster, Matter::kStone, Matter::kMarble, Matter::kCloth},  // the castle
    {Matter::kStone, Matter::kStone, Matter::kStone, Matter::kStone},
    {Matter::kStone, Matter::kStone, Matter::kRough, Matter::kRough},
    {Matter::kRough, Matter::kRough, Matter::kStone, Matter::kStone},
    {Matter::kStone, Matter::kWet, Matter::kWet, Matter::kStone},
    {Matter::kRough, Matter::kRough, Matter::kVarnish, Matter::kVarnish},  // caves of the village
    {Matter::kRough, Matter::kRough, Matter::kSand, Matter::kStone},
    {Matter::kStone, Matter::kStone, Matter::kStone, Matter::kStone},
    {Matter::kWet, Matter::kWet, Matter::kGlaze, Matter::kGlaze},  // the temple under water
    {Matter::kRough, Matter::kRough, Matter::kRough, Matter::kRough},
    {Matter::kRough, Matter::kCrystal, Matter::kCrystal, Matter::kCrystal},
    {Matter::kStone, Matter::kStone, Matter::kCloth, Matter::kCloth},  // the fortress
};

// The rest of the sheet, again in rectangles of which the later ones count.
struct Patch {
    uint8_t left, top, width, height;
    Matter::Kind matter;
};
constexpr Patch kPatches[] = {
    {0, 0, 156, 4, Matter::kStone},
    {15, 0, 3, 3, Matter::kCloth},  // rugs
    {9, 2, 2, 2, Matter::kVarnish},  // the stand of a globe with snow
    {7, 0, 2, 4, Matter::kNone},    // what stays of a bush on whatever it stood
    {56, 0, 6, 4, Matter::kIron},   // prison bars
    {70, 0, 16, 4, Matter::kWood},
    {86, 0, 34, 4, Matter::kNone},  // water, blood, bones and grass on the floor
    // The village
    {0, 76, 156, 24, Matter::kStone},
    {0, 76, 14, 6, Matter::kRoof}, {18, 79, 7, 6, Matter::kRoof}, {0, 84, 11, 6, Matter::kRoof},
    {0, 82, 7, 2, Matter::kPlaster}, {0, 90, 7, 2, Matter::kPlaster}, {7, 88, 4, 2, Matter::kPlaster},
    {40, 76, 5, 6, Matter::kLeaves}, {34, 82, 8, 4, Matter::kLeaves}, {93, 76, 8, 10, Matter::kLeaves},
    {45, 76, 5, 6, Matter::kLeaves}, {18, 76, 7, 3, Matter::kLeaves}, {48, 91, 2, 2, Matter::kVarnish},
    {26, 82, 4, 9, Matter::kWood},
    {84, 86, 17, 8, Matter::kGrass},
    {88, 81, 5, 13, Matter::kWet},  // the castle's outer wall, which always stands in the rain
    {34, 84, 3, 1, Matter::kSand},
    {35, 76, 5, 5, Matter::kEarth}, {88, 76, 5, 5, Matter::kEarth},  // paths
    {50, 76, 16, 4, Matter::kVarnish}, {66, 76, 6, 4, Matter::kVarnish}, {72, 76, 8, 4, Matter::kStone},
    {80, 76, 6, 3, Matter::kSteel}, {80, 80, 6, 3, Matter::kLacquer},
    {50, 80, 8, 6, Matter::kCloth}, {58, 80, 22, 13, Matter::kVarnish}, {50, 86, 8, 7, Matter::kVarnish},
    {81, 86, 4, 4, Matter::kIron}, {80, 90, 6, 3, Matter::kWood}, {85, 81, 2, 2, Matter::kCloth},
    {101, 76, 55, 18, Matter::kPlaster}, {101, 82, 17, 12, Matter::kStone},
    {119, 80, 18, 4, Matter::kCrystal},
    {126, 94, 8, 4, Matter::kFire},
    // What stands in the rooms of the dungeons, four things for each kind of floor, and what lies on them. The others are of stone
    {116, 4, 8, 4, Matter::kGold}, {117, 5, 2, 2, Matter::kCloth}, {121, 5, 2, 2, Matter::kCloth}, {124, 4, 4, 4, Matter::kVarnish},
    {124, 8, 4, 2, Matter::kGlaze}, {116, 10, 12, 4, Matter::kWood}, {116, 14, 8, 2, Matter::kGlaze},
    {116, 16, 8, 4, Matter::kWood}, {124, 16, 4, 4, Matter::kIron}, {116, 20, 4, 2, Matter::kIron}, {116, 28, 8, 4, Matter::kIron},
    {120, 34, 4, 4, Matter::kRough}, {120, 40, 4, 4, Matter::kGold}, {116, 52, 12, 4, Matter::kGlaze},
    {116, 58, 8, 4, Matter::kIron}, {124, 58, 4, 4, Matter::kRough}, {116, 62, 4, 2, Matter::kLamp}, {124, 64, 4, 4, Matter::kRough},
    {116, 70, 12, 4, Matter::kIron},
    // The stones below hedges, and roofs of leaves
    {42, 82, 4, 4, Matter::kBone}, {40, 81, 5, 1, Matter::kStone}, {42, 78, 1, 1, Matter::kStone}, {7, 84, 4, 4, Matter::kLeaves},
    // Ours (additions.txt): the carpet of the arcade, its hem, the polished stones around it, and what lies below the plates of its stage
    {24, 95, 16, 1, Matter::kCloth}, {44, 94, 2, 2, Matter::kMarble}, {24, 96, 60, 3, Matter::kCloth}, {0, 99, 76, 1, Matter::kCloth}, {46, 94, 1, 1, Matter::kGlass},
};

struct Place {
    int column, row;
};
Place place_of(uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber);
    return {number % Sheet::kColumns, number / Sheet::kColumns};
}
// The walls of the last floor lie apart from the others, in the same order as each of those.
constexpr int kLastTop = 88, kLastLeft = 118, kLastColumns = 17;
bool is_last_wall(int column, int row) { return row >= kLastTop && row < kLastTop + kKindRows && column >= kLastLeft && column < kLastLeft + kLastColumns; }
// So do those of houses, of which there are three kinds.
constexpr int kHousesTop = 76, kHousesLeft = 101;
bool is_house_wall(int column, int row) { return row >= kHousesTop && row < kHousesTop + kHouseKinds * kKindRows && column >= kHousesLeft && column < kHousesLeft + kLastColumns; }
size_t tile_at(int column, int row) { return static_cast<size_t>(row * Sheet::kColumns + column); }
size_t index_of(Sheet::Use use, size_t tile) { return static_cast<size_t>(use * kTiles) + tile; }

void fill(std::vector<Prop>& props, const Block& block) {
    const bool stands = Prop{block.shape}.stands(), tall = stands || (block.shape == Prop::kFront && block.rows > 0);
    for (int row = 0; row < block.height; row++) {
        Prop prop;
        prop.shape = block.shape;
        prop.rows = tall ? static_cast<uint8_t>(block.height - row) : block.rows;
        prop.gap = stands ? block.rows : static_cast<uint8_t>(0);
        for (int column = 0; column < block.width; column++) {
            if (block.shape == Prop::kBars) prop.at = static_cast<uint8_t>(row * block.width + column);
            if (block.crown) prop.across = static_cast<uint8_t>(block.crown + column % block.crown_width);
            for (const Sheet::Use use : {Sheet::kFloor, Sheet::kWall, Sheet::kOverhead}) {
                if (block.where & 1 << use) props[index_of(use, tile_at(block.left + column, block.top + row))] = prop;
            }
        }
    }
}

// Rails, and the borders of platforms.
void fill_rails(std::vector<Prop>& props, int kind, int top) {
    constexpr int kColumn = 113, kFront = 3;
    for (int row = 0; row < 4; row++) {
        for (int column = kColumn - 3; column <= kColumn; column++) {
            const bool is_rail = column == kColumn, is_inside = column == kColumn - 2;
            // Not the floor inside the border and what follows the rails.
            if (is_inside ? row % 2 == 0 : is_rail && row == 3) continue;
            const bool has_front = is_rail ? row != 1 : is_inside || row == 3;
            Prop prop;
            prop.shape = Prop::kLow;
            prop.rows = 1;
            prop.across = static_cast<uint8_t>(is_rail ? RailTile::kPost + row : Prop::kBorder + row * 3 + column - (kColumn - 3));
            prop.kind = static_cast<uint8_t>(kind);
            prop.gap = has_front ? kFront : 0;
            props[index_of(Sheet::kWall, tile_at(column, top + row))] = prop;
        }
    }
    Prop step;
    step.shape = Prop::kStep;
    step.kind = static_cast<uint8_t>(kind);
    props[index_of(Sheet::kFloor, tile_at(kColumn - 2, top))] = step;
}

// The low walls that divide rooms: one column of what runs from west to east and two of a pillar, and above that what runs from north to south.
void fill_parapets(std::vector<Prop>& props, int kind, int top) {
    constexpr int kLeft = 113, kHigh = 3;
    const auto fill_one = [&](int column, int row, Parapet::Form form) {
        Prop prop;
        prop.shape = Prop::kLow;
        prop.rows = static_cast<uint8_t>(kHigh - row);
        prop.kind = static_cast<uint8_t>(kind);
        prop.across = static_cast<uint8_t>(Prop::kParapet + form);
        props[index_of(Sheet::kWall, tile_at(column, top + row))] = prop;
    };
    for (int at = 0; at < 3 * kHigh; at++) {
        const int column = at % 3;
        fill_one(kLeft + column, at / 3, at == 0 ? Parapet::kAcross : at == 1 ? Parapet::kPillar : Parapet::kRest);
    }
    fill_one(kLeft + 1, -1, Parapet::kAlong);
    fill_one(kLeft + 2, -1, Parapet::kRest);
}

// Two columns with their sides and two with their steps, for those that rise to the north and for those that rise to the south.
void fill_stairs(std::vector<Prop>& props, int top, int kind) {
    constexpr int kLeft = 50, kWidth = 8;
    for (int at = 0; at < 4 * kWidth; at++) {
        Prop prop;
        prop.shape = Prop::kStairs;
        prop.rows = 1;
        prop.kind = static_cast<uint8_t>(kind);
        prop.across = static_cast<uint8_t>(at % kWidth);
        prop.gap = static_cast<uint8_t>(at / kWidth);
        props[index_of(Sheet::kWall, tile_at(kLeft + at % kWidth, top + at / kWidth))] = prop;
    }
}

// The rocks around the coals of a forge (coal_pits.h), and the rim of the hole in the sewers.
void fill_rims(std::vector<Prop>& props) {
    constexpr int kForgeLeft = 118, kForgeTop = 76, kHoleLeft = 124, kHoleTop = kFloorsTop + kSewers * kKindRows;
    for (int at = 0; at < 16; at++) {
        const int column = at % 4, row = at / 4;
        const bool is_middle = column == 1 || column == 2;
        Prop prop;
        prop.shape = Prop::kBuilt;
        if (!(row == 1 && is_middle)) props[index_of(Sheet::kWall, tile_at(kForgeLeft + column, kForgeTop + row))] = prop;
        // What is within the hole stays as it is drawn.
        if ((row == 1 || row == 2) && is_middle) continue;
        const RimTile rim{column == 0 ? RimTile::kLeft : is_middle ? RimTile::kBetween : RimTile::kRight, row == 0 ? RimTile::kTop : row == 3 ? RimTile::kBottom : RimTile::kSide};
        prop.shape = Prop::kLow;
        prop.rows = 1;
        prop.gap = row == 3 ? 3 : 0;
        prop.across = static_cast<uint8_t>(Prop::kRim + rim.number());
        props[index_of(Sheet::kWall, tile_at(kHoleLeft + column, kHoleTop + row))] = prop;
    }
}

Matter::Kind matter_of_kind(int kind, int column, int row) {
    constexpr int kCaves = 5;
    const Matter::Kind(&own)[4] = kMadeOf[kind];
    if (column == 8 && row >= 2 && row < 4) return Matter::kStone;  // the ceiling
    if (column < 17) return own[0];
    if (column < 34) return own[1];
    if (column < 42) return Matter::kNone;  // shadows, cracks and moss
    if (column < 50) {
        if (row >= 2) return own[2] == Matter::kMarble || own[2] == Matter::kGlaze ? Matter::kMarble : Matter::kStone;  // kerbs
        if (kind == kCaves && column % 4 < 2) return Matter::kEarth;
        return own[column < 46 ? 2 : 3];
    }
    if (column < 70) return Matter::kStone;
    if (column >= 102 && column < 108 && row >= 4) return own[2] == Matter::kCloth ? Matter::kStone : own[2];  // the ragged edge of a floor over a pit
    if (column < 110) return Matter::kWood;
    if (column == 113 && row < 3) return kind == 2 ? Matter::kIron : kind == kCaves || kind == 9 ? Matter::kWood : Matter::kStone;
    if (column < 113 && row < 4) return Matter::kMarble;
    return Matter::kStone;
}

}  // namespace

Sheet::Sheet() : props_(kUses * kTiles), matters_(kTiles), upons_(kTiles) {
    for (const Block& block : kBlocks) fill(props_, block);
    for (int number = 0; number < kPieceCount; number++) {
        const Piece& piece = kPieceTable[number];
        for (int at = 0; at < piece.width * piece.height; at++) {
            const size_t tile = static_cast<size_t>(piece.tile(at));
            const int row = at / piece.width;
            if (piece.below) {
                Prop& prop = props_[index_of(row < 2 ? kOverhead : kFloor, tile)];
                prop = {};
                prop.shape = Prop::kStand;
                prop.rows = static_cast<uint8_t>(piece.height - row);
            }
            for (const Use use : {kFloor, kWall, kOverhead}) {
                Prop& prop = props_[index_of(use, tile)];
                if (prop.shape != Prop::kStand) continue;
                prop.piece = static_cast<uint8_t>(number + 1);
                prop.at = static_cast<uint8_t>(at);
            }
        }
    }
    for (int kind = 0; kind < kFloorKinds; kind++) {
        const int first = kFloorsTop + kind * kKindRows;
        fill_rails(props_, kind, first);
        fill_stairs(props_, first + 2, kind);
        fill_parapets(props_, kind, first + 3);
        for (int at = 0; at < kKindRows * kColumns;
             at++) matters_[tile_at(at % kColumns, first + at / kColumns)] = matter_of_kind(kind, at % kColumns, at / kColumns);
    }
    fill_rims(props_);
    fill(props_, {113, 34, 1, 3, Prop::kBuilt, 0, kAnywhere});  // the stakes along the river of the village, which are no rail
    for (const Patch& patch : kPatches) {
        for (int at = 0; at < patch.width * patch.height;
             at++) matters_[tile_at(patch.left + at % patch.width, patch.top + at / patch.width)] = patch.matter;
    }
    matters_[0] = Matter::kNone;
    for (const Upon& upon : kUponTable) {
        for (int at = 0; at < upon.width * upon.height; at++) upons_[tile_at(upon.left + at % upon.width, upon.top + at / upon.width)] = 1;
    }
}

Prop Sheet::prop(uint32_t tile, Use use) const {
    const uint32_t number = tile & kTileNumber;
    // Those that are turned over or on their side are used for something else.
    if (number >= static_cast<uint32_t>(kTiles) || (tile & (kTileFlipped | kTileTurned))) return {};
    const Place at = place_of(tile);
    if (at.column >= Small::kLeft && at.column < Small::kLeft + Small::kWidth && at.row >= Small::kTop &&
        at.row < Small::kTop + Small::kHeight) {
        if (use != kWall) return {};
        Prop prop;
        prop.shape = Prop::kSmall;
        prop.rows = 1;
        prop.across = static_cast<uint8_t>(at.column - Small::kLeft);
        // Mirrored ones follow after the others.
        prop.gap = static_cast<uint8_t>(at.row - Small::kTop + (tile & kTileMirrored ? Small::kHeight : 0));
        return prop;
    }
    Prop prop = props_[index_of(use, number)];
    if (prop.shape == Prop::kLow && prop.across >= Prop::kRim && tile & kTileMirrored) {
        RimTile rim = RimTile::of_number(prop.across - Prop::kRim);
        rim.column = static_cast<RimTile::Column>(RimTile::kRight - rim.column);
        prop.across = static_cast<uint8_t>(Prop::kRim + rim.number());
    }
    if (prop.piece && tile & kTileMirrored) {
        const int width = kPieceTable[prop.piece - 1].width, across = prop.at % width;
        prop.at = static_cast<uint8_t>(prop.at - across + width - 1 - across);
        prop.mirrored = true;
    }
    return prop;
}

Matter::Kind Sheet::matter(uint32_t tile) const {
    const uint32_t number = tile & kTileNumber;
    return number < static_cast<uint32_t>(kTiles) ? matters_[number] : Matter::kNone;
}

bool Sheet::shows_upon(uint32_t tile) const {
    const uint32_t number = tile & kTileNumber;
    return number < static_cast<uint32_t>(kTiles) && !(tile & (kTileFlipped | kTileTurned)) && upons_[number];
}

bool Sheet::is_wall(uint32_t tile) {
    const Place at = place_of(tile);
    if (!tile || at.row < kFloorsTop) return false;
    if (at.row < kFloorsBottom) return at.column < 34;
    if (at.row < 80 && at.column >= 118 && at.column < 122) return false;                  // the forge
    if (at.row >= 84 && at.row < 88 && at.column >= 134 && at.column < 138) return false;  // blocks with a mask on them
    return at.column >= 101 || (at.row >= 94 && at.column >= 84);
}

bool Sheet::is_lower_wall(uint32_t tile) {
    const Place at = place_of(tile);
    return at.row >= kFloorsTop && at.row < kFloorsBottom && at.column >= 17 && at.column < 34;
}

int Sheet::wall_kind(uint32_t tile) {
    const Place at = place_of(tile);
    return is_house_wall(at.column, at.row) ? kHouseWalls + (at.row - kHousesTop) / kKindRows : is_last_wall(at.column, at.row) ? kLastWalls : (at.row - kFloorsTop) / kKindRows;
}

uint32_t Sheet::beam_of(uint32_t tile) {
    constexpr int kSouthern = 9, kOuter = 4;  // where a block has the outer edge of a southern wall
    const Place at = place_of(tile);
    if (!is_house_wall(at.column, at.row)) return 0;
    return static_cast<uint32_t>(tile_at(kHousesLeft + kSouthern, at.row - (at.row - kHousesTop) % kKindRows + kOuter));
}

uint8_t Sheet::wall_mark(uint32_t tile, bool lower) {
    Place at = place_of(tile);
    if (is_last_wall(at.column, at.row)) at = {at.column - kLastLeft, at.row - kLastTop + kFloorsTop};
    if (is_house_wall(at.column, at.row)) at = {at.column - kHousesLeft, (at.row - kHousesTop) % kKindRows + kFloorsTop};
    if (!tile || at.row < kFloorsTop || at.row >= kFloorsBottom || at.column >= 34) return WallMark::kNone;
    if (tile & (kTileMirrored | kTileFlipped | kTileTurned)) return WallMark::kWall;
    // Where the sheet has the straight pieces of upper walls and those of lower ones: for each side the first tile, as one looks at it, and
    // which way its rows and columns go.
    struct Straight { int side, column, line, columns, lines; };
    constexpr Straight kStraight[2][4] = {{{WallMark::kNorth, 6, 0, 2, 3}, {WallMark::kSouth, 9, 2, 2, 3}, {WallMark::kWest, 6, 3, 3, 2}, {WallMark::kEast, 8, 0, 3, 2}},
                                          {{WallMark::kNorth, 23, 0, 2, 3}, {WallMark::kSouth, 26, 2, 2, 3}, {WallMark::kWest, 23, 3, 3, 2}, {WallMark::kEast, 25, 0, 3, 2}}};
    const int line = (at.row - kFloorsTop) % kKindRows;
    for (const Straight& piece : kStraight[lower]) {
        const int across = at.column - piece.column, down = line - piece.line;
        if (across < 0 || down < 0 || across >= piece.columns || down >= piece.lines) continue;
        const bool upright = piece.side == WallMark::kNorth || piece.side == WallMark::kSouth;
        const int along = upright ? across : down, deep = piece.side == WallMark::kNorth ? down : piece.side == WallMark::kSouth ? 2 - down : piece.side == WallMark::kWest ? across : 2 - across;
        return static_cast<uint8_t>(WallMark::kStraight + piece.side * 6 + deep * 2 + along);
    }
    return WallMark::kWall;
}

bool Sheet::is_doorway(uint32_t tile) {
    const Place at = place_of(tile);
    if (at.row < kFloorsTop) return at.column >= 70 && at.column < 74;
    return at.row < kFloorsBottom && at.column >= 106 && at.column < 110 && (at.row - kFloorsTop) % kKindRows < 4;
}

bool Sheet::is_broken(uint32_t tile) {
    const Place at = place_of(tile);
    return at.row >= kFloorsTop && at.row < kFloorsBottom && at.column >= 102 && at.column < 108 && (at.row - kFloorsTop) % kKindRows >= 4;
}

uint32_t Sheet::cooled(uint32_t tile) {
    constexpr int kLeft = 101, kTop = 94, kRight = 112, kBottom = 100, kToLeft = 84, kToTop = 36;  // where it is, and how far away the brown one
    const Place at = place_of(tile);
    if (at.column < kLeft || at.column >= kRight || at.row < kTop || at.row >= kBottom) return tile;
    return tile - static_cast<uint32_t>(kToTop * kColumns + kToLeft);
}

// Two rows of it below the gate, whose outer edges are ragged, and one below the lintels of wood, with its two ends.
bool Sheet::is_gate_shadow(uint32_t tile) {
    constexpr int kLeft = 35, kTop = 79, kLast = 81;
    const Place at = place_of(tile);
    return (at.column == kLeft && at.row >= kTop && at.row <= kLast) || (at.row == kLast && at.column > kLeft && at.column < kLeft + 3);
}

bool Sheet::is_lava_edge(uint32_t tile) {
    const Place at = place_of(tile);
    return at.row >= 94 && at.row < 100 && at.column >= 118 && at.column < 126;
}

Liquid Sheet::liquid(uint32_t tile) {
    constexpr int kFirst = 86, kWide = 6, kMoat = 93;
    const Place at = place_of(tile);
    if (at.row < 4 && at.column >= kFirst && at.column < kFirst + 3 * kWide) {
        return static_cast<Liquid>(static_cast<int>(Liquid::kBlue) + (at.column - kFirst) / kWide);
    }
    return at.row == 87 && at.column == kMoat ? Liquid::kBlue : Liquid::kNone;
}

bool Sheet::is_film(uint32_t tile) {
    const int row = place_of(tile).row;
    return liquid(tile) != Liquid::kNone && (row == 2 || row == 3);
}

bool Sheet::is_rampart(uint32_t tile) {
    const Place at = place_of(tile);
    return at.column >= 88 && at.column < 93 && at.row >= 81 && at.row < 94;
}

}  // namespace beyond
