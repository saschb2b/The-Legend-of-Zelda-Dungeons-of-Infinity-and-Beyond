// What the tiles of the game's sheet show, as far as the view shows them in another way than flat: scenery that rises from the
// floor, walls and doorways.
//
// The sheet is 156 tiles wide and 100 high. The tile maps name a tile by its place there, counted row by row, and by three bits that
// turn it (draw/tiles.h). docs/VIEW.md says how to add scenery.
#pragma once

#include <cstdint>
#include <vector>

namespace beyond {

// What grows as a ball of leaves: the crowns of trees and bushes. The light sees them round, and the wind moves them.
struct Ball {
    enum Kind : uint8_t { kNone, kTree, kBush, kThreeLobes, kSmallBush, kKinds };
    int tiles = 0;                      // that the picture of the whole plant is wide
    float middle = 0;                   // of the crown over the foot, in pixels
    float across = 1, up = 1;           // its radius to the sides and upwards
    float soft = 0;                     // how far the wind bends it for every pixel of its height
    float leaves = 0;                   // of the light's making along its radius, 0 where the drawing has enough of its own
    float round = 0;                    // how much of a ball the light sees
};
constexpr Ball kBalls[Ball::kKinds] = {{0, 0, 1, 1, 0, 0, 0},
                                       {8, 47, 32, 33, 0.02f, 6.2f, 1},
                                       {4, 20, 15, 12.5f, 0.02f, 3.1f, 1},
                                       {3, 17, 12, 15, 0.02f, 0, 0.45f},
                                       {2, 15, 8, 8, 0.03f, 0, 0.55f}};

// What a tile is a part of.
struct Prop {
    enum Shape : uint8_t {
        kFlat,   // painted on the floor or the wall
        kStand,  // upright and facing the camera, like a sprite
        kBars,   // the same, but lower, so that a prisoner can be seen over them
        kFront,  // the wall of a house or the front of a counter
        kTop,    // the level top above such a front
        kStep,   // a top that Link climbs, so whatever is there stands on it
        kRoof,   // a top that slopes up from its edges
    };
    Shape shape = kFlat;
    uint8_t rows = 0;  // of tiles down to its foot, with this one. For a top the height of its front. A front with 0 rows is as high
                       //   as the tiles below it say
    uint8_t gap = 0;   // empty pixels between the picture of what stands and the end of its last tile
    Ball::Kind ball = Ball::kNone;
    uint8_t column = 0;  // of the ball's picture

    bool stands() const { return shape == kStand || shape == kBars; }
    bool is_top() const { return shape == kTop || shape == kStep || shape == kRoof; }
    bool operator==(const Prop& other) const {
        return shape == other.shape && rows == other.rows && gap == other.gap && ball == other.ball && column == other.column;
    }
};

class Sheet {
public:
    static constexpr int kColumns = 156, kRows = 100;
    enum Use { kFloor, kWall, kOverhead, kUses };  // the kind of layer that a tile lies on

    Sheet();
    Prop prop(uint32_t tile, Use use) const;

    // Whether a tile of the wall layers is a wall. They also hold scenery, stairs and rails.
    static bool is_wall(uint32_t tile);
    // The way through a door. A secret one that opens takes the wall behind it away.
    static bool is_doorway(uint32_t tile);

private:
    std::vector<Prop> props_;  // of every tile, for one use after the other
};

}  // namespace beyond
