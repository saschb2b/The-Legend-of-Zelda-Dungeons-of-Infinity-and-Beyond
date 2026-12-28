// The pillars that stand before the walls of dungeons: where the game's tiles have them, and their bodies. The game draws them from above, with
// a slab at the outer edge of the wall, a shaft before it and a foot on the floor.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "view/modeller.h"
#include "view/wall_frame.h"

namespace beyond {

class PropBuilder;
struct Relief;
struct RoomTiles;

struct Pilaster {
    WallFrame::Side side = WallFrame::kNorth;
    bool lower = false;                 // on a wall around the lower floor
    int kind = 0;                       // of dungeon
    uint8_t map = 0, ground = 0;        // RoomTiles::Map, that has its part on the wall, and its foot
    int column = 0, row = 0;            // the upper left tile of that part, from the room's corner,
    int foot_column = 0, foot_row = 0;  // and that of its foot

    static constexpr int kAlong = 2, kDeep = 3;  // tiles on its wall, as seen from the front
    static constexpr double kHead = 29, kCrown = 1.02;  // so high is its model, and so much higher than the wall the stones of its crown
    bool is_turned() const { return side == WallFrame::kWest || side == WallFrame::kEast; }
    int columns() const { return is_turned() ? kDeep : kAlong; }
    int rows() const { return is_turned() ? kAlong : kDeep; }
};

// Only those that are whole.
std::vector<Pilaster> find_pilasters(const RoomTiles& tiles);
// `x` and `y` are the room's corner. Its head is level with the crown of its wall. One that carries an upper storey is so many times as `tall`.
void add_pilaster(PropBuilder& to, const Pilaster& pilaster, const Relief& relief, double x, double y, double tall = 1);

// The room of such a model: x goes along the wall, y out of it over the floor, and z up, leaning back as the wall does or not. Its colours come
// from the drawing of the part on the wall.
ModelSpace space_before_wall(const WallFrame& frame, bool upright = false);
// What stands there, laid on the steps of a low wall instead: up goes up them, `along` times as far, and what comes out of the wall comes `out`
// times as far out of them. It begins just behind the feet of whoever stands before that wall.
Modeller laid_on_steps(const Modeller& to, double along, double out);
struct PilasterPlace {
    enum Stand : uint8_t {
        kLeaning,  // against a wall that one sees from the front
        kUpright,  // in one along which one looks. Its foot ends at the edge of the floor, and its head reaches back to the rim of that wall
        kLying,    // on the steps of a low wall, with its foot towards the floor and its head on the rim
    };
    Stand stand = kLeaning;
    double lean = 0;       // so far does the upper edge of the wall lie behind its foot
    bool goes_on = false;  // above it is more of the wall. Otherwise the building is cut open there, and its head is as well
};
// 16 wide and as high as its wall.
void build_pilaster(Modeller& to, int kind, const PilasterPlace& place);

}  // namespace beyond
