// How a clay pot rocks on its foot when something touches or shakes it: so one sees that it stands there loose, and that it can be taken (docs/DIRECTION.md).
//
// The player brushes past it or runs into it, strikes beside it, something falls hard near it, or somebody lifts the one beside it. Then it tips to the side to which that
// pushes it, back over its foot to the other one, and once more, never more than five degrees, and stands still after half a second. Nobody else does that to it, and
// it does nothing in a room into which he has only just come. The game knows nothing of it, and nothing of it is kept.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/feet.h"
#include "view/happenings.h"
#include "view/things.h"
#include "view/vector.h"

namespace beyond {

class Rocking {
public:
    static constexpr double kMost = 0.0872;             // so far it tips, in radians
    static constexpr int kLasts = 30, kEvery = 60;      // Steps: so long it rocks, and so long after that has begun nothing makes it begin again.
    static constexpr int kSwings = 3;

    // Something that falls there so hard that one feels it in the floor so far around it
    struct Fall {
        double x = 0, y = 0, reach = 0;
        bool low = false;
    };

    void clear() { pots_.clear(), heroes_.clear(), room_ = -1; }
    // So many steps after the last picture, with where the players walk, what has happened and what has fallen since. Every pot that stands there is then turned as it is seen now.
    void step(std::vector<Stand>& stands, const std::vector<Feet>& feet, const std::vector<Happening>& happenings, const std::vector<Fall>& falls, int passed);
    // How hard one of them has come down on its foot since somebody has asked, from 0 to 1, and how high that one rings. 0: nobody hears anything. Of many at once one
    // hears the hardest, and the next one a little later.
    struct Knock {
        double hard = 0, rings = 1;
    };
    Knock heard();

    // So far it is tipped so many steps after something has pushed it, as a part of the furthest, for one that swings so often. Below 0: to the other side
    static double swing(double step, int swings);

private:
    struct Pot {
        int instance = 0;
        Vector middle;            // of the tile on which it stands
        bool low = false, seen = false;
        bool stands = false;      // nobody has it
        Vector way;               // the side to which it tips first,
        double much = 0;          // how far, as a part of the furthest,
        int swings = kSwings;
        double since = kEvery;    // and so many steps ago. Below 0: it begins after so many
        uint32_t touches = 0;     // the players that are at it, a bit for each
    };
    struct Hero {
        double x = 0, y = 0;
        int still = 0;            // so many steps he has not moved
        bool low = false;
    };
    void push(Pot& pot, const Vector& way, double much, int swings, double waits = 0);
    void touch(const std::vector<Feet>& feet, int passed);

    std::vector<Pot> pots_;
    std::vector<Hero> heroes_;
    int room_ = -1, here_ = 0;    // the room of the first player, and so many steps he is in there
    Knock heard_;
    int quiet_ = 0;               // so many steps nobody has heard one
};

}  // namespace beyond
