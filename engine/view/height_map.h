// How high everything that stands still in a room rises over its floors, for every pixel of them, as seen from straight above. That is what keeps
// light from what lies beside it (room_shade.h). Whatever a room is built of is in here by itself, because it is read from the same corners that
// the graphics processor gets. All of it is taken as solid down to the floor, but light gets below the crown of a tree and below the beam of a gate,
// and that of a lamp between the bars of a cell.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"
#include "view/cells.h"
#include "view/props.h"
#include "view/relief.h"

namespace beyond {

struct HeightMap {
    static constexpr int kSteps = 64;    // of a pixel of height
    static constexpr int16_t kOpen = 32767;
    // The last two bits of a height: it is a crown, and one sees the floor below it, because that is wider than its foot.
    enum { kIsCrown = 1, kHasFloor = 2, kBits = 3 };
    int width = 0, height = 0;           // pixels of the room,
    float x = 0, y = 0;                  // where they begin in it,
    float floor = 0;                     // and how high their floor lies
    std::vector<int16_t> rises;          // over that, in those steps, row by row
    std::vector<int16_t> under;          // the same for the lower side of what stands there, and kOpen where nothing does. Empty if light gets below nothing
    std::vector<int16_t> through;        // The same as `rises` without what a lamp shines through. Empty if there is nothing like that
    std::vector<int16_t> panes;          // Only where windows see more than lamps, e.g. the carving of a throne
    bool any = false;                    // whether anything stands there
    // Where bodies and plants touch it: the middle, half of the size, and whether that is an ellipse
    struct Foot {
        float x = 0, y = 0, wide = 0, deep = 0;
        bool is_round = false;
    };
    std::vector<Foot> feet;

    HeightMap() = default;
    HeightMap(const Rectangle& room, float level);
    // Quads as the graphics processor gets them: of a relief (relief.h), of bodies (solids.h) or of what grows (plants.h).
    enum Sort { kRelief, kBodies, kPlants };
    void add(const Corner* corners, size_t quads, Sort sort, const Props* props = nullptr);  // that these bodies belong to
    void add_floor(const Corner* corners, size_t quads, const CellGrid& grid);  // level parts of the upper floor, over the lower one
    void add_walls(const Walls& walls);                  // all of these, also where one sees nothing of them
    void add_feet(const Corner* corners, size_t quads);  // those of Props::kFeetLower and kFeetUpper
    void add_tops(const Walls& walls);                   // of high ones, behind their faces
    void take_in(const HeightMap& other);                // as much of another one, whose floor is the same, as lies within this one
    float at(double at_x, double at_y) const;  // 0 outside
    float for_lamps_at(double at_x, double at_y) const;  // the same without what a lamp shines through
    bool has_scenery(double at_x, double at_y) const;  // whether a body or something that grows stands there
    uint64_t sum() const;                      // another one for other heights
    size_t bytes() const { return (rises.size() + under.size() + through.size() + panes.size()) * sizeof(int16_t); }
    const std::vector<int16_t>& for_windows() const { return panes.empty() ? for_lamps() : panes; }
    const std::vector<int16_t>& for_lamps() const { return through.empty() ? rises : through; }

private:
    int rise_at(const std::vector<int16_t>& from, double at_x, double at_y) const;
    struct Quad {
        float x[4], y[4], high[4];
        float on[4][2];                      // where on something round, from -1 to 1
        bool is_round = false;
        float middle = 0;                    // of a crown: how high its widest place is
        float low = 0;                       // of a beam: its lower side
        bool is_open = false;                // a lamp shines through it
        bool window_only = false, statue = false;
        int bits = 0;                        // the last ones of what is higher than `least`
        float least = 0;
    };
    static void stand_up(Quad& quad, bool tall);
    void lay(const Quad& quad);
};

// Those of both floors of a room. The upper one stands beside the lower one like a wall.
struct RoomHeights {
    HeightMap lower, upper;  // empty where there is no such floor
    bool enclosed = false; // walls stand on both sides of them

    void begin(const Relief& relief, const CellGrid& grid, const Rectangle& room);  // with its corners
    void add(const Props& props);                                                   // the same
};

}  // namespace beyond
