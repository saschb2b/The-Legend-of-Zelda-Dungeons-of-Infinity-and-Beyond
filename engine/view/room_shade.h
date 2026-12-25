// What stands still in a room keeps from its floor: of the main light, and of the light that comes from everywhere. It is worked out once, from
// the heights of all that stands there (height_map.h), and then every place costs one read.
//
// A sun is a disc. From some points of it a ray goes to every pixel, and what is in its way says up to which height that ray does not come. So
// a shadow is sharp at its foot and soft at its end by itself, and it is known for every height above the floor: for the top of a table, for a
// wall and for the head of whoever walks in, too. One sweep over all heights in the way of the light finds a whole ray of all pixels, so it
// makes no difference how far a shadow falls.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "view/height_map.h"

namespace beyond {

// How the main light falls: so far a shadow lies to the right and down for every pixel of height, and so far to all sides from there it is soft.
struct Slant {
    float across = 0, down = 0, soft = 0;
    bool operator==(const Slant& other) const { return across == other.across && down == other.down && soft == other.soft; }
};

// Where light only comes from everywhere all that stands has a soft dark around its foot: so strong, so far, and so much of it is as dark as its middle. The one
// of who moves is drawn (MovingShade::draw_marks).
struct AroundFoot {
    static constexpr float kDark = 0.72f, kFar = 9, kCore = 0.85f;
    static constexpr float kEdge = 2;  // so much wider than the body is what its form gives as its foot (SolidFaces::Foot)
};

struct RoomShade {
    int width = 0, height = 0;  // pixels of the room
    float x = 0, y = 0;         // where they begin in it
    // Four numbers for each of them. Red: above a half how much of the main light the floor has, and below it has none, and that light begins so
    // high above it. Green: so high above it all of that light arrives. Blue: how much light comes from everywhere. Alpha: how much of the main light
    // arrives. The last two are those of the floor, also below a crown or a body, but on top of a wall or a slab. The shaders read them in kStill
    // (shade_shaders.h).
    std::vector<uint8_t> points;
    // All that is dark lies in these.
    struct Part {
        int left, top, right, bottom;
    };
    std::vector<Part> parts;

    static constexpr float kRange = 128;  // the height that these numbers mean at most
    // How much of the main light is at a place, so high above its floor. Outside of the room all of it.
    float light_at(double at_x, double at_y, float high) const;

private:
    const uint8_t* point(int column, int row) const;
};

class RoomShadeBuilder {
public:
    // The heights have to stay until it is done. The outermost `beside` pixels of them are only there for what they throw into the rest.
    RoomShadeBuilder(const HeightMap& heights, const Slant& fall, int beside = 0);
    bool step();  // a small piece of the work, like a ray for all pixels of a small room. False if nothing was left to do
    RoomShade take() { return std::move(shade_); }

    static constexpr int kPixels = 65536;  // of a larger room a ray takes no more than these in one step
    static constexpr int kRays = 24;       // of the main light
    static constexpr int kRaysAround = 20;  // of the light from everywhere

private:
    // What the rays found so far, for the heights as they are or turned over (rows and columns changed places): a ray goes down one row in each step.
    struct Found {
        std::vector<uint16_t> dark, around, above;  // parts of all rays that do not reach the floor, and of the first ones that do not reach the top
        std::vector<int16_t> first, last;    // the lowest and the greatest height that one of the first ones is kept from
    };
    void begin(int part);
    bool cast(int ray);  // true if some of its rows are left
    // `kHangs`: light gets below some of what stands there.
    template <bool kHangs>
    bool sweep(float across, float down, float phase, bool main);
    void finish(int first, int last);  // these rows
    bool lay_feet();                   // some of them. True if there are more
    void cut_off();                    // what lies beside
    void find_parts();

    const HeightMap& heights_;
    const Slant fall_;
    const int beside_;
    std::vector<int16_t> turned_, turned_under_;  // the heights turned over
    Found found_[2];
    std::vector<int16_t> carried_, passed_;
    RoomShade shade_;
    int done_ = 0, row_ = 0;  // pieces, and rows of the ray in hand
    size_t laid_ = 0;         // feet
};

}  // namespace beyond
