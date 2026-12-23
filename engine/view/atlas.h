// The flat pictures of a room's floors, side by side on one canvas. The game draws its layers into them one after another without
// ever leaving the canvas, and the scene is made of them afterwards.
//
// Each of them shows the same part of the room: what the game's camera sees and a margin around it, because the tilted camera sees
// more and because what stands beside the picture throws its shadow into it.
#pragma once

#include "draw/graphics.h"

namespace beyond {

struct Atlas {
    // The floors from the bottom to the top, and the tiles of all scenery, which are drawn apart: those on both floors and those
    // over the player.
    enum Place { kFloorBelow, kFloorAbove, kHigher, kRoof, kScenery, kOverhead, kPlaces };

    static constexpr int kWidth = 336, kHeight = 304;  // of each one, in pixels of the game
    static constexpr int kLeft = 48, kTop = 56;        // margins
    static constexpr int kColumns = 3, kRows = 2;

    float x = 0, y = 0;  // the upper left corner of that part of the room
    int density = 1;     // pixels of the canvas in a row for each one of the game

    void look_at(double camera_x, double camera_y);
    int width() const { return kColumns * kWidth * density; }
    int height() const { return kRows * kHeight * density; }

    // Draw into one of the pictures from now on, in the coordinates of the room. The canvas is set as target.
    void use(Graphics& graphics, Place place) const { graphics.set_view(x, y, kWidth, kHeight, area(place)); }
    Area area(Place place) const {
        const int width = kWidth * density, height = kHeight * density;
        return {place % kColumns * width, place / kColumns * height, width, height};
    }
    // For shaders: a point of the room times the third and fourth plus the first and second is its place on the canvas, from 0 to 1.
    struct Mapping {
        float numbers[4];
    };
    Mapping mapping(Place place) const;
    // The same for the part of a room that is here: its corner and its size, then the place of that corner on the canvas and the way
    // for one pixel of the game.
    struct Edges {
        float part[4], map[4];
    };
    Edges edges(double left, double top, double right, double bottom, Place place) const;
};

}  // namespace beyond
