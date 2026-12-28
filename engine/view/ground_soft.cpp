#include "view/ground_soft.h"

#include <algorithm>
#include <cmath>

#include "view/ground_snow.h"

namespace beyond {

namespace {
constexpr int kLarge = 100;          // the numbers of the larger pebbles in earth,
constexpr float kLargeOnes = 0.7f;   // and how many of all are such
}  // namespace

// Its surface in ripples, whose crests run as the game has drawn them, and lie flat where one walks.
GroundTexel shade_sand(const GroundPlace& here) {
    constexpr float kAcross = 0.4472f, kDown = 0.8944f, kLong = 7.6f;
    const GroundStyle::Earth& sand = style_of(GroundStyle::kDunes).earth;
    const float along = here.far_x * kAcross + here.far_y * kDown + 5.0f * here.warp + 0.7f * here.wide;
    const float turn = along / kLong + 8, part = turn - static_cast<float>(static_cast<int>(turn));
    const float wave = part < 0.70f ? soft_step(0, 0.70f, part) : 1 - soft_step(0.70f, 1.0f, part);
    // Where it lies in a heap it has slid down and is smooth.
    const float heaped = soft_step(2.4f, 6.5f, here.rise), much = std::clamp((0.72f + 0.50f * here.blotch) * (1 - 0.70f * here.walked) * (1 - 0.85f * heaped), 0.10f, 1.0f);
    GroundTexel texel;
    texel.high = 0.05f + 0.86f * (wave - 0.5f) * much + 0.10f * here.wide + 0.05f * here.rough + 0.035f * here.fine;
    texel.gloss = here.fine > 1.05f ? 0.35f : 0.05f;
    // In a room full of fires light comes from everywhere. The far side of a ripple and of a heap is a little darker by itself.
    const float far_side = bell((part - 0.86f) / 0.20f), lean = std::clamp(here.lean, -0.7f, 0.7f);
    texel.paint(mixed(sand.dark, sand.light, 0.45f + 0.35f * here.blotch + 0.3f * (wave - 0.5f) + 0.5f * heaped + 0.5f * lean),
                1 + (0.10f * (wave - 0.5f) - 0.15f * far_side) * much + 0.045f * here.fine + 0.03f * here.rough + 0.04f * here.blotch + 0.30f * lean);
    return texel;
}

float drift_at(const GroundPlace& here) { return 0.50f * here.blotch + 0.30f * here.warp + 0.22f * here.wide + 0.10f * here.rough + 0.42f * (here.rise - 0.6f); }

namespace {

void lay_sand(const GroundPlace& here, float pale, float much, GroundTexel& texel) {
    const GroundTexel sand = shade_sand(here);
    // So thin it has less colour than a dune.
    texel.cover(mixed({sand.red, sand.green, sand.blue}, 0x8d877a, pale), much);
    texel.gloss += (sand.gloss - texel.gloss) * much;
    texel.metal *= 1 - much;
    texel.high += -0.35f + (sand.high - texel.high + 0.35f) * much;
}

}  // namespace

void blow_sand(const GroundPlace& here, GroundTexel& texel, float less, float pale) {
    lay_sand(here, pale, soft_step(-0.14f, 0.10f, drift_at(here) - less - texel.high), texel);
}

void blow_sand_on(const GroundPlace& here, GroundTexel& texel, float less, float pale, float plane, float inside) {
    constexpr float kThin = 0.75f, kFades = 0.06f, kSoft = 0.45f;
    const float in_joint = soft_step(-0.14f, 0.10f, drift_at(here) - less + plane - texel.high);
    // Neither the relief of the stone nor most of its own noise: from both it would get fingers, like something that somebody has spilled.
    const float drift = 0.50f * here.blotch + 0.30f * here.warp + 0.05f * here.fine + 0.42f * (here.rise - 0.6f);
    const float on_top = kThin * soft_step(-kSoft, kSoft, drift - less - kFades * inside);
    lay_sand(here, pale, in_joint + (on_top - in_joint) * soft_step(0, 1.6f, inside), texel);
}

float loose_at(const GroundStyle& style, const GroundTexel& texel) {
    const bool is_snow = texel.soft > 0.5f;
    const float keeps = is_snow ? GroundSnow::kKeeps : style.keeps;
    if (keeps <= 0) return 0;
    // Slabs with sand on them are no sand themselves. If their dull places were taken for it, each would have an edge where the shine ends.
    const float lies = style.sandy && !is_snow ? soft_step(0.30f, 0.70f, 1 - texel.bare) : 1.0f, loose = keeps * lies * (1 - soft_step(0.10f, 0.25f, texel.gloss));
    return loose > keeps / 2 ? loose : 0.0f;
}

// Loose crumbs and clods between them, soft all of them.
GroundTexel shade_soil(const GroundPlace& here, const GroundStyle& style) {
    GroundTexel texel;
    texel.gloss = 0.04f;
    float high = 0, light = 0;
    const auto add = [&](float size, float often, float tall, int which, float aside) {
        const Lump lump = find_lump(here.at_x + aside + 0.5f * here.rough + 0.6f * here.wide, here.at_y + aside + 0.4f * here.fine - 0.5f * here.rough, size, often, which);
        if (lump.in <= 0) return;
        const float top = tall * (0.5f + 0.5f * lump.own) * soft_step(0, 0.7f, lump.in);
        light += (0.12f * (lump.own - 0.3f) - light) * soft_step(0, 0.4f, lump.in);
        high = std::max(high, top) + 0.25f * std::min(high, top);
    };
    add(3.4f, 0.70f, 0.30f, 60, 0);
    add(5.6f, 0.55f, 0.48f, 70, 2.3f);
    add(8.8f, 0.45f, 0.70f, 80, 5.1f);
    texel.high = -0.12f + high + 0.12f * here.rough + 0.08f * here.fine + 0.12f * here.blotch;
    // What lies low is damp.
    texel.paint(mixed(style.earth.dark, style.earth.light, 0.28f + 0.32f * high + light + 0.13f * here.rough + 0.10f * here.fine + 0.14f * here.blotch), 1);
    return texel;
}

// Trodden hard. A path outdoors lies lower than what is beside it, with the tracks of wheels along both sides that come and go.
GroundTexel shade_path(const GroundPlace& here, const GroundStyle& style) {
    const GroundStyle::Earth& earth = style.earth;
    const float track = earth.tracks * bell((here.path - 9.5f + 1.2f * here.warp) / 2.6f) * soft_step(-0.5f, 0.3f, here.blotch + 0.4f * here.wide);
    const float middle = style.outdoors ? soft_step(8, 15, here.path) : here.walked, dirt = style.outdoors ? 0.0f : here.dirt();
    GroundTexel texel;
    texel.high = (style.outdoors ? -0.50f : -0.05f) - 0.24f * track + earth.rough * (0.12f * here.wide * (1 - 0.6f * track) + 0.08f * here.rough) * (1 - 0.6f * here.walked) + 0.05f * here.fine + 0.08f * middle;
    texel.gloss = 0.05f + 0.10f * track + (style.outdoors ? 0.0f : 0.10f * here.walked);
    texel.paint(mixed(earth.dark, earth.light, 0.55f + 0.30f * here.blotch + 0.15f * middle - 0.25f * track - 0.35f * dirt),
                1 + earth.rough * (0.05f * here.wide + 0.04f * here.rough) + 0.04f * here.fine + 0.06f * here.blotch - 0.09f * track);
    if (earth.pebbles > 0) add_pebbles(here, earth.pebbles * (1 - 0.8f * here.walked) * (1 + 0.6f * here.blotch), earth.light, mixed(earth.light, 0xb0a594, 0.35f), texel);
    if (earth.gravel > 0) add_gravel(here, earth, texel);
    return texel;
}

void add_pebbles(const GroundPlace& here, float often, const Paint& dark, const Paint& light, GroundTexel& texel) {
    const auto add = [&](float size, float part, float high, int which) {
        const Lump lump = find_lump(here.at_x, here.at_y, size, part, which);
        if (lump.in <= -0.4f) return;
        if (lump.in <= 0) return texel.darken(1 - 0.18f * soft_step(-0.4f, 0, lump.in));  // its shadow
        texel.cover(mixed(dark, light, lump.own + 0.2f * here.rough), 0.85f * soft_step(0, 0.2f, lump.in));
        texel.high += high * std::sqrt(std::min(lump.in * 1.5f, 1.0f));
        texel.gloss = 0.12f;
    };
    add(3.1f, often * 1.4f, 0.26f, 90);
    add(EarthPebble::kSquare, often * kLargeOnes, 0.46f, kLarge);
}

float often_outdoors(float path, float blotch) { return 0.012f + soft_step(-14, 5, path) * (0.03f + 0.07f * std::max(blotch, 0.0f)); }

EarthPebble pebble_in(int column, int row, float often) {
    const auto roll = [&](int other) { return static_cast<float>(chance(column, row, kLarge + other)); };
    if (roll(0) >= often * kLargeOnes) return {};
    // As find_lump() lays it
    const float radius = 0.20f + 0.24f * roll(1), reach = radius * 1.12f;
    const auto middle = [&](int at, int which) { return (static_cast<float>(at) + reach + (1 - 2 * reach) * roll(which)) * EarthPebble::kSquare; };
    return {middle(column, 2), middle(row, 3), radius * EarthPebble::kSquare};
}

// Chips of rock in heaps and hollows, the small ones in between, with a piece of coal here and there. Feet push them aside.
void add_gravel(const GroundPlace& here, const GroundStyle::Earth& earth, GroundTexel& texel) {
    constexpr Paint kCoal = 0x1c1a1c;
    const float much = earth.gravel * soft_step(-0.75f, 0.85f, here.blotch + 0.5f * here.warp + 0.9f * here.dirt() - 0.9f * here.walked + 0.25f * here.wide);
    // Their grid is turned, or one would see its rows.
    const float right = here.at_x * 0.8387f + here.at_y * 0.5446f + 2.0f * here.warp, below = here.at_y * 0.8387f - here.at_x * 0.5446f + 4096;
    const auto add = [&](float size, float often, float high, int which) {
        const float across = right / size + 8, down = below / size;
        const int column = static_cast<int>(across), row = static_cast<int>(down);
        const auto roll = [&](int other) { return static_cast<float>(chance(column, row, which + other)); };
        if (roll(0) >= often * much) return;
        // Four pairs of sides around its middle, turned some way
        const float radius = 0.24f + 0.20f * roll(1), reach = radius * 1.2f, x = across - static_cast<float>(column) - reach - (1 - 2 * reach) * roll(2), y = down - static_cast<float>(row) - reach - (1 - 2 * reach) * roll(3);
        const float cosine = 2 * roll(4) - 1, sine = std::sqrt(1 - cosine * cosine), along = x * cosine + y * sine, aside = (y * cosine - x * sine) * (1.05f + 0.6f * roll(5));
        const float in = 1 - std::max({std::fabs(along), std::fabs(aside), 0.74f * std::fabs(along + aside), (0.72f + 0.2f * roll(6)) * std::fabs(along - aside)}) / radius;
        if (in <= -0.45f) return;
        if (in <= 0) return texel.darken(1 - 0.24f * soft_step(-0.45f, 0, in));
        const bool is_coal = roll(7) < 0.13f;
        // Its top leans to one side.
        const float lean = (along * (roll(8) - 0.5f) + aside * (roll(9) - 0.5f)) / radius;
        texel.cover(is_coal ? kCoal : mixed(earth.light, 0xa59483, 0.35f * roll(10) - 0.10f), soft_step(0, 0.16f, in));
        texel.darken(1 + 0.30f * lean + 0.05f * here.rough);
        texel.high = std::max(texel.high, 0.0f) + high * (std::min(in * 2.4f, 1.0f) + 0.6f * lean);
        texel.gloss = is_coal ? 0.55f : 0.10f;
    };
    add(2.9f, 0.60f, 0.22f, 110);
    add(4.3f, 0.60f, 0.36f, 130);
    add(6.8f, 0.36f, 0.55f, 150);
}

}  // namespace beyond
