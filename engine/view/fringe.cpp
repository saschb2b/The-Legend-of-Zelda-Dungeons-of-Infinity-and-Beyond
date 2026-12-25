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
    {0x7a6a72, Air::kMote, 0xd8c9a4},  {0x40707c, Air::kDrop, 0x9cd4d0},  {0xc4b69c, Air::kPetal, 0xdc86a2}, {0xb59a60, Air::kMote, 0xf0dca4},
    {0x7d8a5a, Air::kLeaf, 0x9aa85a},  {0x3f88ac, Air::kDrop, 0xb0e2ee},  {0x8a4c30, Air::kEmber, 0xff9a3c}, {0x646c7c, Air::kMote, 0xb8bcc8},
    {0x605c74, Air::kMote, 0xb6b6cc},  {0x565868, Air::kMote, 0xc6cadc}, {0x96693f, Air::kEmber, 0xffa850},
    {0xcf9f62, Air::kMote, 0xf6dca4},
};
constexpr int kAreas = static_cast<int>(std::size(kAirs));
constexpr Air kWinter = {0xc0c8d6, Air::kPetal, 0xf4f6fa};  // in the village: large flakes
constexpr int kVillage = 6;
const Air& air_of(int area, bool snows) { return snows && area == kVillage ? kWinter : kAirs[std::clamp(area, 0, kAreas - 1)]; }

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

// Something so close to the lens that it is out of focus: its place in the picture from 0 to 1, its size as a part of the height, how it lies, how
// bright it is, how much is seen of it, and how far it has its broad side to us, below 0 the other one.
struct Passing {
    float across = 0, down = 0, size = 0, turn = 0, light = 1, much = 1, faces = 1;
};
constexpr int kRisen = 14, kFallen = 2;

// Dust, bubbles and embers go up, each on its own way again and again. They are only there while that leads along an edge.
Passing risen(int which, bool glows, float time) {
    const float a = chance(which), b = chance(which + 40), c = chance(which + 80), life = part_after(time / (460 + 420 * a) + b);
    Passing thing;
    thing.across = (static_cast<float>(which) + c) / kRisen + 0.03f * std::sin(time * (0.011f + 0.008f * c) + a * 40);
    thing.down = 1.1f - 1.2f * life;
    thing.size = glows ? 0.016f + 0.030f * b * b : 0.024f + 0.040f * b;
    thing.light = 0.75f + 0.35f * c;
    // A bubble is nearly nothing.
    thing.much = (0.32f + 0.40f * a) * (glows ? 1 : 0.5f) * softly(std::min(part_of(life, 0, 0.12f), 1 - part_of(life, 0.88f, 1)));
    return thing;
}

// A leaf or a petal is large there, so there are never more than two: the wind takes one along the upper edge and one along the lower one, each time
// on another way, and turns them over and over.
Passing fallen(int which, float time) {
    constexpr float kRound = 6.2832f;
    const float ways = time / (250 + 70 * chance(which)) + chance(which + 40), life = part_after(ways);
    const int own = 3 + which + kFallen * (static_cast<int>(ways) % 90);
    const float a = chance(own), b = chance(own + 200), c = chance(own + 400);
    Passing thing;
    thing.across = 1.1f - 1.2f * life;
    thing.down = (which == 0 ? 0.0f : 0.80f) + 0.08f * a + 0.12f * life + 0.02f * std::sin(time * 0.035f + a * 40);
    thing.size = 0.030f + 0.014f * b;
    thing.turn = kRound * c + time * (0.008f + 0.008f * a);
    thing.light = 0.90f + 0.15f * c;
    thing.much = 0.80f;
    thing.faces = std::cos(time * (0.022f + 0.012f * b) + kRound * a);
    return thing;
}

}  // namespace

void Fringe::draw(const Now& now, float x, float y, const Rectangle& to) {
    // Around a dark room it is dim, or it would be the lightest thing there. Slowly, because a warp leads from one into another below it.
    constexpr float kDim = 0.42f;
    const Stage::Edges& edges = now.edges;
    if (edges.much <= 0.004f) {
        open_ = -1;
        return;
    }
    const float open = now.lighting.open();
    const float pace = 0.03f * static_cast<float>(now.passed);
    open_ = open_ < 0 ? open : std::clamp(open, open_ - pace, open_ + pace);
    const Graphics::Settings before = graphics_.settings();
    const Colour mist = lit(both(light_of(air_of(edges.area, now.lighting.snows()).mist), edges.light), edges.shine) * (kDim + (1 - kDim) * open_);
    graphics_.set_matrix(Graphics::kWorld, {});
    graphics_.set_blending(true);
    graphics_.set_blend_factors(2, 6, 1, 2);
    graphics_.set_shader(shaders_[ShaderSet::kFringe]);
    put(graphics_, "Mist", {mist.red, mist.green, mist.blue, edges.much});
    put(graphics_, "Around", {x, y, edges.closes, edges.whirls});
    put(graphics_, "Bars", {now.beside ? 1.0f : 0.0f, now.above ? 1.0f : 0.0f});
    put(graphics_, "Time", now.time);
    put_texture(graphics_, "Noise", shaders_.pattern(ShaderSet::kNoise), Graphics::kFiltered | Graphics::kRepeated);
    put_picture(graphics_, graphics_.plain().texture, to, shaders_.quality() == Quality::kSmallest ? kNet : 1);
    draw_things(now, to);
    graphics_.set_shader(-1);
    graphics_.set_settings(before);
}

void Fringe::draw_things(const Now& now, const Rectangle& to) {
    const Stage::Edges& edges = now.edges;
    const TiltedCamera& camera = now.camera;
    const Air& air = air_of(edges.area, now.lighting.snows());
    const bool falls = air.what == Air::kLeaf || air.what == Air::kPetal, glows = air.what == Air::kMote || air.what == Air::kEmber;
    const Colour own = both(light_of(air.colour), edges.light);
    const float width = to.right - to.left, height = to.bottom - to.top;
    const int count = falls ? kFallen : kRisen;
    graphics_.set_shader(shaders_[ShaderSet::kFringeThing]);
    put(graphics_, "Kind", {air.what == Air::kLeaf ? 0.0f : falls ? 1.0f : glows ? 3.0f : 2.0f, falls ? 0.92f : glows ? 0.10f : 0.35f});
    put(graphics_, "Own", own);
    Vertex* corner = graphics_.quads(count, graphics_.plain().texture);
    for (int i = 0; i < count; i++) {
        const Passing thing = falls ? fallen(i, now.time) : risen(i, glows, now.time);
        const float x = thing.across * 2 - 1, y = thing.down * 2 - 1, far = x * x * x * x + y * y * y * y;
        const double behind_x = camera.x + camera.width() * static_cast<double>(thing.across);
        const double behind_y = camera.north() + (camera.south() - camera.north()) * static_cast<double>(thing.down);
        const float ends = std::max(now.beside ? std::fabs(x) : 0, now.above ? std::fabs(y) : 0);
        const float shown = now.lighting.shown_at(behind_x, behind_y) * (1 - softly(part_of(ends, 0.78f, 0.92f)));
        const float there = shown * thing.much * (falls ? softly(part_of(edges.much, 0, 0.4f)) : edges.much * softly(part_of(far, 0.22f, 0.85f)));
        const float cosine = std::cos(thing.turn) * thing.size * height, sine = std::sin(thing.turn) * thing.size * height;
        const uint32_t looks = packed({thing.light * 0.5f, thing.faces * 0.5f + 0.5f, 0}, there);
        const float middle_x = to.left + thing.across * width, middle_y = to.top + thing.down * height;
        for (int k = 0; k < 4; k++) {
            const float u = k == 1 || k == 2 ? 1.0f : 0.0f, v = k >= 2 ? 1.0f : 0.0f, along = u * 2 - 1, beside = v * 2 - 1;
            *corner++ = {middle_x + along * cosine - beside * sine, middle_y + along * sine + beside * cosine, looks, u, v};
        }
    }
}

}  // namespace beyond
