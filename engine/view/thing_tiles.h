// Which tiles of a picture belong to the same thing: a table, a shelf, a fence. Things that look the same get the same skin (skins.h) and the same
// tones (own_tones.h) wherever they stand, so for both of them chance begins at the first tile of a thing and not at the corner of the room.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace beyond {

class ThingTiles {
public:
    static constexpr int kNone = -1;

    // Nothing lies there yet. So many tiles are in a row.
    void clear(int columns, int rows);
    // The one that is seen there
    void put(int column, int row, uint32_t tile) { tiles_[place(column, row)] = tile; }
    // A thing goes on where the next tile of the sheet follows, or the same one again.
    void find();

    // The place of the first tile of the thing there, row by row, or kNone.
    int first(int column, int row) const { return firsts_[place(column, row)]; }
    int columns() const { return columns_; }
    uint32_t tile(int place) const { return tiles_[static_cast<size_t>(place)]; }

private:
    size_t place(int column, int row) const { return static_cast<size_t>(row * columns_ + column); }

    int columns_ = 0;
    std::vector<uint32_t> tiles_;
    std::vector<int> firsts_, open_;  // the places that are still to be looked at
};

}  // namespace beyond
