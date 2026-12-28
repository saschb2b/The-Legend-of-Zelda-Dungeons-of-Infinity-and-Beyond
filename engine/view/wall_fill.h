// Between a wall that is as high as two floors and the one that rises beside it the solid stone of the room goes on level with their crown, as the game draws it. As low as
// behind the walls in the south (wall_mass.h) it would lie at the bottom of a shaft. It begins where the wall beside it does, so it hides no more of the room than that.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/upper_storey.h"
#include "view/walls.h"

namespace beyond {

class WallFill {
public:
    // A stretch from one such wall to the other, as long as these go on in one line
    struct Place {
        int first_row = 0, last_row = 0, first = 0, last = 0;  // its tiles: the rows, and the columns
        double left = 0, top = 0, right = 0, bottom = 0;
        bool begins = false;  // None of it lies north of this,
        bool ends = false;    // and in the south one looks at its end: there is neither more of it nor a wall.
        bool meets_left = false, meets_right = false;  // the top of a wall of the room. On another side the storey stands on it (StoreyMason::foot).
    };
    WallFill(const Walls& walls, const std::vector<UpperStorey::Run>& runs);

    const std::vector<Place>& places() const { return places_; }
    const Place* at(int column, int row) const;  // the one with this tile, or null
    // Whether it goes on where a wall ends that has its last row there, between these columns
    bool goes_on(int first, int last, int row) const;
    // Slabs in courses from wall to wall, and a light edge like that of the crown where it begins. It comes after the walls, whose ends lie under it.
    void lay(const StoreySite& site, std::vector<Corner>& to) const;

    static constexpr double kWidest = 48;  // Nothing wider is a gap between two walls.
    static constexpr double kBefore = Walls::kCut;  // The wall that ends at it is cut back so far from where it begins.

private:
    std::vector<Place> places_;
};

}  // namespace beyond
