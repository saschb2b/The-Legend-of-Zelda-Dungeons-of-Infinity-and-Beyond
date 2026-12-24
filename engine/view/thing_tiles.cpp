#include "view/thing_tiles.h"

#include "draw/tiles.h"
#include "view/sheet.h"

namespace beyond {

namespace {

// Whether `other` lies to the right of `one` or below it, and goes on with its drawing.
bool goes_on(uint32_t one, uint32_t other, bool is_below) {
    const int first = static_cast<int>(one & kTileNumber), second = static_cast<int>(other & kTileNumber);
    if (first == second) return true;
    // The one that lies on the sheet where this step leads in the room. A tile that is turned has there above what is right of it here.
    const auto next = [&](uint32_t tile, int step) {
        int across = is_below ? 0 : step, down = is_below ? step : 0;
        if (tile & kTileTurned) {
            const int turned = -across;
            across = down;
            down = turned;
        }
        if (tile & kTileMirrored) across = -across;
        if (tile & kTileFlipped) down = -down;
        return static_cast<int>(tile & kTileNumber) + down * Sheet::kColumns + across;
    };
    return next(one, 1) == second || next(other, -1) == first;
}

}  // namespace

void ThingTiles::clear(int columns, int rows) {
    columns_ = columns;
    tiles_.assign(static_cast<size_t>(columns * rows), 0);
    firsts_.assign(tiles_.size(), kNone);
}

void ThingTiles::find() {
    const int all = static_cast<int>(tiles_.size());
    for (int begin = 0; begin < all; begin++) {
        if (!tile(begin) || firsts_[static_cast<size_t>(begin)] != kNone) continue;
        firsts_[static_cast<size_t>(begin)] = begin;
        open_.assign(1, begin);
        while (!open_.empty()) {
            const int here = open_.back(), column = here % columns_;
            open_.pop_back();
            const auto look = [&](int there, bool is_inside, bool is_below) {
                if (!is_inside || !tile(there) || firsts_[static_cast<size_t>(there)] != kNone) return;
                if (!(there > here ? goes_on(tile(here), tile(there), is_below) : goes_on(tile(there), tile(here), is_below))) return;
                firsts_[static_cast<size_t>(there)] = begin;
                open_.push_back(there);
            };
            look(here + 1, column + 1 < columns_, false);
            look(here - 1, column > 0, false);
            look(here + columns_, here + columns_ < all, true);
            look(here - columns_, here >= columns_, true);
        }
    }
}

}  // namespace beyond
