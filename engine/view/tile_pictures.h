// The drawings of all tiles, where the processor can read them. The graphics processor has them anyway, so they are read back from there
// once.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/png.h"
#include "draw/graphics.h"
#include "draw/tiles.h"
#include "view/cells.h"

namespace beyond {

class TilePictures {
public:
    void read(Graphics& graphics, const TileSet& set);  // waits for the graphics processor
    void read(const Pixels& sheet, int columns);        // from a picture of all tiles in their order, for tests
    bool empty() const { return pixels_.empty(); }

    // Lays a tile over a picture with a row of pixels every `stride`. Red is in the lowest byte. A pixel that is not there hides nothing. `hands`
    // gets the hand of every pixel that it shows, if it has one (skin_hands.h), and `maps` which map it comes from.
    void lay(uint32_t tile, uint8_t hand, uint8_t map, uint32_t* to, uint8_t* hands, uint8_t* maps, size_t stride) const;
    bool has(uint32_t tile, int x, int y) const;  // whether it hides what lies below this pixel of it
    uint32_t pixel(uint32_t tile, int x, int y) const;  // also one that hides less than half of that, which is not there for all others. 0: nothing
    bool moves(uint32_t tile) const { return moving_[tile & kTileNumber]; }

private:
#if defined(__3DS__)
    // Reuse the game's resident sheet. A second whole sheet and a readback surface would cost eight MiB.
    Graphics* graphics_ = nullptr;
    int texture_ = 0, columns_ = 1;
    mutable std::vector<uint32_t> cached_;
#endif
    const uint32_t* picture_of(uint32_t number) const;
    mutable std::vector<uint32_t> pixels_;  // of one picture after the other
    std::vector<uint32_t> order_;   // the picture of every tile, the first one of those that move
    std::vector<bool> moving_;
};

}  // namespace beyond
