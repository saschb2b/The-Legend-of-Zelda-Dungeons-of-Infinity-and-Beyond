#include "view/skin_hands.h"

#include "draw/tiles.h"

namespace beyond {

namespace {

// Rectangles of the sheet (sheet.h), of which the later ones count.
struct Exception {
    uint8_t left, top, width, height, hand;
};
constexpr Exception kExceptions[] = {
    {58, 80, 4, 4, Matter::kCloth}, {68, 81, 6, 1, Matter::kClay},  // a bed, and the jugs on a board
    {116, 10, 4, 4, Hand::kStaves}, {124, 10, 4, 4, Hand::kStaves}, {74, 90, 6, 3, Hand::kStaves},  // a table of boards, and barrels
};

}  // namespace

uint8_t hand_of(const Sheet& sheet, uint32_t tile) {
    const int number = static_cast<int>(tile & kTileNumber), column = number % Sheet::kColumns, row = number / Sheet::kColumns;
    uint8_t hand = sheet.matter(tile);
    for (const Exception& exception : kExceptions) {
        if (column >= exception.left && column < exception.left + exception.width && row >= exception.top && row < exception.top + exception.height) hand = exception.hand;
    }
    return hand;
}

}  // namespace beyond
