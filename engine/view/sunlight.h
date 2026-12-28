// The light that falls into a room through its windows (windows.h), in numbers for the shaders (window_shaders.h) and for whoever stands in it.
// It has one way in the whole room, so a place is lit if the line back to the sun goes through the glass of a window. That holds for floors, walls
// and furniture alike, and so the light climbs over a table instead of going through it.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include "draw/graphics.h"
#include "view/windows.h"

namespace beyond {

struct Sunlight {
    static constexpr int kMost = 6, kWalls = 4, kRows = 16;  // that the shaders have room for
    struct Pane {
        float x = 0, y = 0;          // where the light of its middle meets the level of the upper floor,
        float z = 0;                 // how high above that its middle is, and what every pixel down the window adds to that
        float rise = 0;
        float turn[4] = {};          // from a way over the floor to one across the window (the first two) and one down it
        float daylight = 1;          // how much of the light still gets through under the lake
        RoomWindow window;           // a copy, because the room may have been built anew before somebody asks for it
    };
    RoomWindow::Style style = RoomWindow::kNone;
    Pane panes[kMost];
    int count = 0;
    LightWall walls[kWalls];         // what is in its way: behind that there is no pattern
    int standing = 0;
    float across = 0, down = 0;      // so far it falls to the right and down for every pixel of height
    // The light of a lamp that stands close behind the middle of each window is not parallel. The numbers above are those of the line through that middle. What they say
    // of any other place is too large by 1 + near x how far the light has fallen there. So `near` is 1 / how far the lamp is above the middle, and 0 for the sky.
    float near = 0;
    // The light that comes from no side: most of it in the middle of the room, and there it is so `pool`, from 0 to 1.
    float x = 0, y = 0, wide = 0, tall = 0, pool = 1;  // half of its size. 0: everywhere the same

    // Equal bays form one row. Follow the ray back to the wall, then repeat its pattern at this pitch.
    struct Row {
        WallFrame::Side side;
        float wall, first, pitch;
        int count;
    };
    std::vector<Row> rows;
    float fish = 0, shadow = 0;
    WallFrame::Side side = WallFrame::kNorth;
    bool has_sun() const { return count > 0; }
    // How it falls on something that stands there, so wide to both sides and from this height on so tall: the shadow of that lies so far to the right and down for every pixel of
    // height.
    struct Way {
        float across = 0, down = 0;
        bool is_there = false;   // false if none of it gets there
    };
    Way way_to(float at_x, float at_y, float at_z, float half, float high) const;
    // How much light there is at a place, from 0 to 1. Bars and lead count little there.
    float through(float at_x, float at_y, float at_z) const;
    float broad(float at_x, float at_y) const;
};

// Of those windows that the sun stands behind the nearest ones to a place, which is the middle of the picture.
Sunlight sunlight_of(const RoomWindows& windows, const Rectangle& room, float pool, float x, float y);
// The other light of a room whose storey has openings: that of the windows which the game has drawn below those (RoomWindows::below).
Sunlight sunlight_below(const RoomWindows& windows, float x, float y);

}  // namespace beyond
