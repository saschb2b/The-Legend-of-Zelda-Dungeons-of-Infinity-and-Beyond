// What the years have left on the floors of a dungeon's room: every stone has its own tone, edges are worn, some are cracked, and along the
// walls lies what this kind of dungeon has brought in: sand, dust, moss, slime, shells, roots.
//
// It is painted once for each room, one pixel for one of the game, and laid over the flat picture of that floor. Nothing of it may look like
// a thing to use or to walk around. So it stays faint, and only what lies right beside a wall covers the floor.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "view/cells.h"
#include "view/paint.h"
#include "view/paving.h"
#include "view/room_cells.h"

namespace beyond {

class WearPainter {
public:
    // `upper` says which floor of the room, and `number` tells rooms apart. The first two are only read here.
    WearPainter(const RoomTiles& tiles, const RoomCells& cells, bool upper, int number);

    bool empty() const { return !kinds_; }  // the room has no such floor
    bool step();                            // paints some rows of tiles. False if nothing was left to do
    Pixels take() { return paint_.take(); }

private:
    static constexpr uint8_t kFar = 4;
    static constexpr int kCoarse = 8, kFine = 3;           // pixels between the numbers for soft()
    // One tile of the floor.
    struct Ground {
        const Stones* stones = nullptr;                    // nullptr for sand and for kerbs
        uint32_t colour = 0;
        int8_t kind = -1;                                  // of dungeon. -1 for what is no such floor
        uint8_t pattern = 0;                               // its place in the pattern: 1 for the right half, 2 for the lower one
        bool is_kerb = false;                              // the border of a floor along its walls
        bool is_free = false;                              // nothing else lies there
        uint8_t west = kFar, north = kFar, east = kFar, south = kFar;  // so many tiles away stands a wall
    };

    void read(const RoomTiles& tiles, bool upper);
    void find_walls(const RoomCells& cells, bool upper);
    const Ground& ground(int column, int row) const { return grounds_[static_cast<size_t>(row * columns_ + column)]; }
    const Ground* ground_at(int x, int y) const;           // of a pixel, if one may paint there
    double roll(int x, int y, int which) const;
    double soft(int x, int y) const;                       // changes slowly from pixel to pixel, from 0 to 1
    double closeness(const Ground& ground, int x, int y, double reach) const;

    void paint_floor(int column, int row, const Ground& ground);
    void paint_stones(int column, int row, const Ground& ground);
    void paint_drift(int column, int row, const Ground& ground);
    void paint_things(int column, int row, const Ground& ground);
    void paint_crack(int column, int row, const Ground& ground);
    void paint_vein(int column, int row, const Ground& ground);
    void paint_motif(int column, int row, const Ground& ground);
    void paint_root(int column, int row, const Ground& ground, bool glows);
    template <typename Draw>
    void walk(int column, int row, const Ground& ground, int longest, Draw&& draw);

    const int columns_, rows_, number_;
    const double light_;                                   // how bright this floor is drawn
    int kinds_ = 0;                                        // a bit for each kind of dungeon whose floors are here
    int next_ = 0;                                         // the row of tiles that is painted next, and once more for what lies on them
    std::vector<Ground> grounds_;
    std::vector<std::pair<const Paving*, std::unique_ptr<const Stones>>> stones_;
    std::vector<float> coarse_, fine_;
    Paint paint_;
};

}  // namespace beyond
