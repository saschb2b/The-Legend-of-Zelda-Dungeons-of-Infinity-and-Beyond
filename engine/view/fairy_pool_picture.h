// The pool of the fairies as its shader reads it (fairy_pool_shaders.h): seen from right above, the old stones around its water and those of its bed.
//
// It is one building, the same in all of their rooms: a pool of three fields behind each other, whose outline is that of the game's drawing, and in its two front
// corners the basins (models_fountain.cpp). Around the water lies a rim of stones as broad as the two bands of the drawing, and it goes on around the feet of the
// basins. Below the water a step runs along its edge, and the bed inside of that is laid in rows that go out from below her who floats over it.
//
// Hands have laid all of this a long time ago, so no stone is quite like the next, and nothing has a crack: that says in this game that a bomb opens something.
// It is painted in small steps, as a part of the model of a room (room_builder.h). Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <vector>

#include "core/png.h"

namespace beyond {

struct Props;

// Where one is in the engine's room
struct FairyPoolPlace {
    int picture = 0;     // the number in Graphics of what FairyPoolPicture has painted. 0: there is none
    float x = 0, y = 0;  // its middle
    bool upper = true;   // on which floor. A tower has only the lower one
};
// Whether a room has the two basins that belong to it, and then where it lies
bool find_fairy_pool(const Props& props, FairyPoolPlace& pool);

class FairyPoolPicture {
public:
    // What it shows, in pixels from the middle of the pool. That lies eight pixels behind the basins, right between them.
    static constexpr int kLeft = -70, kTop = -36, kWidth = 140, kHeight = 82;
    // So broad are the stones around the water, and the step below its edge
    static constexpr float kRim = 8, kStep = 4.5f;
    // How deep the water, that step and the bed lie below the floor
    static constexpr float kWater = 1.9f, kStepDeep = 4.4f, kBedDeep = 8.5f;

    explicit FairyPoolPicture(int fine);  // so many texels for a pixel
    bool step();                          // a row more. False if nothing was left to do
    static constexpr float kTakes = 90;   // such a step at most, in thousandths of a millisecond on a PC (spare_time.h)
    // After the last step. Red is how far a place is from the edge of the water (inside): from 0 to a half over the stones around it, and from there on in it. Green and blue
    // are its slope to the east and to the south (kSteepest), and alpha says how light its stone is. Where red is 0 lies none, and alpha is how much of its
    // light the floor lacks there.
    Pixels take();
    static constexpr float kSteepest = 1.5f;
    // The same for one place, from the middle of the pool: above 0 in the water, and below that as many pixels from it
    static float inside(float x, float y);

    // Where the water of a basin runs into the pool: along a stone that lies across the rim at the corner between them. `x` is that of the right one.
    struct Run {
        float from_x, from_y, to_x, to_y;
    };
    static constexpr Run kRun{35.6f, 19.6f, 25.3f, 9.3f};
    // The water of the right basin, inside of its rim (models_fountain.cpp)
    struct Basin {
        float x, y, wide, deep;          // its middle, and half its size
        float filled, cut, goes_down;    // how high it stands, where its corners are cut (both ways together), and how deep it is
    };
    static constexpr Basin kBasin{48, 27.45f, 11.4f, 7.35f, 5, 15.7f, 7};

private:
    enum Part : uint8_t { kFloor, kAround, kPlinth, kSpout, kLedge, kBed };
    struct Texel {
        float inside = 0, high = 0, tone = 0;
        Part part = kFloor;
    };
    Texel look(float x, float y) const;
    void finish(int y);
    size_t at(int x, int y) const { return static_cast<size_t>(y * width_ + x); }

    int fine_, width_, height_;
    int row_ = 0;
    std::vector<Texel> texels_;
    Pixels result_;
};

}  // namespace beyond
