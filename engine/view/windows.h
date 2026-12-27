// Where light gets in between the walls of a room: windows, and holes in its ceiling. Light has an origin that one sees, so every beam and every
// patch on a floor begins at one of these (sunlight.h). Some windows the game has drawn. Where an area wants light and has none, this view builds
// some into free pieces of the walls. The game knows nothing of those and the flat view has none. They are always at the same places of a room,
// high up, and away from its doors, also the secret ones, and from everything that hangs there.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/hangings.h"
#include "view/relief.h"
#include "view/room_cells.h"
#include "view/wall_frame.h"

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
        kTall,     // of a hall of the castle (hall.h): it stands on the crown of the wall, in its upper storey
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
    double fallen = 0;            // so many pixels below the middle of the window, or to a wall before that
    Way middle{}, along{}, down{}, out{};  // of the opening, and the ways of one pixel from there

    static constexpr bool is_hole(Style style) { return style >= kGrate && style <= kRift; }
    static constexpr bool is_tall(Style style) { return style == kTall; }
    static constexpr bool has_leaves(Style style) { return style == kBroken || style == kRift; }
    bool is_above() const { return is_hole(style); }
    Way at(double x, double y, double z) const {
        return {middle.x + along.x * x + down.x * y + out.x * z, middle.y + along.y * x + down.y * y + out.y * z, middle.z + along.z * x + down.z * y + out.z * z};
    }
};
const RoomWindow::Shape& shape_of(RoomWindow::Style style);
// The same as one sees it. The window of the Water Temple is that of the game, half round and wider than its light (jewel_shaders.h).
const RoomWindow::Shape& body_of(RoomWindow::Style style);

// What the rooms of a floor have. `floor` is the game's number, 0 to 13.
RoomWindow::Style windows_on(int floor, bool is_house);

struct RoomWindows {
    std::vector<RoomWindow> all;
    // The sun or the moon stands behind the walls at the left and in the north. So far its light falls to the right and down for every pixel of
    // height. That is another way in every room, so that a floor lies there. From above it falls straight down.
    float across = 0, down = 0;
};
// It has to be known what hangs on the walls (find_hangings). A roof is not broken above every room of the ruins. Whether and where it is falls with the
// dice, which are always the same for a room (dice_of).
RoomWindows find_windows(const RoomTiles& tiles, const Relief& relief, const std::vector<Hanging>& hangings, RoomWindow::Style style, uint32_t dice);
uint32_t dice_of(const RoomTiles& tiles);

}  // namespace beyond
