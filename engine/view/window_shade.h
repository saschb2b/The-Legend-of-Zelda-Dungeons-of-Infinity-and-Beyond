// What stands still in a room and is in the way of the light that falls in through its windows: a throne, a pillar, the rim of a dais. That light falls much further than the
// shadows of the main one (room_shade.h), as far as its patches say, and what comes from close behind an opening spreads. So from every place that it goes over some rays go back
// to its window, over the heights of the room, and say up to which height none of it comes.
//
// The wall of a window is not in the way of its light, nor is the crown of that wall before a tall one. Light gets below what hangs, and between the bars of a cell. Where no
// light of a window is nobody asks, and all of it comes there.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "view/height_map.h"
#include "view/windows.h"

namespace beyond {

class WindowShade {
public:
    // How much softer its edge gets for every pixel that the light goes on behind whatever throws it: a little more than the bars of the window
    static constexpr float kSoft = 0.03f;

    static bool falls_in(const RoomWindows& windows);  // so that something may stand in it. From a hole in the ceiling light falls straight down
    WindowShade(const HeightMap& heights, const RoomWindows& windows);  // The heights have to stay until it is done.
    bool step();  // a small piece of the work. False if nothing was left to do
    static constexpr float kTakes = 60;  // such a piece, in thousandths of a millisecond on a PC
    // Four numbers for every pixel of the heights. Red and green are those of RoomShade::points, but for this light. Blue: so high over the floor, in parts of RoomShade::kRange,
    // the ray that would arrive there ends on something. Whatever it meets further down lies in the shade of that.
    std::vector<uint8_t> take() { return std::move(points_); }

private:
    static constexpr int kRays = 8, kBlock = 8;  // pixels
    static constexpr int kWork = 10000;          // places that a piece of the work looks at, about
    // One window, as seen from above. All heights are those over this floor.
    struct Light {
        float x, y;            // the middle of its opening,
        float along_x, along_y, out_x, out_y;  // the ways along its wall and into the room,
        float half, low, high;  // half of its width, and between which heights light comes through,
        float own;             // how far its wall goes into the room, and all that belongs to that
        float across, down;    // The light falls so far for every pixel of height. Or it comes from a lamp:
        float lamp_x, lamp_y, lamp_z;  // 0 for the sky
        int left, top, right, bottom;  // It goes over these pixels.
    };
    // From a place towards the light: how far to the right and down for every pixel, how much higher it gets, and what part of the way to the lamp that is
    struct Ray {
        float across, down, rises, part;
    };
    void add(const RoomWindow& window, float across, float down, float near);
    float own_of(const Light& light) const;
    void find_most();
    void find(const Light& light, int row);
    bool is_free(float x, float y, const Ray& ray, float far);
    float until(float x, float y, const Ray& ray, float far);
    float ends(float x, float y, const Ray& ray, float far);
    bool is_beside(float x, float y) const { return x < 0 || y < 0 || x >= static_cast<float>(heights_.width) || y >= static_cast<float>(heights_.height); }
    int16_t most_at(float x, float y) const;
    size_t place_at(float x, float y) const { return static_cast<size_t>(static_cast<int>(y)) * static_cast<size_t>(heights_.width) + static_cast<size_t>(static_cast<int>(x)); }

    const HeightMap& heights_;
    const std::vector<int16_t>& rises_;  // solid carvings count, the bars of a cell do not
    std::vector<Light> lights_;
    std::vector<int16_t> most_;   // the greatest height in every block and right beside it
    int blocks_ = 0;              // in a row
    std::vector<uint8_t> points_, lowest_;  // how high over a place the light goes that it is known for
    size_t light_ = 0;            // the next one, and its next row
    int row_ = 0;
    int looked_ = 0;              // at so many places in this piece of the work
};

}  // namespace beyond
