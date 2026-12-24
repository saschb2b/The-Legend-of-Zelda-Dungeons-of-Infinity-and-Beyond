#include "view/fringe.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/shader_tools.h"

namespace beyond {

namespace {

// What is in the air of each area, by the game's number. The last one is that of the rooms between two floors.
struct Air {
    enum What { kLeaf, kPetal, kDrop, kMote, kEmber };
    uint32_t mist;
    What what;
    uint32_t colour;  // of these things
};
constexpr Air kAirs[] = {
    {0x4a7390, Air::kLeaf, 0x5f8f4e},  {0x5f7c9c, Air::kMote, 0xc9b27a},  {0x5b5f9a, Air::kMote, 0x8f9fd6},  {0x65788c, Air::kLeaf, 0xb59a4b},
    {0x7a6a72, Air::kMote, 0xd8c9a4},  {0x3b8478, Air::kDrop, 0x8fd8c0},  {0xcf9f62, Air::kPetal, 0xf4cfd0}, {0xbf955a, Air::kMote, 0xf0d29a},
    {0x7d8a5a, Air::kLeaf, 0x9aa85a},  {0x3f88ac, Air::kDrop, 0xb0e2ee},  {0x8a4c30, Air::kEmber, 0xff9a3c}, {0x646e84, Air::kEmber, 0xd8604a},
    {0x655c94, Air::kMote, 0xb6b6cc},  {0x6e5a80, Air::kEmber, 0xd0345a}, {0x96693f, Air::kEmber, 0xffa850},
};
constexpr int kAreas = static_cast<int>(std::size(kAirs));

Colour light_of(uint32_t paint) {
    return {static_cast<float>(paint >> 16 & 0xff) / 255, static_cast<float>(paint >> 8 & 0xff) / 255, static_cast<float>(paint & 0xff) / 255};
}
uint32_t packed(const Colour& colour, float alpha) {
    const auto part = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return part(colour.red) | part(colour.green) << 8 | part(colour.blue) << 16 | part(alpha) << 24;
}
// The mist has some of the light in it, but keeps the colour of the area where the two would only make something dull of each other.
Colour lit(const Colour& mist, const Colour& shine) {
    const auto product = [](const Colour& a, const Colour& b) { return a.red * b.red + a.green * b.green + a.blue * b.blue; };
    const float alike = product(mist, shine) / std::sqrt(product(mist, mist) * product(shine, shine) + 0.0001f);
    return mix(mist, shine, 0.30f * part_of(alike, 0.78f, 0.96f));
}
float part_after(float value) { return value - std::floor(value); }
float chance(int of) { return part_after(std::sin(static_cast<float>(of) * 12.9898f + 4.1f) * 437.5453f); }

}  // namespace

void Fringe::draw(const Stage::Edges& edges, float x, float y, const Rectangle& to, float time) {
    if (edges.much <= 0.004f) return;
    const Graphics::Settings before = graphics_.settings();
    const Colour mist = lit(both(light_of(kAirs[std::clamp(edges.area, 0, kAreas - 1)].mist), edges.light), edges.shine);
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kFringe]);
    put(graphics_, "Mist", {mist.red, mist.green, mist.blue, edges.much});
    put(graphics_, "Around", {x, y, edges.closes, edges.whirls});
    put(graphics_, "Time", time);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, graphics_.plain().texture, to);
    draw_things(edges, to, time);
    graphics_.set_shader(-1);
    graphics_.set_settings(before);
}

// Each has its own way through the picture again and again, and is only there while that leads along an edge.
void Fringe::draw_things(const Stage::Edges& edges, const Rectangle& to, float time) {
    constexpr int kThings = 14;
    const Air& air = kAirs[std::clamp(edges.area, 0, kAreas - 1)];
    const bool falls = air.what == Air::kLeaf || air.what == Air::kPetal, glows = air.what == Air::kMote || air.what == Air::kEmber;
    const Colour own = both(light_of(air.colour), edges.light);
    const float width = to.right - to.left, height = to.bottom - to.top;
    graphics_.set_shader(shaders_[ShaderSet::kFringeThing]);
    put(graphics_, "Kind", {falls ? 0.0f : glows ? 2.0f : 1.0f, falls ? 0.92f : glows ? 0.10f : 0.35f});
    Vertex* corner = graphics_.quads(kThings, graphics_.plain().texture);
    for (int i = 0; i < kThings; i++) {
        const float a = chance(i), b = chance(i + 40), c = chance(i + 80), period = 460 + 420 * a;
        const float life = part_after(time / period + b), sway = std::sin(time * (0.011f + 0.008f * c) + a * 40);
        const float row = (static_cast<float>(i) + c) / kThings;
        // Leaves come down with the wind, all else goes up.
        const float across = falls ? 1.1f - 1.2f * life + 0.02f * sway : row + 0.03f * sway, down = falls ? row * 1.1f - 0.15f + 0.30f * life : 1.1f - 1.2f * life;
        const float x = across * 2 - 1, y = down * 2 - 1, far = x * x * x * x + y * y * y * y;
        const float there = edges.much * softly(part_of(far, 0.22f, 0.85f)) * softly(std::min(part_of(life, 0, 0.12f), 1 - part_of(life, 0.88f, 1)));
        const float size = height * (falls ? 0.034f + 0.040f * b : glows ? 0.016f + 0.030f * b * b : 0.024f + 0.040f * b);
        const float turn = a * 6.2832f + time * (0.004f + 0.006f * c), tumble = falls ? 0.35f + 0.65f * std::fabs(std::cos(time * 0.012f + b * 9)) : 1;
        const float cosine = std::cos(turn) * size, sine = std::sin(turn) * size;
        const uint32_t colour = packed(own * (0.75f + 0.35f * c), there * (0.32f + 0.40f * a));
        const float middle_x = to.left + across * width, middle_y = to.top + down * height;
        for (int k = 0; k < 4; k++) {
            const float u = k == 1 || k == 2 ? 1.0f : 0.0f, v = k >= 2 ? 1.0f : 0.0f, along = u * 2 - 1, beside = (v * 2 - 1) * tumble;
            *corner++ = {middle_x + along * cosine - beside * sine, middle_y + along * sine + beside * cosine, colour, u, v};
        }
    }
}

}  // namespace beyond
