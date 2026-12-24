// The skin of a room as the graphics processor has it: some hundred cells on each texture and where they lie in the room, and the small pictures
// that change what the game has drawn there.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/atlas.h"
#include "view/room_picture.h"
#include "view/skin_store.h"

namespace beyond {

class SkinPages {
public:
    static constexpr int kParts = RoomPicture::kParts;
    static constexpr int kNothing = -1;           // instead of the number of a cell

    // Small pictures as large as a tile that lie over some tiles of a map
    struct Cover {
        int map = 0, column = 0, row = 0, number = 0;
    };
    struct Covers {
        static constexpr size_t kPixels = kTile * kTile;
        std::vector<Cover> places;
        std::vector<uint32_t> pictures;           // the pixels of one after the other
    };
    // What one of the pictures of a room showed when it was read
    struct Reading {
        uint64_t sum = 0;                         // of its tiles. 0: nothing is known
        std::vector<int> cells;                   // the number of each in the store, row by row
        Covers colours, tones;
    };

    // Makes it, one step after the other. False when it was the last one. `takes` says how long the next one takes, see skins.cpp.
    bool make(Graphics& graphics, const RoomModel& room, const Reading (&readings)[kParts], const SkinStore& store);
    float takes(const RoomModel& room, const SkinStore& store) const;
    void remove(Graphics& graphics);
    size_t bytes() const { return bytes_; }       // of its textures

    bool has(int part) const;
    void draw(Graphics& graphics, int part) const;
    void draw_over(Graphics& graphics, Atlas::Place place, int map) const;

private:
    struct Overlay {
        int texture = 0;
        int blocks[Atlas::kPlaces][RoomTiles::kMaps] = {};
    };
    struct Page {
        int texture = 0;
        int blocks[kParts] = {};
    };
    void sort_cells(const Reading (&readings)[kParts], const SkinStore& store);
    void add_page(Graphics& graphics, const RoomModel& room, const Reading (&readings)[kParts], const SkinStore& store);
    void fill(Graphics& graphics, const RoomModel& room, const Reading (&readings)[kParts], Covers Reading::*which, Overlay& to);
    static void remove(Graphics& graphics, Overlay& overlay);

    std::vector<Page> pages_;
    Overlay colours_, tones_;
    size_t bytes_ = 0;
    // While it is made
    enum Step { kSort, kPages, kColours, kOwnTones, kSteps };
    int step_ = kSort;
    std::vector<int> used_, places_;              // the cells of the room, each of them once, and where every cell of the store lies among those
};

}  // namespace beyond
