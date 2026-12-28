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
#include "view/modeller.h"
#include "view/upper_storey.h"
#include "view/walls.h"

namespace beyond {

// The stone of the wall itself, one band after the other. For the line of a floor (hall.h)
bool lay_slabs(const StoreySite& site, int part, std::vector<Corner>& to);
// `fades`: so far from the room nothing is left of it, otherwise WallMass::kFades
bool lay_slabs(const StoreySite& site, int part, double fades, std::vector<Corner>& to);
// And the stones inside a wall that ends on it, whatever a floor has there. Far below its crown they are lost in the dark. They come after the walls: from some places
// one looks at the outer side of such a wall from behind, and there these stones are before it. With them comes what lies between two high walls (wall_fill.h).
void close_walls(const StoreySite& site, std::vector<Corner>& to);
// The same stones on the outer sides of walls that stand in it: on the way to another room one looks at them. These come before the walls, like the slabs.
void back_walls(const StoreySite& site, std::vector<Corner>& to);
// The ledge of that wall, which goes down along its end to the one of the low wall there. It is as broad as both and of the same stone, so one line runs around the
// whole room. A rough wall has none: there each of its courses ends in one more stone. This comes after the walls.
void edge_walls(const StoreySite& site, std::vector<Corner>& to);
void edge_with_beams(const StoreySite& site, const Modeller::Paint& beam, std::vector<Corner>& to);  // the same where that is no ledge of stone. Rough stones stay as they are

class WallMass {
public:
    explicit WallMass(const Walls& walls) : walls_(walls), edges_(walls) {}
    double top() const { return walls_.base() + Walls::kLowRise; }
    double front() const { return y_of(edges_.ends + 1); }                // of the low wall in the south,
    double south() const { return y_of(edges_.last + 1) - Walls::kCut; }  // and its outer edge

    static constexpr double kFades = 26;     // So far from there nothing is left of it.
    static constexpr double kBeside = 0.18;  // But between the room and the walls that rise beside it so much light is, as far south as the room goes.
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
    // A large room has hundreds of them, too many for one picture. So whoever lays something there does it in bands of so many rows, from the north to the south.
    static constexpr int kBand = 12, kAll = -1;
    std::vector<Place> places(const std::vector<UpperStorey::Run>& runs, double beside = kBeside, int band = kAll, double fades = kFades) const;
    int bands(double fades = kFades) const { return (rows(fades) + kBand - 1) / kBand; }
    // The last thing of a mass, or of each of its bands: what lies there disappears under it, in the light of lamps as well.
    void lose_in_the_dark(const std::vector<Place>& places, std::vector<Corner>& to) const;

    // Where a high wall ends on that stone one looks at it from the south. From the west to the east, at its foot. A side at which there is a floor leans back.
    struct End {
        double left, right, at;
        bool leans_left, leans_right;
        int row, first, last;  // its tiles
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

    // How much light is left on a wall over such stone, so high up. Far below its crown it is lost in the dark
    static double light_down(const Walls& walls, double z);

    static bool is_built(const Walls& walls, int column, int row);  // by the game: a floor, or a wall of any height
    // What lies right behind a low wall in the south comes after the walls, but nothing beside one that goes on to the south: the top of that lies over it.
    static bool comes_last(const Walls& walls, int column, int row);
    // From where to where in a tile, in pixels from its left edge: all of it, or nothing. Where a tile lies between a low wall that goes on like that and a high one that
    // ends there, it is the part at the foot of the high one. Its lowest stones lean out over that place, and would show through the slab.
    static std::pair<double, double> last_part(const Walls& walls, int column, int row);
    // Whether one looks down onto it as into a shaft beside high walls, because they are those of a lower floor. No light gets there.
    static bool lies_deep(const Walls& walls);

private:
    int rows(double fades) const { return edges_.last + static_cast<int>(fades) / kTile + 3; }  // in which something of it can be
    // Nobody sees what lies north of a wall that rises in the north.
    static bool is_behind(const std::vector<UpperStorey::Run>& runs, double x, double y);
    double x_of(int column) const { return walls_.x() + column * kTile; }
    double y_of(int row) const { return walls_.y() + row * kTile; }
    static constexpr int kWide = 5;  // tiles that it goes on beside the model

    const Walls& walls_;
    const FloorEdges edges_;
};

}  // namespace beyond
