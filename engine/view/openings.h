// Openings in what rises over the walls of a room (upper_storey.h), each floor's in one line of numbers: how large it is, its edge and its bars, where the light
// behind it stands and what that is like, and what one sees in there. All else comes from these: the light on the floor, on things and on walls (sunlight.h), its
// sheet in the air (shafts.h), the edge it gives to whoever stands in it, and the opening itself (tall_windows.h).
//
// The light of the sky falls the same way everywhere. So an opening from `low` to `high` over the floor lies from s x low to s x high before its wall, and a low
// one high up only makes a small patch far away. A lamp that stands close behind its bars makes a large one of it, as a grating in the street does at night: every
// line of its light begins at that lamp, and its picture grows with the distance.
//
// Plain data, so it can be tested by itself.
#pragma once

#include "view/window_light.h"
#include "view/windows.h"

namespace beyond {

struct Opening {
    RoomWindow::Shape shape;      // It stands over the edge of the wall, so its middle lies less than 0 below that
    float round;                  // are its upper corners. With half its width it ends in an arch, and with more in one that has a point
    // What nobody has built is not straight.
    struct Bend {
        float narrows, within;    // At its foot it is so much narrower on both sides, and so far over that it is as wide as it gets.
        float sways;              // So far its middle goes to the left and to the right on its way up
    } bend;
    struct Bars {
        float apart, half;        // from one to the next, and half as thick as they are. 0: there are none
    };
    Bars upright, level;          // the first beside its middle or in it, the others from its foot on
    bool has_middle;              // one of the upright ones is in its middle
    // The middle of the light behind it: so far behind the opening and so far above its middle. That of the sky comes from there, but from much further away, and not
    // straight out of the wall: for every pixel away from that it goes `aside` ones to the right, or to the south.
    struct Source {
        float behind, above;
        bool is_near;
        float aside = 0;
    } source;
    bool in_north, in_west, in_east;  // the walls that it may be in. Only where there is no place in the first it is in the next
    float apart;                  // so many tiles there are from one to the next
    WindowLight light;            // `hue` and `strong` are those of the light on the floor, whatever the mood of the floor is
    Colour low, high;             // what one sees through it, at its foot and at its top, also where a storey has built it: water mirrors that (Look::put_sunlight),
    Colour stone;                 // and what its sides are made of
    // Some of its small panes let through another colour: how many of them, and that beside the others' one
    struct Panes {
        float others;
        Colour colour;
    } panes;
    Colour through_panes() const { return Colour{1, 1, 1} * (1 - panes.others) + panes.colour * panes.others; }
    bool snows;                   // Flakes come in with it
    bool haunted;                 // While it flashes far away, somebody stands behind one of them (watcher.h)
    float carried;                // how strong the light of whoever goes by behind it is in the room (rounds.h). 0: nobody does
    float in_air = 1.6f;          // how soft its bars are in the air (shafts.h). With less than half of what is between two of them each gap has a sheet of its own
    bool by_storey = false;       // The storey builds it, with its bars and what is behind them. Then only its light comes from here
    float leaves = 0;             // So much of its light the tree beside it takes, whose boughs hang into that and whose crown ends it (leaf_shade.h)
    float strays = 0;             // What nobody has built is not in the middle of its wall: it is so much of the way to one of its ends. Which one falls by lot
    bool between = false;         // It lies between two pilasters and never over one: what carries the storey stands on those
    float at_floor = 0.25f;       // So much of its light in the air is left right over the floor (shafts.h). More would make the patch pale that it ends in
    float below = 1;              // So much further than elsewhere falls the light of the windows that the game has drawn below them, if it still gets to a floor there

    // How far its light falls away from its wall for every pixel of height, seen from its middle, and how fast its picture grows on that way (Sunlight::near)
    float steep() const { return source.behind / source.above; }
    float near() const { return source.is_near ? 1 / source.above : 0; }
    float arch() const;  // how tall its round part is
    // How far outside of it a place is, across from its middle and down. Below 0: inside. The same as in window_shaders.h
    float outside_of(float across, float down) const;
};
// Its line, or nullptr for a window that has none.
const Opening* opening_of(RoomWindow::Style style);
const Opening* opening_through(const RoomWindows& windows);  // that of a room into which light falls through some

}  // namespace beyond
