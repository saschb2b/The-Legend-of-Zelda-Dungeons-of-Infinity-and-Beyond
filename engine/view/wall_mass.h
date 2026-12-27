// The solid stone that a room is cut out of. South of its low walls their top goes on as it is, and so it does beside the room where its floor ends further in than
// that between the walls which rise: large slabs in courses, dark and calm. After two or three of them they are lost in the dark.
//
// All of it lies as low as those walls and is drawn before any wall. Today's far view has nothing to do there. A floor may have something else in the same places
// (Hall::surround): they come from here, and so does the dark over them.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <utility>
#include <vector>

#include "draw/graphics.h"
#include "view/floor_edges.h"
#include "view/upper_storey.h"
#include "view/walls.h"

namespace beyond {

// The stone of the wall itself. For the line of a floor (hall.h)
void lay_slabs(const StoreySite& site, std::vector<Corner>& to);
// And the stones inside a wall that ends on it, whatever a floor has there. They come after the walls: from some places one looks at the outer side of such a wall from
// behind, and there these stones are before it.
void close_walls(const StoreySite& site, std::vector<Corner>& to);
// The same stones on the outer sides of walls that stand in it: on the way to another room one looks at them. These come before the walls, like the slabs.
void back_walls(const StoreySite& site, std::vector<Corner>& to);
// The pale ledge of that wall, which goes down along its end to the one of the low wall there. It is as broad as both, so one line runs around the whole room. This
// comes after the walls.
void edge_walls(const StoreySite& site, std::vector<Corner>& to);

class WallMass {
public:
    explicit WallMass(const Walls& walls) : walls_(walls), edges_(walls) {}
    double top() const { return walls_.base() + Walls::kLowRise; }
    double front() const { return y_of(edges_.ends + 1); }                // of the low wall in the south,
    double south() const { return y_of(edges_.last + 1) - Walls::kCut; }  // and its outer edge

    static constexpr double kFades = 26;  // so far from there nothing is left of it
    // Every tile of it that somebody can see: only between the walls that rise at both sides, not behind any in the north, and not where it is lost in the dark. The
    // model ends a little before its last tiles do, and these reach up to there.
    struct Place {
        double left, top, right, bottom;
        double light[4];  // from 0 to 1: at both corners in the north, from the left to the right, and at those in the south
        bool meets_left = false, meets_top = false, meets_right = false, meets_bottom = false;  // something that is built
        // It lies so far under those beside it. They do not share all of their corners with it, and otherwise single pixels between them would be black.
        double under_left = 0, under_top = 0, under_right = 0, under_bottom = 0;
    };
    // Where the walls that rise in the west and in the east go down onto it at that height of the room (StoreyMason::foot). Far away if there is none
    static std::pair<double, double> between(const std::vector<UpperStorey::Run>& runs, double y);
    // The same, but without a wall that an eye over the room sees from behind, `always` or from some places: it looks over that onto the stone beyond it.
    std::pair<double, double> seen_between(const std::vector<UpperStorey::Run>& runs, double y, bool always) const;
    // So much light is left between the room and the walls that rise beside it, as far south as the room goes.
    std::vector<Place> places(const std::vector<UpperStorey::Run>& runs, double beside = 0.18) const;
    // The last thing of a mass: what lies there disappears under it, in the light of lamps as well.
    void lose_in_the_dark(const std::vector<Place>& places, std::vector<Corner>& to) const;

    // Where a high wall ends on that stone one looks at it from the south. From the west to the east, at its foot. A side at which there is a floor leans back.
    struct End {
        double left, right, at;
        bool leans_left, leans_right;
    };
    std::vector<End> ends() const;
    // The outer side of a high wall beside those slabs: where it stands, and from the north to the south. If a floor follows there, that wall leans back. All others look into the
    // dark, as between two halls, and are the walls' own (WallFaces::add_sides).
    struct Back {
        int column, first, last;  // the tiles of that wall
        double at, from, to, high;
        bool east, leans;
    };
    std::vector<Back> backs(const std::vector<UpperStorey::Run>& runs) const;

    static bool is_built(const Walls& walls, int column, int row);  // by the game: a floor, or a wall of any height
    // What lies right behind a low wall in the south comes after the walls, but nothing beside one that goes on to the south: the top of that lies over it.
    static bool comes_last(const Walls& walls, int column, int row);

private:
    // Nobody sees what lies north of a wall that rises in the north.
    static bool is_behind(const std::vector<UpperStorey::Run>& runs, double x, double y);
    double x_of(int column) const { return walls_.x() + column * kTile; }
    double y_of(int row) const { return walls_.y() + row * kTile; }
    static constexpr int kWide = 5;  // tiles that it goes on beside the model

    const Walls& walls_;
    const FloorEdges edges_;
};

}  // namespace beyond
