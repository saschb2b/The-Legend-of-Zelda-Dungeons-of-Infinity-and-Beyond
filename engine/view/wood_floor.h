// The ground of the wood that the ancient ruins have sunk into: moss and earth all around a room, as high as the crown of its walls. In the south, where one
// looks over a low wall, there is a hollow behind that. It takes the place of the solid stone around a hall (wall_mass.h), and it lies over the ways that lead out:
// the tops of those at the sides would stand in it like slabs, and one that goes on behind a door in the north would be a hole.
//
// Around a dark room it is black. So one around a room with light in it never is: it goes on until the picture ends, and with every step from the walls more green
// haze lies over it, darker and calmer than the room. What stands in that haze is in ruins_wood.cpp.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

class Walls;

// Where the game has built something, tile by tile
struct RoomPlan {
    enum Tile : uint8_t {
        kNothing,
        kLow,    // a wall that one looks over
        kBuilt,  // a floor, or any other wall
        kWay,    // the top over a way out at a side, as high as the walls
        kBehind, // the one that goes on behind a door in the north, and is lower than these
    };
    int width = 0, height = 0;
    double x = 0, y = 0;
    std::vector<uint8_t> tiles;

    Tile tile(int column, int row) const { return column < 0 || row < 0 || column >= width || row >= height ? kNothing : static_cast<Tile>(tiles[static_cast<size_t>(row * width + column)]); }
    Tile tile_at(double at_x, double at_y) const;
    bool is_ground(int column, int row) const { return tile(column, row) == kNothing || tile(column, row) == kWay || tile(column, row) == kBehind; }
    // Whether one would see such a way there, or its walls, if there were no ground. Beyond the room at its sides there is nothing to see (Scene::drape).
    bool is_over_way(int column, int row) const;
    bool is_at_end(int column, int row) const;  // right behind the end of a high wall in the south, whose model would stand out of the ground there
    // The ground there is drawn after the walls, and so is all that lies right behind a low one (WallMass::comes_last).
    bool comes_last(int column, int row) const;
    // That, and the ground over the ways, hides what else lies on it before that. Whether some of it is there,
    bool has_last(double left, double top, double right, double bottom) const;
    double last_before(double left, double right, double y) const;  // and where the last of it ends north of a place. Far away if there is none
    double south_of(double x) const;  // where the last wall of that column ends, or below everything if there is none
    static RoomPlan of(const Walls& walls);
};

class WoodFloor {
public:
    static constexpr double kGoesOn = 200;  // so far beyond the plan, further than any window looks

    // `crown` is how high the walls end, and `low` the one in the south.
    WoodFloor(const RoomPlan& plan, double crown, double low);
    // All around the room, in bands of so many rows from the north to the south: a large one is too much for one picture (StoreyBuilder::kTakes).
    static constexpr int kBand = 16, kAll = -1;
    int bands() const { return (plan_.height + kBand - 1) / kBand; }
    void add_to(bool fine, std::vector<Corner>& corners, int band = kAll) const;
    void add_over_ways(bool fine, std::vector<Corner>& corners) const;  // Once more over those ways, which are drawn after that,
    void add_at_ends(bool fine, std::vector<Corner>& corners) const;    // and around the ends of walls, which are as well

    const RoomPlan& plan() const { return plan_; }
    double crown() const { return crown_; }
    double high_at(double x, double y) const { return at(high_, x, y); }
    double way_out(double x, double y) const;  // from the walls
    static double light_of(double way);        // on what is so far from them,
    static double haze_of(double way);         // and how much haze lies over that
    double light_at(double x, double y) const { return light_of(way_out(x, y)); }
    double haze_at(double x, double y) const { return haze_of(way_out(x, y)); }
    static double moss_at(double x, double y);  // from 0 for bare earth to 1. Half of it is the edge of a patch

private:
    // A piece of it: so many tiles wide and long, 1, 2 or 4
    struct Face {
        int column, row, wide;
    };
    size_t index(int column, int row) const { return static_cast<size_t>(row * columns_ + column); }
    std::vector<float> measure_way() const;     // from every place where four tiles meet to the nearest wall
    std::vector<float> measure_hollow() const;  // and how far that is south of a low one
    double at(const std::vector<float>& all, double x, double y) const;
    double least_way(const Face& face) const;
    bool is_flat(const Face& face) const;
    int part_of(int column, int row) const;  // which of the functions above lays it once more
    struct Rows {
        int first, end;
    };
    std::vector<Face> cut(bool fine, const Rows& rows) const;
    void lay(bool fine, int part, Rows rows, std::vector<Corner>& corners) const;  // Part 0: all of it
    void lay_again(bool fine, int part, std::vector<Corner>& corners) const;
    void go_on(bool fine, std::vector<Corner>& corners) const;

    const RoomPlan& plan_;
    const double crown_;
    const int columns_, rows_;  // of those places
    std::vector<float> way_, high_;
};

}  // namespace beyond
