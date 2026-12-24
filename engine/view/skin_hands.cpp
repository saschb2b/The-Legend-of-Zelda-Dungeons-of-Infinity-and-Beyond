#include "view/skin_hands.h"

#include <algorithm>

#include "draw/tiles.h"
#include "view/cells.h"

namespace beyond {

namespace {

// Rectangles of the sheet (sheet.h), of which the later ones count.
struct Exception {
    uint8_t left, top, width, height, hand;
};
constexpr Exception kExceptions[] = {
    {58, 80, 4, 4, Matter::kCloth}, {68, 81, 6, 1, Matter::kClay}, {74, 90, 6, 3, Hand::kStaves},  // a bed, the jugs on a board, and barrels
    {62, 81, 6, 4, Hand::kShelf}, {68, 83, 6, 2, Hand::kShelf}, {74, 82, 6, 3, Hand::kShelf}, {62, 87, 4, 2, Hand::kShelf},  // dishes, books and bottles
    {75, 86, 3, 4, Hand::kShelf}, {78, 87, 3, 3, Hand::kShelf}, {62, 91, 4, 2, Hand::kShelf}, {70, 91, 2, 2, Hand::kShelf},
    // The furniture of dungeons, the basin of the fairies and the two pedestals have bodies (models.h), and they take their paints from here: every one as it is drawn
    {116, 4, 16, 72, Hand::kClear}, {28, 0, 12, 4, Hand::kClear},
};

// Bands around barrels: the first tile of a barrel on the sheet, and how far below its upper end a band lies at the sides
struct Band {
    uint8_t left, top, row;
};
constexpr Band kBands[] = {{76, 90, 10}, {76, 90, 14}, {78, 90, 10}, {78, 90, 14}};
// So much lower than there is it at each pixel from the left to the right, because one sees them from above.
constexpr int kNoBand = -1, kThick = 2;
constexpr int8_t kHangs[2 * kTile] = {kNoBand, 0, 2, 3, 3, 4, 4, 4, 4, 4, 4, 3, 3, 2, 0, kNoBand};

}  // namespace

uint8_t hand_of(const Sheet& sheet, uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, row = number / Sheet::kColumns;
    constexpr int kThings = 116;  // from this column on there is what stands in the rooms
    uint8_t hand = sheet.matter(tile);
    if (hand == Matter::kRough && column < kThings) hand = Hand::kRocks;
    for (const Exception& exception : kExceptions) {
        if (column >= exception.left && column < exception.left + exception.width && row >= exception.top && row < exception.top + exception.height) hand = exception.hand;
    }
    return hand;
}

uint64_t bands_of(uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, row = number / Sheet::kColumns;
    uint64_t bands = 0;
    for (const Band& band : kBands) {
        const int across = (column - band.left) * kTile, down = (row - band.top) * kTile;
        if (across < 0 || across >= 2 * kTile || down < 0 || down > band.row + kTile) continue;
        for (int x = 0; x < kTile; x++) {
            const int hangs = kHangs[across + x], first = band.row + hangs - down;
            for (int y = std::max(first, 0); hangs != kNoBand && y < std::min(first + kThick, kTile); y++) bands |= uint64_t{1} << (y * kTile + x);
        }
    }
    return bands;
}

}  // namespace beyond
