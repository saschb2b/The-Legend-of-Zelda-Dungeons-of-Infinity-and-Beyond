#include "view/sheet.h"

#include "draw/tiles.h"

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
    Ball::Kind ball = Ball::kNone;  // one or more of them side by side
};

// Where two of them overlap, the later one counts.
constexpr Block kBlocks[] = {
    // The village: hedges, then roofs and the walls below them
    {40, 76, 5, 5, Prop::kTop, 1, kAnywhere},
    {40, 81, 5, 1, Prop::kFront, 1, kAnywhere},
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
    // Trees, bushes, flowers, fences, statues, graves and the gate
    {93, 76, 8, 10, Prop::kStand, 0, kAnywhere, Ball::kTree},
    {34, 82, 8, 4, Prop::kStand, 0, kAnywhere, Ball::kBush},
    {47, 76, 3, 4, Prop::kStand, 0, kAnywhere, Ball::kThreeLobes},
    {45, 76, 2, 3, Prop::kStand, 0, kAnywhere, Ball::kSmallBush},
    {45, 79, 2, 3, Prop::kStand, 0, kAnywhere},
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
    {80, 82, 5, 1, Prop::kFront, 1, kAnywhere},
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
    // Prison bars, a fountain, and the pedestals of a Kinstone and of the machine that charges rods, both with steps at their back
    {56, 0, 6, 4, Prop::kBars, 0, kAnywhere},
    {28, 0, 4, 4, Prop::kStand, 0, kAnywhere},
    {32, 0, 8, 3, Prop::kStep, 1, kAnywhere},
    {32, 3, 8, 1, Prop::kFront, 1, kAnywhere},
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
};

// Between row 4 and row 76 lie the tiles of twelve kinds of floor, six rows for each, with everything at the same place.
constexpr int kFloorsTop = 4, kFloorKinds = 12, kKindRows = 6, kFloorsBottom = kFloorsTop + kFloorKinds * kKindRows;

constexpr int kTiles = Sheet::kColumns * Sheet::kRows;

void fill(std::vector<Prop>& props, const Block& block) {
    const bool stands = Prop{block.shape}.stands(), tall = stands || (block.shape == Prop::kFront && block.rows > 0);
    for (int row = 0; row < block.height; row++) {
        const uint8_t rows = tall ? static_cast<uint8_t>(block.height - row) : block.rows;
        Prop prop{block.shape, rows, stands ? block.rows : static_cast<uint8_t>(0), block.ball, 0};
        for (int column = 0; column < block.width; column++) {
            if (block.ball) prop.column = static_cast<uint8_t>(column % kBalls[block.ball].tiles);
            const int tile = (block.top + row) * Sheet::kColumns + block.left + column;
            for (int use = 0; use < Sheet::kUses; use++) {
                if (block.where & 1 << use) props[static_cast<size_t>(use * kTiles + tile)] = prop;
            }
        }
    }
}

struct Place {
    int column, row;
};
Place place_of(uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber);
    return {number % Sheet::kColumns, number / Sheet::kColumns};
}

}  // namespace

Sheet::Sheet() : props_(kUses * kTiles) {
    for (const Block& block : kBlocks) fill(props_, block);
    // Pillars are a top, their front and another top.
    for (int kind = 0; kind < kFloorKinds; kind++) {
        const uint8_t top = static_cast<uint8_t>(kFloorsTop + 4 + kind * kKindRows);
        fill(props_, {136, top, 2, 2, Prop::kTop, 2, kAbove});
        fill(props_, {140, top, 2, 2, Prop::kTop, 2, kAbove});
        fill(props_, {138, top, 2, 2, Prop::kFront, 2, kOnFloor});
    }
}

Prop Sheet::prop(uint32_t tile, Use use) const {
    const uint32_t number = tile & kTileNumber;
    // Those that are turned over or on their side are used for something else.
    if (number >= static_cast<uint32_t>(kTiles) || (tile & (kTileFlipped | kTileTurned))) return {};
    return props_[static_cast<size_t>(use * kTiles) + number];
}

bool Sheet::is_wall(uint32_t tile) {
    const Place at = place_of(tile);
    if (!tile || at.row < kFloorsTop) return false;
    if (at.row < kFloorsBottom) return at.column < 34;
    return at.column >= 101 || (at.row >= 94 && at.column >= 84);
}

bool Sheet::is_doorway(uint32_t tile) {
    const Place at = place_of(tile);
    if (at.row < kFloorsTop) return at.column >= 70 && at.column < 74;
    return at.row < kFloorsBottom && at.column >= 106 && at.column < 110 && (at.row - kFloorsTop) % kKindRows < 4;
}

}  // namespace beyond
