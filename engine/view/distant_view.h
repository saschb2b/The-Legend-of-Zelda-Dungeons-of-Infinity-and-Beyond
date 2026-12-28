// Draws what lies around and far below the rooms (distant_places.h), right after the back of the picture and before everything else. It moves less than
// the rooms do when the camera goes to the next one, it fades into the air of the area, and around dark rooms hardly more than its lamps are left.
#pragma once

#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/distant_places.h"
#include "view/look.h"
#include "view/rooms.h"
#include "view/shader_set.h"

namespace beyond {

class DistantView {
public:
    DistantView(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms) : graphics_(graphics), shaders_(shaders), rooms_(rooms) {}

    void close();
    // Over the whole canvas. Afterwards alpha says there that all of it is as far away as something can be. Gives whether there is something.
    // Under the open sky there are clouds between the stars, so much of them.
    bool draw(const Frame& frame, float among_stars = 0);

private:
    // The cells that the picture could show, from the first to the last
    struct Part {
        int left = 0, right = -1, top = 0, bottom = -1;
        bool operator==(const Part& other) const { return left == other.left && right == other.right && top == other.top && bottom == other.bottom; }
        bool has(int column, int row) const { return column >= left && column <= right && row >= top && row <= bottom; }
    };
    struct Cell {
        int column, row;
        std::vector<Corner> patches;
    };
    static Part part_of(const TiltedCamera& camera);
    Distance place_around() const;
    const Cell* find(int column, int row) const;
    const Cell& cell_at(int column, int row);
    void build(const Part& part);
    void look_ahead();
    void find_cover(const RoomModel& room);

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    std::vector<Cell> cells_;            // of the part, and some around it
    Distance place_ = Distance::kNone;
    Part part_;
    int mesh_ = 0;          // of all cells
    uint32_t patches_ = 0;  // so many it has
    int cover_serial_ = -1;
    Rectangle cover_;
    double cover_z_ = 0;
    bool has_cover_ = false;
};

}  // namespace beyond
