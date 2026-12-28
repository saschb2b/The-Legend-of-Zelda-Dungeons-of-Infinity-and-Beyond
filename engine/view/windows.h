// Where light gets in between the walls of a room: windows, and holes in its ceiling. Light has an origin that one sees, so every beam and every
// patch on a floor begins at one of these (sunlight.h). Some windows the game has drawn. Where an area wants light and has none, this view builds
// some into free pieces of the walls. The game knows nothing of those and the flat view has none. They are always at the same places of a room,
// high up, and away from its doors, also the secret ones, and from everything that hangs there.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "view/hangings.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/upper_storey.h"
#include "view/wall_frame.h"
#include "view/window_walls.h"

namespace beyond {

struct RoomWindow {
    // The numbers that the shaders know them by (window_shaders.h)
    enum Style : uint8_t {
        kNone,
        kLattice,  // of a house: two wings with small panes in lead
        kArched,   // of the castle: two lights and a round one below an arch
        kBarred,   // of the prison
        kStained,  // of the Water Temple
        kPointed,  // of the fortress
        kSlit,     // of Moldorm's tower
        kGrate,    // in the ceiling, below a street,
        kBroken,   // where a roof has fallen in,
        kRift,     // and where only a little of it has. Leaves hang into both
        kTall,     // of a hall of the castle (hall.h): it stands on the crown of the wall, in its upper storey, and so do those that openings.h has numbers for:
        kYard,     // an arch of the basement, open to the yard of the castle,
        kPassage,  // behind the bars of the prison a passage, outside of which it gets light,
        kStreet,   // an inlet of the street above the sewers,
        kGap,      // where a stone of the wall of Lanmola's lair is gone,
        kBreach,   // the one in what is left of the storey of the ruins, before which a tree holds its boughs,
        kLake,     // an arch of glass with the lake behind it,
        kCleft,    // one in the rock of Moldorm's tower,
        kNarrow,   // and a narrow one of coloured glass, of the fortress
        kStyles,
    };
    // Of its opening in pixels: half as wide and half as high as it is, how far its middle lies below the upper edge of the wall, how wide the frame
    // around it is, and how deep its glass lies in there.
    struct Shape {
        float half, tall, below, frame, deep;
        float tiles;  // of wall that it takes with its frame and a little beside it
    };
    using Way = WallFrame::Place;

    Style style = kNone;
    WallFrame::Side side = WallFrame::kNorth;
    bool drawn = false;           // by the game
    bool lower = false;           // in a wall around the lower floor
    bool sunny = false;           // the sun or the moon stands on this side, and its light gets to a floor,
    float veils = 0;              // so much of its beam hangs before something that hangs on the wall behind it
    int8_t boughs = 0;            // the side from which a tree holds them into its light, as one sees it from the room: -1 the left one, 1 the right one
    double fallen = 0;            // so many pixels below the middle of the window, or to a wall before that
    Way middle{}, along{}, down{}, out{};  // of the opening, and the ways of one pixel from there
    struct Flat {
        double left = 0, top = 0, wide = 0, tall = 0;
    };
    Flat flat;                    // where it hangs in the flat picture, as large as one sees it from the front
    // What of the light in the air below a tall one is in the room (end_at_walls): its lower side begins so far over its foot, and its edges go on for so much of
    // their way to the floor, which is so high, the two upper ones first. Where it has fallen so far it is out of its opening.
    struct InAir {
        float over_foot = 0, reach[4] = {1, 1, 1, 1}, begins = 0, floor = 0;
    } in_air;
    static constexpr double kBeforeWall = 0.5;  // so far before its wall is a tall one for an eye that goes around the player

    float pitch = 0;  // of a bay of the temple, pier included

    static constexpr bool is_hole(Style style) { return style >= kGrate && style <= kRift; }
    static constexpr bool is_tall(Style style) { return style >= kTall; }  // in an upper storey
    static constexpr bool has_leaves(Style style) { return style == kBroken || style == kRift; }
    bool is_above() const { return is_hole(style); }
    // From within one sees all of them but those in the south, whose wall is seen from behind. Each gives its light to a room that is not dark, unless nothing but the dark is
    // behind it, as behind the gratings of the prison: it falls in straight (sunny), or it is the soft one of what one sees there (soft_through).
    bool is_seen() const { return is_above() || side != WallFrame::kSouth; }
    bool gives_light() const { return is_seen() && style != kBarred; }
    Way at(double x, double y, double z) const {
        return {middle.x + along.x * x + down.x * y + out.x * z, middle.y + along.y * x + down.y * y + out.y * z, middle.z + along.z * x + down.z * y + out.z * z};
    }
};
const RoomWindow::Shape& shape_of(RoomWindow::Style style);
// The same as one sees it. The window of the Water Temple is that of the game, half round and shorter than its light (jewel_shaders.h).
const RoomWindow::Shape& body_of(RoomWindow::Style style);

// What the rooms of a floor have. `floor` is the game's number, 0 to 13.
RoomWindow::Style windows_on(int floor, bool is_house);

struct RoomWindows {
    std::vector<RoomWindow> all;
    // The sun or the moon stands behind the walls at the left and in the north. So far its light falls to the right and down for every pixel of
    // height. That is another way in every room, so that a floor lies there. From above it falls straight down.
    float across = 0, down = 0;
    float near = 0;  // what comes from close behind them spreads (Sunlight::near)
    // Below the openings of a storey the windows in the wall keep the light that they always had. This is the way of that one, or 0 if all have the same.
    struct Below {
        float across = 0, down = 0;
        bool is_there() const { return across != 0 || down != 0; }
    } below = {};
    std::vector<LightWall> walls = {};  // what is in the way of any of it
    bool is_soft = false;               // All of them are of its storey, and nothing falls straight through any (add_soft).
    bool is_below(const RoomWindow& window) const { return !RoomWindow::is_tall(window.style) && below.is_there(); }
    bool has_sun() const {
        return down > 0 && std::any_of(all.begin(), all.end(), [](const RoomWindow& one) { return one.sunny; });
    }
};
// It has to be known what hangs on the walls (find_hangings). A roof is not broken above every room of the ruins. Whether and where it is falls with the
// dice, which are always the same for a room (dice_of).
RoomWindows find_windows(const RoomTiles& tiles, const Relief& relief, const std::vector<Hanging>& hangings, RoomWindow::Style style, uint32_t dice);
// An upper storey is built after all else, and it may say itself where its openings are (Hall::opens). Those that the day or a storm is behind let light into the room,
// if any of it gets to a floor. All of them are of one style.
void let_in(RoomWindows& windows, const Walls& walls, RoomWindow::Style style, const std::vector<UpperStorey::Opening>& openings);
// From above one looks into the light of a tall window where it begins. An eye that goes around the player sees it from all sides, up to where it ends: at the walls.
void end_at_walls(RoomWindows& windows, const Walls& walls);
// And those of the storey through which nothing falls straight to a floor (Hall::shows): they give only the soft light of what one sees in them (soft_through).
void add_soft(RoomWindows& windows, RoomWindow::Style style, const std::vector<UpperStorey::Opening>& openings);
uint32_t dice_of(const RoomTiles& tiles);
// The same windows, in the same order, with the sun behind the wall at the right (hours.h): in the morning its light comes through others and falls to the left.
// In some rooms it gets through none.
RoomWindows in_the_morning(const RoomWindows& noon, const Relief& relief);

}  // namespace beyond
