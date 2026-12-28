// The castle's outer wall in the forest: the one that a bomb opens. The game's tiles say where it runs, and everything else is built here:
// a face that stands back behind its plinth, a coping, battlements, buttresses, a round tower at its corner, and water that runs down
// between the stones (rampart_stones.h). The place that a bomb opens is there twice: with a crack, and in a group of its own with a hole.
//
// Its foot stays where the game has it, so nobody walks into it. It is higher than in the game's picture, which hides nothing: behind it
// lies only the moat.
#pragma once

#include <vector>

#include "view/prop_builder.h"
#include "view/rampart_stones.h"

namespace beyond {

class Rampart {
public:
    // `runs` says whether water runs down.
    Rampart(PropBuilder& builder, Props& props, bool runs);

    static bool is_there(const Props& props);
    void build();

    // A stretch of the same wall beyond the room, which only the title shows (valley.h): the solid tiles from `first` to `end` of a frame of so
    // many columns, whose western edge is at `left`, and all of it so high over the floor. It goes on past the frame's edges. At its other
    // end stands a tower, if it has one. `mirror` is the line in which it is turned around, or 0.
    struct Annex {
        double left = 0, line = 0;  // where the wall's front is
        int columns = 0, first = 0, end = 0;
        double z = 0, mirror = 0;
        bool has_tower = true;
    };
    static void add_annex(PropBuilder& builder, Props& props, const Annex& annex);

private:
    Rampart(PropBuilder& builder, Props& frame, const Annex& annex, int top, double eye);  // solid from that row on
    void find_runs();
    Corner placed(Corner corner) const;

    // A stretch of the foot of a wall, in tiles. Behind it the wall is solid.
    struct Run {
        int first = 0, end = 0;               // along it, from the north or the west
        int line = 0;                         // the tile that comes after the wall
        bool closed_first = false, closed_end = false;  // another wall comes out of it there. Otherwise it ends at a corner
        bool open_first = false, open_end = false;      // or goes on past the room
        bool into_tower = false;              // it ends in a tower that an eye behind the player sees from all sides
    };
    // One edge of a strip of the wall: how far it stands out over the line of its foot, how high it is, and the row of its picture.
    struct Rib {
        double out, high;
        int row;
        double light;
    };
    struct Strip {
        Rib from, to;
        double up;  // of the way it faces, from 0 for upright to 1
    };
    // A place along the wall.
    struct Place {
        double x, y;             // that is so far out
        double across, down;     // the way the wall faces there
        double column;           // of its picture
    };
    // What a face shows: a part of the picture and how much of the light from above it gets.
    struct Point {
        double x, y, z, column, row, light;
    };

    static std::vector<Strip> strips_of(int courses);
    static double height_of(int courses);
    bool is_wall(int column, int row) const;
    std::vector<Run> runs_of(bool east) const;
    static double along(const Run& run, double at, double out);

    Props::Group group() const { return is_breach_ ? Props::kBreach : is_annex_ ? Props::kReachingUp : Props::kOnUpper; }  // the first one throws no shadow, and no water shows it
    void add(const Area& part, const Point (&at)[4], double across, double down, double up, int flags = 0);
    void add_dark(double x0, double x1, double y, double low, double high, double dark);
    template <typename Find>
    void add_strips(const Area& part, const std::vector<Strip>& strips, int pieces, Find&& find);
    void add_wall(const Run& run, bool east);
    void add_way();
    void add_buttresses(const Run& run);
    void add_threads(const Run& run);
    void add_merlons(const Run& run);
    // Something square: the middle of its outer edge, the way that looks, and how large it is.
    struct Block {
        double x, y, z, across, down, wide, deep, high;
    };
    void add_block(const Block& block);
    void add_merlon(double x, double y, double z, double across, double down, double wide, double deep);
    void add_breach(const Run& run);
    void note_copings(const Run& run);
    void note_walls();
    void add_tower(double x, double y);
    void add_shade(const Run& run, bool east);
    void add_foot(double x, double y, double wide, double deep, int dark, bool round);
    bool is_seen(double x, double across, double down, double up = 0) const;
    // For an annex, whose foot goes up and down with the ground: how high that is over the foot of the room's wall, and what is left above it of
    // the way down from one point to another.
    double ground_at(double x, double y) const;
    Point above_ground(const Point& from, const Point& to) const;

    PropBuilder& builder_;
    Props& props_;
    const bool runs_;
    std::vector<char> solid_;  // a tile for each of the ground
    std::vector<Run> souths_, easts_;
    int row_ = 0;              // everything belongs to that one: whatever else is there stands before the wall
    int foot_ = 0;             // where the present part really stands
    int count_ = 0;
    double z_ = 0, mirror_ = 0;  // as in Annex
    bool is_annex_ = false, has_tower_ = true, is_breach_ = false;
    double eye_ = 0;           // the column from which the wall is seen
};

}  // namespace beyond
