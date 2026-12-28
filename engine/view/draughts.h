// What goes through the air of a room for a moment: somebody runs past, a blade cuts through it, something blows up, a door falls shut. Whatever hangs or burns
// there asks this one place how hard and in which direction that pushes it now. So a banner swings and the flame beside it ducks at the same moment and for the
// same reason.
//
// When nothing goes by it knows nothing, and asking costs nothing. Outside there is wind, too (wind.h). That is not in here.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/happenings.h"

namespace beyond {

class Draughts {
public:
    // How the air goes: to the right and down in the room. As long as 1 it is what one feels beside whom somebody walks by. One who runs makes up to 1.6 there, a
    // blade 2.2 where it goes through, a door that falls shut 2.4 in front of it, and a bomb 3 beside it and still 1 at the other end of a hall.
    struct Air {
        float across = 0, down = 0;
        float strong() const;
    };

    // Happenings of other kinds are none of its business. Walls keep in all that starts in a room, which is this part of the level.
    void add(const Happening& happening, const Rectangle& room);
    void step(int passed);  // so many steps of the game have gone by since the last time. First of all `add` what has happened in them.
    void clear() { gusts_.clear(); }

    bool is_still() const { return gusts_.empty(); }
    bool reaches(const Rectangle& part) const;  // whether something may be felt in that part of the level now
    Air at(float x, float y) const { return is_still() ? Air{} : sum_at(x, y); }  // at this moment. A blast gets to what is farther away later.

private:
    struct Gust {
        Happening::Kind kind = Happening::kPassing;
        Rectangle room;
        float x = 0, y = 0;
        float across = 0, down = 0;  // its way, as long as 1. A blast has none
        float strong = 1, far = 20;
        float age = 0, life = 10;    // in steps
    };
    Air sum_at(float x, float y) const;
    static Air of(const Gust& gust, float x, float y);

    std::vector<Gust> gusts_;
};

}  // namespace beyond
