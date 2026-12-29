// The flat pictures of a room's floors, side by side on one canvas. The game draws its layers into them one after another without
// ever leaving the canvas, and the scene is made of them afterwards.
//
// Each of them shows the same part of the room: what the game's camera sees and a margin around it, because the tilted camera sees
// more, because the picture of a wall lies further out than the wall, and because what stands beside the picture throws its shadow
// into it.
#pragma once

#include <algorithm>

#include "draw/graphics.h"
#include "view/camera.h"
#include "view/fitting.h"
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
    static constexpr int kWidth = 352, kHeight = 304;  // of each picture, for what the game's camera shows
    static constexpr int kLeft = 48, kTop = 56;        // margins
    static constexpr int kColumns = 3, kRows = 2;
    // In a window of another shape they show more of the room.
    Size part{kWidth, kHeight};
    int left = kLeft, top = kTop, columns = kColumns;
    TiltedCamera::Sides beyond;                         // so much more of the floor than the game's picture is seen there,
    void show_beside(const TiltedCamera::Sides& more);  // by a camera that shows so much more on its sides
    // An eye that goes around the player sees more of a floor at once. So the pictures are as large as that needs, up to this in a full quality and in a
    // light one.
    static constexpr int around(bool is_full) { return is_full ? 1120 : 704; }
    void show_around(const Size& size);
    bool is_around = false;  // whether they are for such an eye
    // Most of that lies behind it or beside its picture. Only this part of each of them is drawn, in its pixels.
    Area drawn{0, 0, kWidth, kHeight};
    void see(const Rectangle& in_room);
    void see_all() { drawn = {0, 0, part.width, part.height}; }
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

    // The upper floor may have more rows than the others: a whole floor of the game that is seen at once. Its picture then lies below all others,
    // and nothing is known of a lower one.
    int high = kHeight;
    bool is_tall() const { return high > kHeight; }
    int floors() const { return is_tall() ? 1 : 2; }
    // Larger ones have no room above the stones for all of their rows. The others lie below everything else.
    int rows_above() const { return kRoofsTop / part.height; }
    int rows_below() const { return std::max((kPlaces + columns - 1) / columns - rows_above(), 0); }
    int canvas_width() const { return std::max(columns * part.width, static_cast<int>(kCanvasWidth)); }
    int canvas_height() const { return kCanvasHeight + (is_tall() ? high : rows_below() * part.height); }

    float x = 0, y = 0;  // the upper left corner of that part of the room
    // What the pictures of light and shadow on the floors show, as seen from straight above, and how many pixels each of them has. In the game that
    // is the same part, and as fine. A tall one shows only as much of itself there as the camera can see, and what is far away less finely.
    Rectangle above;
    Rectangle land;  // for a camera that sees far: all that they ever show
    Size light{kWidth, kHeight};
    float rows_of_light() const { return (above.bottom - above.top) / static_cast<float>(light.height); }  // of the room for each of theirs

    void look_at(double camera_x, double camera_y);
    // For that eye, and who is there: all of this part of the room if it fits, or as much of it around him.
    void show(const Rectangle& room, double at_x, double at_y);
    // A sideways slide in Medium paints two rooms on the full-sized floor and light maps.
    // Keep half the spare columns at each edge for the tilted view and light from beside it.
    bool trim_sides = false;
    void clip_sides(Graphics& graphics) const {
        if (!trim_sides) return;
        const Area& port = graphics.port();
        graphics.set_clip({port.x + kLeft / 2, port.y, port.width - kLeft, port.height});
    }
    // Draw into one of the pictures from now on, in the coordinates of the room. The canvas is set as target.
    void use(Graphics& graphics, Place place) const {
        if (!is_around) {
            use_all(graphics, place);
            return clip_sides(graphics);
        }
        const Area to = area(place);
        graphics.set_view(x + static_cast<float>(drawn.x), y + static_cast<float>(drawn.y), static_cast<float>(drawn.width), static_cast<float>(drawn.height),
                          {to.x + drawn.x, to.y + drawn.y, drawn.width, drawn.height});
    }
    void use_all(Graphics& graphics, Place place) const {  // for what is kept
        const Area to = area(place);
        graphics.set_view(x, y, static_cast<float>(to.width), static_cast<float>(to.height), to);
    }
    Area area(Place place) const {
        if (place == kUpper && is_tall()) return {0, kCanvasHeight, part.width, high};
        const int row = place / columns, below = row - rows_above();
        return {place % columns * part.width, below < 0 ? row * part.height : kCanvasHeight + below * part.height, part.width, part.height};
    }
};

// A canvas that shows the same part of the room twice, side by side: the lower floor and the upper one, as seen from straight above. Of a tall
// atlas there is only the upper one.
struct FloorPair {
    static Size size(const Atlas& atlas) { return {atlas.floors() * atlas.light.width, atlas.light.height}; }
    // Calls `draw(upper)` for each floor that the canvas has.
    template <typename Draw>
    static void each(const Atlas& atlas, Draw&& draw) {
        if (atlas.floors() > 1) draw(false);
        draw(true);
    }

    // Draw one of them from now on. A coarse canvas has only a part of that size.
    static void use(Graphics& graphics, const Atlas& atlas, bool upper, int coarse = 1) {
        const Rectangle& seen = atlas.above;
        const int width = atlas.light.width / coarse;
        graphics.set_view(seen.left, seen.top, seen.right - seen.left, seen.bottom - seen.top,
                          {upper ? (atlas.floors() - 1) * width : 0, 0, width, atlas.light.height / coarse});
    }
    // Where an eye that goes around the player sees one of them, and so much more of the room around that, on a canvas with several: `there` is what shows `all` of it.
    static Area seen(const TiltedCamera& camera, const Rectangle& all, const Area& there, float more);
    // A place in the room times the last two plus the first two is its place on the canvas, from 0 to 1.
    struct Mapping {
        float numbers[4];
    };
    static Mapping mapping(const Atlas& atlas, bool upper) { return mapping(atlas, upper ? atlas.floors() - 1 : 0, atlas.floors()); }
    // The same for one of several pictures side by side.
    static Mapping mapping(const Atlas& atlas, int number, int count) {
        const Rectangle& seen = atlas.above;
        const float across = 1 / (static_cast<float>(count) * (seen.right - seen.left)), down = 1 / (seen.bottom - seen.top);
        return {{static_cast<float>(number) / static_cast<float>(count) - seen.left * across, -seen.top * down, across, down}};
    }
};

}  // namespace beyond
