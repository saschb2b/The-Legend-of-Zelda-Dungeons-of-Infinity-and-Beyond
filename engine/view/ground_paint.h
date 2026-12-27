// Tools for whoever paints ground (ground_looks.h): colours without any light on them, numbers that go softly from one to another, what is known
// of a place, and what comes out for it.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "view/chance.h"

namespace beyond {

struct Paint {
    float red = 0, green = 0, blue = 0;                     // from 0 to 1
    constexpr Paint() = default;
    constexpr Paint(float r, float g, float b) : red(r), green(g), blue(b) {}
    constexpr Paint(uint32_t colour)                        // red in the highest of three bytes. Written as a number wherever a colour is wanted
        : red(static_cast<float>(colour >> 16 & 255) / 255), green(static_cast<float>(colour >> 8 & 255) / 255), blue(static_cast<float>(colour & 255) / 255) {}
};
constexpr Paint mixed(const Paint& a, const Paint& b, float part) {
    return {a.red + (b.red - a.red) * part, a.green + (b.green - a.green) * part, a.blue + (b.blue - a.blue) * part};
}

// All of this is asked dozens of times for every texel. A small processor needs ten times as long for a quotient as for a product, so what is
// known beforehand is turned over beforehand: `* (1 / 0.55f)`.
inline float unit(float number) { return std::min(std::max(number, 0.0f), 1.0f); }  // nothing below 0 nor above 1
// From 0 below `low` to 1 above `high`
inline float soft_step(float low, float high, float at) {
    const float part = unit((at - low) * (1 / (high - low)));
    return part * part * (3 - 2 * part);
}
constexpr float square(float number) { return number * number; }
// 1 at 0, and 0 from 1 on to both sides
inline float bell(float at) { return square(std::max(1 - at * at, 0.0f)); }

// Something small and round that lies in some of the cells of a grid, each whole within its own.
struct Lump {
    float in = -1;                                          // 1 in its middle, 0 at its edge
    float own = 0;                                          // from 0 to 1, another number for each
};
inline Lump find_lump(float x, float y, float size, float often, int which) {
    const float across = x / size, down = y / size;
    const int column = static_cast<int>(across), row = static_cast<int>(down);
    const float own = static_cast<float>(chance(column, row, which));
    if (own >= often) return {};
    const auto roll = [&](int other) { return static_cast<float>(chance(column, row, which + other)); };
    const float radius = 0.20f + 0.24f * roll(1), reach = radius * 1.12f;
    const float right = across - static_cast<float>(column) - reach - (1 - 2 * reach) * roll(2), below = down - static_cast<float>(row) - reach - (1 - 2 * reach) * roll(3);
    const float longer = 0.35f * roll(4), lean = 0.5f * (roll(5) - 0.5f);
    return {1 - std::sqrt(right * right * (0.85f + longer) + below * below * (1.2f - longer) + 2 * lean * right * below) / radius, own / often};
}

class ArcadeCarpet;

// What is known of a texel before anything lies there.
struct GroundPlace {
    int x = 0, y = 0;                    // of the texel,
    int column = 0, row = 0;             // of the pixel it lies in,
    int right = 0, below = 0;            // which one of its texels it is,
    float at_x = 0, at_y = 0;            // and where its middle is, in pixels
    float far_x = 0, far_y = 0;          // likewise, on the whole floor outdoors: for what goes on in the next room
    float near = 0, walked = 0;          // ground_use.h
    float blotch = 0, warp = 0;          // from -1 to 1, and change over many pixels
    float hollow = 0;                    // likewise, but round: where water would stand
    float rise = 0, lean = 0;            // how high sand has been blown there (ground_form.h), and how much its slope turns to the light
    // Pixels to the edge of a carpet, to its hem, to the edges of a path and of a pavement outdoors, of a bed of spikes and of lava: below 0 outside
    float cloth = 0, inner = 0, path = 0, paved = 0, teeth = 0, fire = 0;
    float wide = 0, rough = 0, fine = 0; // grit.h
    const ArcadeCarpet* carpet = nullptr;  // in the hall of the arcade, and it has begun this row

    // Where nobody walks, near a wall, dust and dirt stay. From 0 to 1
    float dirt() const { return unit(1 - near * 0.05f) * (1 - walked); }
};

struct GroundTexel {
    float red = 0, green = 0, blue = 0;  // from 0 to 1
    float high = 0;                      // pixels. Where one walks it is about 0
    float gloss = 0, metal = 0;
    float glow = 0;                      // light of its own
    float soft = 0;                      // how much of it is snow, into which a foot sinks

    void paint(const Paint& colour, float bright) { red = colour.red * bright, green = colour.green * bright, blue = colour.blue * bright; }
    void darken(float bright) { red *= bright, green *= bright, blue *= bright; }
    void cover(const Paint& colour, float much) {
        red += (colour.red - red) * much;
        green += (colour.green - green) * much;
        blue += (colour.blue - blue) * much;
    }
    void mix(const GroundTexel& other, float much) {
        cover({other.red, other.green, other.blue}, much);
        high += (other.high - high) * much;
        gloss += (other.gloss - gloss) * much;
        metal += (other.metal - metal) * much;
        glow += (other.glow - glow) * much;
    }
};

}  // namespace beyond
