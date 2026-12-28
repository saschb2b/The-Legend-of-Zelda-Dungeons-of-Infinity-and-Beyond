// Waterfalls: a stream on top of a wall runs over its edge and down its face, and the water at its foot boils.
//
// Where the game's fall reaches further than the wall it leaves the edge in an arc and lands there. What the game has behind it nobody sees from
// the front: a ledge, what lies on it, and who has found the way in. In a hall it may come out of what rises over that wall (Hall::springs).
#pragma once

#include <vector>

#include "draw/graphics.h"
#include "view/in_depth.h"
#include "view/look.h"
#include "view/room_cells.h"
#include "view/rooms.h"
#include "view/shader_set.h"
#include "view/things.h"
#include "view/water.h"

namespace beyond {

// Where a row of the ribbon of water is, how far it is behind the edge, and where the piece below it faces.
struct FallRow {
    double y, z, along = 0, south = 0, up = 1;
};
// Rows that follow a stream and then the wall become those of water that leaves the edge as fast as the stream was, and lands at `foot`. Returns
// how much further that is than the wall reaches, or 0 if they stay as they are.
double throw_out(std::vector<FallRow>& rows, double foot);
// Fills in all but the places. The way of the water is counted from the edge on.
void measure(std::vector<FallRow>& rows);

class Falls {
public:
    Falls(Graphics& graphics, const ShaderSet& shaders, const RoomModels& rooms, const Water& water)
        : graphics_(graphics), shaders_(shaders), rooms_(rooms), water_(water) {}

    void close();
    // Before a picture with these in it.
    void update(const std::vector<Fall>& falls);
    // What of them stands on the lower floor, what is in front of the wall above the upper one, and on top of it. The latter two are drawn after
    // these walls.
    enum Part { kStanding, kAtUpper, kOverEdge, kParts };
    void draw(const Frame& frame, Part part) const;
    // The same on top of those walls over which more rises, once that is drawn: a stream comes out of it. `draw` leaves them out.
    void draw_springs(const Frame& frame) const;
    // For an eye that goes around the player: how far away they are, once they are drawn. Flames and smoke come later, and those behind a waterfall stay there.
    void leave_depths(const Frame& frame) const;
    // The first row behind which nothing is drawn any more once one of those that stand there is, after a row that is done. Or infinity.
    double next(RoomModels::Which which, double done) const;
    void draw_next(const Frame& frame, RoomModels::Which which, double done) const;

private:
    struct Model {
        Fall fall;
        int mesh = 0;
        uint32_t first[kParts + 1] = {};  // quads of every part, and at last the end
        float length = 0;                 // of the way that the water falls
        double foot = 0;                  // the row in which it lands
        bool tall = false;                // its wall rises from the lower floor
        bool springs = false;             // out of what rises over that
    };
    std::vector<FallRow> find_rows(const Fall& fall, const RoomModel* room) const;
    Model build(const Fall& fall) const;
    // `cut`: only what is at least so much of a pixel
    template <typename Wanted> void draw_those(const Frame& frame, Part part, Wanted&& wanted, float cut = kOfSoft) const;

    Graphics& graphics_;
    const ShaderSet& shaders_;
    const RoomModels& rooms_;
    const Water& water_;
    std::vector<Model> models_;
    uint32_t version_ = 0;  // of the rooms that they were built for
};

}  // namespace beyond
