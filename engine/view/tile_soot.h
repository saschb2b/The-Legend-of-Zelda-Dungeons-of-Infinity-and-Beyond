// The soot of a bomb or a fire on floors that show the game's own tiles, where the painter of marks (ground_marks.h) has no ground of ours to paint it on. It
// takes brightness from the skin that lies there (structure.h), so it belongs to that until the canvas with it is drawn anew. That of walls is in wall_soot.h.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/ground_marks.h"
#include "view/rooms.h"

namespace beyond {

class TileSoot {
public:
    TileSoot(Graphics& graphics, const RoomModels& rooms) : graphics_(graphics), rooms_(rooms) {}

    void clear() { spots_.clear(); }
    // A mark whose place counts from the corner of this room
    void add(int room, bool is_upper, const GroundMark& mark) { spots_.push_back({room, is_upper, mark}); }
    // On a part of the canvas with the skins of one floor, that is painted now. `is_small` is as in skin_texture.h.
    void draw(const Rectangle& part, bool is_upper, bool is_small) const;

private:
    struct Spot {
        int room;
        bool is_upper;
        GroundMark mark;
    };
    struct Known;             // what is there of a spot in the part that is painted
    static bool is_on(const Rectangle& part, const RoomModel& room, const GroundArea& area);
    static bool takes(const RoomModel& room, bool is_upper, int column, int row);

    Graphics& graphics_;
    const RoomModels& rooms_;
    std::vector<Spot> spots_;
};

}  // namespace beyond
