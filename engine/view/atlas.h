// The flat pictures of a room's floors, side by side on one canvas. The game draws its layers into them one after another without
// ever leaving the canvas, and the scene is made of them afterwards.
//
// Each of them shows the same part of the room: what the game's camera sees and a margin around it, because the tilted camera sees
// more, because the picture of a wall lies further out than the wall, and because what stands beside the picture throws its shadow
// into it.
#pragma once

#include "draw/graphics.h"
#include "view/rampart_stones.h"
#include "view/wall_stones.h"

namespace beyond {

struct Atlas {
    // The floors from the bottom to the top, and the tiles of all scenery, which are drawn apart: those on both floors and those
    // over the player.
    enum Place { kLower, kUpper, kHigher, kRoof, kScenery, kOverhead, kPlaces };

    // They are measured in pixels of the game, and so many of the canvas are one of these across and down. In a room that is 1. What is drawn
    // for more of them is read without sharp edges between them (view/shaders.h).
    float fine = 1;
    static constexpr int kWidth = 352, kHeight = 304;  // of each picture
    static constexpr int kLeft = 48, kTop = 56;        // margins
    static constexpr int kColumns = 3, kRows = 2;
    // Below the pictures lie the stones of the walls of every room, side by side (roofs.h).
    static constexpr int kRoofsTop = kRows * kHeight, kRoofs = kColumns * kWidth / WallStones::kWidth;
    // At its right end lie those of the castle's outer wall. Under the open sky there are no others (rampart.h).
    static constexpr int kRampart = kColumns * kWidth - RampartStones::kWidth;
    // And below these the pictures of all things that are solid (solid_things.h).
    static constexpr int kCells = kRoofsTop + WallStones::kHeight, kCellsHeight = 120;
    // Then the colours of what is built for the village (paint_box.h).
    static constexpr int kPaints = kCells + kCellsHeight, kPaintsHeight = 8;
    // And what the screens and the painted glass of the machines in the arcade show, side by side (arcade_scenes.h).
    static constexpr int kScreens = kPaints + kPaintsHeight, kScreensHeight = 176;
    static constexpr int kCanvasWidth = kColumns * kWidth, kCanvasHeight = kScreens + kScreensHeight;

    float x = 0, y = 0;  // the upper left corner of that part of the room
    // What the pictures of light and shadow on the floors show, as seen from straight above. In the game that is the same part. A place
    // that is no room may show more of itself there, and less finely.
    Rectangle above;

    void look_at(double camera_x, double camera_y);
    // Draw into one of the pictures from now on, in the coordinates of the room. The canvas is set as target.
    void use(Graphics& graphics, Place place) const { graphics.set_view(x, y, kWidth, kHeight, area(place)); }
    static Area area(Place place) { return {place % kColumns * kWidth, place / kColumns * kHeight, kWidth, kHeight}; }
};

// A canvas that shows the same part of the room twice, side by side: the lower floor and the upper one, as seen from straight above.
struct FloorPair {
    static constexpr int kWidth = 2 * Atlas::kWidth, kHeight = Atlas::kHeight;

    // Draw one of them from now on. A coarse canvas has only a part of these sizes.
    static void use(Graphics& graphics, const Atlas& atlas, bool upper, int coarse = 1) {
        const Rectangle& seen = atlas.above;
        const int width = Atlas::kWidth / coarse;
        graphics.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top,
                          {upper ? width : 0, 0, width, Atlas::kHeight / coarse});
    }
    // A place in the room times the last two plus the first two is its place on the canvas, from 0 to 1.
    struct Mapping {
        float numbers[4];
    };
    static Mapping mapping(const Atlas& atlas, bool upper) { return mapping(atlas, upper ? 1 : 0, 2); }
    // The same for one of several pictures side by side.
    static Mapping mapping(const Atlas& atlas, int number, int count) {
        const Rectangle& seen = atlas.above;
        const float across = 1 / (static_cast<float>(count) * (seen.right - seen.left)), down = 1 / (seen.bottom - seen.top);
        return {{static_cast<float>(number) / static_cast<float>(count) - seen.left * across, -seen.top * down, across, down}};
    }
};

}  // namespace beyond
