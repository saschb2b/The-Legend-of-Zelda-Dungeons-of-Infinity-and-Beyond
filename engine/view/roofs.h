// What the tops of walls show, also where the game's own picture has no ceiling: in dungeons stones of our own (wall_stones.h), elsewhere the
// tile of the room's ceiling again and again.
#pragma once

#include <cstdint>

#include "draw/graphics.h"
#include "draw/tiles.h"
#include "view/atlas.h"
#include "view/rooms.h"

namespace beyond {

class Roofs {
public:
    Roofs(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void open();
    void close();
    // While the game draws the map of its ceilings with its corner here: takes the tiles of rooms that are new in the picture.
    void take(TileMap& map, float x, float y, int64_t time);
    // Lays those of all rooms in the picture side by side below the flat pictures, on the present target. A room keeps its place there as long
    // as it is in the picture, because all skins would have to be drawn anew otherwise (structure.h).
    void lay(bool flat_kept = false);
    bool has_rampart() const { return has_rampart_; }  // whether the castle's outer wall is there, too
    // Where the first top of a room lies there. One under the open sky has none: then x is one of these, and y says whether its turf is still.
    static constexpr float kUnderTheSky = -1, kOnRock = -2;
    struct Place {
        float x, y;
    };
    Place place_of(const RoomModel& room) const;

private:
    // A tile three by three times, for some rooms at once
    static constexpr int kSide = 3 * kTile, kCells = 32;
    static int cell_of(const RoomModel& room) { return room.serial % kCells; }

    Graphics& graphics_;
    const RoomModels& rooms_;
    int canvas_ = 0;
    int taken_[kCells] = {};         // the room in every cell of that, by its serial number,
    int laid_[Atlas::kRoofs] = {};   // and those that are laid, 0 where there is none
    int flat_laid_[Atlas::kRoofs] = {};
    int flat_stones_[Atlas::kRoofs] = {};
    int flat_rampart_ = 0;
    bool has_rampart_ = false;
};

}  // namespace beyond
