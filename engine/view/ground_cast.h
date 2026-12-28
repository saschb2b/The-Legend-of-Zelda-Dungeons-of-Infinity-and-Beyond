// The ground of a room as bodies for an eye close to it, as small as it goes: how high its earth is every few pixels, and of every stone how it lies and how far its
// edge is in each direction. ground_bodies.h finds that out. Such an eye sees no more of it than what lies a few steps around the player, and all of it would be many
// times as large as everything else in the room. So quads are made of one part of the floor at a time, when he comes there (near_ground.h).
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "draw/graphics.h"

namespace beyond {

struct GroundCast {
    static constexpr int kPart = 96;    // pixels: so wide and so high a part is,
    static constexpr int kSquare = 4;   // and so a quad of earth. At the foot of what stands there it is four small ones in the better qualities.
    static constexpr int kSquares = kPart / kSquare;

    float x = 0, y = 0, floor = 0;      // where its room begins, and how high its floor is
    int width = 0, height = 0;          // in pixels
    int left = 0, top = 0, whole = 0;   // where it lies on the whole floor, and which one that is (GroundPlan)
    bool snows = false;                 // Snow lies there, and where the net is higher than a stone it is that.

    // The earth. Heights are numbers from 0 to 255: so many of them are a pixel, and the first one lies so far below the floor.
    static constexpr float kParts = 60, kDeepest = 0.1f;
    static float height_of(uint8_t number) { return static_cast<float>(number) / kParts - kDeepest; }
    static uint8_t number_of(float height);
    int cell = 2, columns = 0, rows = 0;  // so many pixels from one knot of the net to the next, and so many of them
    std::vector<uint8_t> high;            // of every knot.
    int wide_columns = 0, wide_rows = 0;  // And of every corner of a square:
    std::vector<uint8_t> looks, open;     // how high it is for the light on it, and how much light from above gets there
    enum Square : uint8_t { kNone, kOne, kFour, kQuads = 3, kSand = 4 };
    std::vector<uint8_t> squares;         // what there is of each, and whether it is sand
    bool has_sand = false;                // any of them
    // All of that lies on the broad form of the floor (ground_form.h): how high this is at every corner of a square, so many numbers for a pixel. Empty: it is level.
    static constexpr float kUnderParts = 18;
    std::vector<uint8_t> under;
    float highest = 0;                    // the most of it, in pixels

    struct Stone {
        float x = 0, y = 0, wide = 1, tall = 1;  // its middle, and half of its size,
        float high = 0, across = 0, down = 0;    // how high its middle is, and how much higher one pixel to the right and one further down
        uint32_t rays = 0;                       // where those of this one begin,
        uint8_t count = 0, ground = 0;           // how many there are, and what it is a stone of (GroundStyle)
        bool is_buried = false;                  // Snow lies over all of it.
        bool is_loose = false;                   // It has not been laid: a pebble on a path, round all over and dusty.
        float top_at(float at_x, float at_y) const { return high + across * (at_x - x) + down * (at_y - y); }
    };
    static constexpr float kFar = 2048;
    std::vector<Stone> stones;                   // part by part
    std::vector<uint16_t> rays;                  // how far its edge is in each direction, 2048 for a pixel
    // Something that has broken off a stone or has been washed out of the earth
    struct Crumb {
        static constexpr int kStep = 6;          // In each square of so many pixels there may be one:
        static constexpr float kWide = 190, kPlace = 32;
        uint8_t column = 0, row = 0, wide = 0;   // which that is, how large it is,
        int16_t u = 0, v = 0;                    // and where on the painted floor something like it lies
    };
    std::vector<Crumb> crumbs;                   // part by part
    struct Part { uint32_t stones = 0, crumbs = 0; };  // where its own begin
    std::vector<Part> parts;                     // one more than there are

    int across() const { return (width + kPart - 1) / kPart; }
    int down() const { return (height + kPart - 1) / kPart; }
    int part_at(float at_x, float at_y) const;   // of the nearest one
    size_t bytes() const;

    // The quads of a part, four corners for each as those of a relief (relief.h), made in some short steps. The first ones are earth, then comes sand, and all that
    // follow are stone.
    enum Layer { kEarth, kSandy, kStony, kLayers };
    struct Making {
        int part = 0, row = 0;
        uint32_t pillow = 0, stone = 0, crumb = 0;  // the next ones
        uint32_t until[kLayers] = {};            // so many quads there are with each layer
        std::vector<Corner> corners;
    };
    Making begin(int part) const;
    bool step(Making& making) const;             // less than half a millisecond on a PC. False if nothing was left to do

    float high_at(float at_x, float at_y) const;  // how high the net is there, in pixels of the room

    // The rings around a stone, from its foot in the earth over its worn rim to where it is flat
    struct Point { float x, y, z; };
    static constexpr int kMostRays = 36, kMostRings = 4;
    struct Rings {
        int count = 0;
        float way_x[kMostRays], way_y[kMostRays], far[kMostRays];  // which way a ray goes, and how far it is to the edge
        Point points[kMostRings][kMostRays], middle;
        bool is_white[kMostRings][kMostRays] = {}, is_middle_white = false;  // Snow lies on it there.
    };
    void find_ways(const Stone& stone, Rings& rings) const;                       // those alone
    void find_rings(const Stone& stone, const uint16_t* far, Rings& rings) const;  // and everything else
    static constexpr float kLeast = 0.25f;        // so high a stone is at its lowest corner
    static constexpr float kThin = 0.10f;         // and as much of one as looks out of the snow no further than this melts into it.

private:
    bool is_full() const { return cell < kSquare; }
    bool is_here(float at_x, float at_y) const { return at_x >= 0 && at_y >= 0 && at_x < static_cast<float>(width) && at_y < static_cast<float>(height); }
    float roll(const Stone& stone, int which) const;  // from 0 to 1, always the same for this one
    float open_at(float at_x, float at_y) const;
    float under_at(float at_x, float at_y) const;
    bool put_in_snow(Point& point) const;
    Point normal_at(float at_x, float at_y) const;
    void add(Making& making, const Point& at, const Point& normal, float light, float lit, float u, float v) const;
    void put_square(Making& making, int column, int row, bool sand) const;
    void put_quad(Making& making, int column, int row, int wide) const;
    void put_stone(Making& making, const Stone& stone) const;
    void put_pillow(Making& making, const Stone& stone) const;
    void put_crumb(Making& making, const Crumb& crumb) const;
};

}  // namespace beyond
