#include "view/fringe.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "view/shader_tools.h"

namespace beyond {

namespace {

// What is in the air of each area, by the game's number, then in the rooms between two floors, and under the roofs of the village, where no wind
// brings anything.
struct Air {
    enum What { kLeaf, kPetal, kDrop, kMote, kEmber };
    uint32_t mist;
    What what;
    uint32_t colour;  // of these things
};
constexpr Air kAirs[] = {
    {0x4a7390, Air::kLeaf, 0x5f8f4e},  {0x5f7c9c, Air::kMote, 0xc9b27a},  {0x566a88, Air::kMote, 0x9fb4d0},  {0x6a7a72, Air::kMote, 0xc4b690},
    {0x7a6a72, Air::kMote, 0xd8c9a4},  {0x40707c, Air::kDrop, 0x9cd4d0},  {0xcf9f62, Air::kPetal, 0xf4cfd0}, {0xb59a60, Air::kMote, 0xf0dca4},
    {0x7d8a5a, Air::kLeaf, 0x9aa85a},  {0x3f88ac, Air::kDrop, 0xb0e2ee},  {0x8a4c30, Air::kEmber, 0xff9a3c}, {0x646c7c, Air::kMote, 0xb8bcc8},
    {0x605c74, Air::kMote, 0xb6b6cc},  {0x565868, Air::kMote, 0xc6cadc}, {0x96693f, Air::kEmber, 0xffa850},
    {0xcf9f62, Air::kMote, 0xf6dca4},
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

void Fringe::draw(const Now& now, float x, float y, const Rectangle& to) {
    // Around a dark room it is dim, or it would be the lightest thing there. Slowly, because a warp leads from one into another below it.
    constexpr float kDim = 0.42f, kPace = 0.03f;
    const Stage::Edges& edges = now.edges;
    if (edges.much <= 0.004f) {
        open_ = -1;
        return;
    }
    const float open = now.lighting.open();
    open_ = open_ < 0 ? open : std::clamp(open, open_ - kPace, open_ + kPace);
    const Graphics::Settings before = graphics_.settings();
    const Colour mist = lit(both(light_of(kAirs[std::clamp(edges.area, 0, kAreas - 1)].mist), edges.light), edges.shine) * (kDim + (1 - kDim) * open_);
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kFringe]);
    put(graphics_, "Mist", {mist.red, mist.green, mist.blue, edges.much});
    put(graphics_, "Around", {x, y, edges.closes, edges.whirls});
    put(graphics_, "Bars", {now.beside ? 1.0f : 0.0f, now.above ? 1.0f : 0.0f});
    put(graphics_, "Time", now.time);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, graphics_.plain().texture, to);
    draw_things(now, to);
    graphics_.set_shader(-1);
    graphics_.set_settings(before);
}

// Each has its own way through the picture again and again, and is only there while that leads along an edge.
void Fringe::draw_things(const Now& now, const Rectangle& to) {
    constexpr int kThings = 14;
    const Stage::Edges& edges = now.edges;
    const TiltedCamera& camera = now.camera;
    const float time = now.time;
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
        const double behind_x = camera.x + camera.width() * static_cast<double>(across), behind_y = camera.north() + (camera.south() - camera.north()) * static_cast<double>(down);
        const float ends = std::max(now.beside ? std::fabs(x) : 0, now.above ? std::fabs(y) : 0);
        const float shown = now.lighting.shown_at(behind_x, behind_y) * (1 - softly(part_of(ends, 0.78f, 0.92f)));
        const float there = shown * edges.much * softly(part_of(far, 0.22f, 0.85f)) * softly(std::min(part_of(life, 0, 0.12f), 1 - part_of(life, 0.88f, 1)));
        const float size = height * (falls ? 0.034f + 0.040f * b : glows ? 0.016f + 0.030f * b * b : 0.024f + 0.040f * b);
        const float turn = a * 6.2832f + time * (0.004f + 0.006f * c), tumble = falls ? 0.35f + 0.65f * std::fabs(std::cos(time * 0.012f + b * 9)) : 1;
        const float cosine = std::cos(turn) * size, sine = std::sin(turn) * size;
        const uint32_t colour = packed(own * (0.75f + 0.35f * c), there * (0.32f + 0.40f * a) * (falls || glows ? 1 : 0.5f));  // a bubble is nearly nothing
        const float middle_x = to.left + across * width, middle_y = to.top + down * height;
        for (int k = 0; k < 4; k++) {
            const float u = k == 1 || k == 2 ? 1.0f : 0.0f, v = k >= 2 ? 1.0f : 0.0f, along = u * 2 - 1, beside = (v * 2 - 1) * tumble;
            *corner++ = {middle_x + along * cosine - beside * sine, middle_y + along * sine + beside * cosine, colour, u, v};
        }
    }
}

}  // namespace beyond
