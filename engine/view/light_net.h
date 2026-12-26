// What the lit parts of a room give back to each other: a patch of sun its light, a carpet its red, lava its glow. The room is taken as a net of cells as large as
// a tile, or as four of them in a large room, each with the height and the colour of what is there. From every low cell one looks over these heights to all sides,
// and what one sees gives back its colour times the light that it has. So light goes around a corner once, and shade has a side.
//
// The places that get it are an irradiance volume (Greger, Shirley, Hubbard and Greenberg, 1998) with a single layer: one value for what is level, and one for each
// way in which something upright faces. What one sees from where depends on the heights alone and is worked out once, so another lamp takes little.
//
// Plain data in and out, so it can be tested by itself. Everything goes row by row, because no piece of the work may hold up a picture.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "view/cells.h"
#include "view/height_map.h"
#include "view/lamps.h"
#include "view/mood.h"

namespace beyond {

class LightNet {
public:
    // What gets light. Nobody sees what faces the north.
    enum Face { kLevel, kEast, kSouth, kWest, kFaces };
    // What gives it back: the top of a cell, or one of its sides
    enum Side { kTop, kEastern, kSouthern, kWestern, kNorthern, kSides };
    static constexpr int kValues = kFaces * 3;  // for each cell: red, green and blue of each face
    static constexpr float kOver = 8;           // so high over the floor those places lie that get the light of what stands upright
    static constexpr float kHighest = kWallHeight;

    struct Cell {
        float high = kHighest;  // over the upper floor
        bool is_low = false;    // a floor, on which nothing is higher than a step
        bool is_wall = false;   // or it belongs to a wall around the room, or lies outside of that
        Colour paint;           // of what one sees in the flat picture
    };

    // A room of so many tiles begins here. All of the heights have to stay until they are measured.
    LightNet(int across, int down, float x, float y);
    void measure(const RoomHeights& heights, const CellGrid& grid, bool tall, int row);
    void link(int row);  // once all rows are measured
    void find_edges();   // and once more after that

    int columns() const { return columns_; }
    int rows() const { return rows_; }
    int tiles() const { return tiles_; }  // on each side of a cell
    float x() const { return x_; }
    float y() const { return y_; }
    size_t size() const { return cells.size(); }
    size_t at(int column, int row) const { return static_cast<size_t>(row) * static_cast<size_t>(columns_) + static_cast<size_t>(column); }
    bool has(int column, int row) const { return column >= 0 && row >= 0 && column < columns_ && row < rows_; }
    std::vector<Cell> cells;
    // Some of them: columns and rows from the first to before the last
    struct Part {
        int left, top, right, bottom;
    };
    // All that light can come back to, if it falls no further than that around a place.
    Part around(float x, float y, float reach) const;
    Part all() const { return {0, 0, columns_, rows_}; }

    // The light on all sides of some cells, times their colours: `light(place)` says how much of it comes to a place from one light.
    struct Place {
        float x, y, z;
        Side side;
    };
    template <typename Light>
    void shine(std::vector<Colour>& patches, const Part& part, Light&& light) const {
        for (int row = part.top; row < part.bottom; row++) {
            for (int column = part.left; column < part.right; column++) {
                const Cell& cell = cells[at(column, row)];
                const size_t patch = at(column, row) * kSides;
                const float middle_x = x_ + (static_cast<float>(column) + 0.5f) * wide_, middle_y = y_ + (static_cast<float>(row) + 0.5f) * wide_;
                if (cell.high < kHighest) patches[patch] = lit(cell.paint, light(Place{middle_x, middle_y, cell.high, kTop}));
                for (int side = kEastern; side < kSides; side++) {
                    const int beside_x = column + kAcross[side], beside_y = row + kDown[side];
                    if (!has(beside_x, beside_y)) continue;
                    const float low = cells[at(beside_x, beside_y)].high, rise = cell.high - low;
                    if (rise < kLeast) continue;
                    constexpr float kChest = 10;
                    const float before = wide_ / 2 + 1;
                    const Place place{middle_x + before * static_cast<float>(kAcross[side]), middle_y + before * static_cast<float>(kDown[side]),
                                      low + (rise / 2 < kChest ? rise / 2 : kChest), static_cast<Side>(side)};
                    patches[patch + static_cast<size_t>(side)] = lit(wall_at(column, row, side, low), light(place));
                }
            }
        }
    }
    // The same for what has come back to all of them, so that it goes on once more.
    void shine_again(std::vector<Colour>& patches, const Part& part, const std::vector<float>& values) const;
    // Whether nothing that stands there is in the way between two places. Light through a window has come through a wall.
    bool sees(const Place& from, const Place& to, bool through_walls) const;
    // Adds what comes back to the low ones of some cells, `kValues` numbers for each cell of the room.
    void gather(const std::vector<Colour>& patches, const Part& part, std::vector<float>& to) const;
    // Then what stands there gets the mean of what is beside it, so that nothing dark gets into the light at its foot.
    void spread(std::vector<float>& to) const;
    // The mean of what level floors have of it. An abyss is black, so nobody sees what it has.
    Colour mean(const std::vector<float>& of) const;

    size_t bytes() const;

private:
    static constexpr int kWays = 16, kMostSteps = 12;
    static constexpr int kAcross[kSides] = {0, 1, 0, -1, 0}, kDown[kSides] = {0, 0, 1, 0, -1};
    static constexpr float kLeast = 1;  // so high something has to be that has sides
    static Colour lit(const Colour& paint, const Colour& light) { return {paint.red * light.red, paint.green * light.green, paint.blue * light.blue}; }
    Colour wall_at(int column, int row, int side, float foot) const;
    void gather(const std::vector<Colour>& patches, int column, int row, float* values) const;

    // One way over the cells, and which side of what stands there one sees from it
    struct Way {
        float across, down;
        int8_t columns[kMostSteps], rows[kMostSteps];
        uint8_t back;
    };
    // A part of a cell that one sees, and how much of all light it could give: to a face that looks there, and to what is level
    struct Link {
        uint16_t patch;
        uint8_t aside, above;
    };
    // One that stands gets the mean of these.
    struct Edge {
        uint16_t cell;
        uint8_t many;
        uint16_t from[8];
    };

    int tiles_ = 1, columns_ = 0, rows_ = 0;
    float wide_ = kTile, x_ = 0, y_ = 0;  // a cell, in pixels
    Way ways_[kWays];
    std::vector<std::vector<Link>> links_;  // of every row
    std::vector<uint32_t> firsts_;          // where those of a cell begin there
    std::vector<uint8_t> counts_;           // how many there are on each of its ways
    std::vector<Edge> edges_;
};

}  // namespace beyond
