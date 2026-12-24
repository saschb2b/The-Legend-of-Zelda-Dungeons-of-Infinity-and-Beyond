#include "view/ground_pieces.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"

namespace beyond {

namespace {

using Style = GroundStyle;

// From a place in a piece to its nearest edge
float edge_at(float x, float y) { return std::min(std::min(x, GroundPieces::kSide - x), std::min(y, GroundPieces::kSide - y)); }

// Slats of dark iron between two rails. Each has the form of two arrows, and lies over the next one like a scale, so their edges point where it
// goes. All is even across the way, or the pattern would not fit after a step.
GroundTexel shade_belt(float along, float aside) {
    constexpr float kRail = 1.0f, kSlot = 1.5f, kTooth = 7, kSharp = 2.7f, kGroove = 1.25f;
    const float edge = std::min(aside, GroundPieces::kSide - aside);
    GroundTexel texel;
    if (edge < kSlot) {
        const float rail = 1 - soft_step(kRail - 0.3f, kRail, edge);
        texel.metal = 0.5f * rail;
        texel.high = -0.55f + rail * (0.80f + 0.18f * (1 - square(edge / kRail)));
        texel.paint(mixed(0x17161c, 0x75737f, rail), 1);
        return texel;
    }
    const float across = (aside - 1) / kTooth, tooth = std::fabs(across - std::floor(across) - 0.5f) * 2;
    const float steps = (along + kSharp * tooth) / GroundPieces::kStep, behind = (1 - steps + std::floor(steps)) * GroundPieces::kStep;
    const float slat = 1 - soft_step(GroundPieces::kStep - kGroove, GroundPieces::kStep - kGroove + 0.5f, behind);
    texel.high = -0.62f + slat * (1.05f - 0.055f * behind - 0.20f * square(std::max(1 - behind / 0.7f, 0.0f)));
    texel.metal = 0.45f * slat;
    const float rim = bell((behind - 0.55f) / 0.75f);
    texel.paint(mixed(mixed(0x131218, 0x4f4d5c, slat), 0x8e8b9c, 0.65f * rim * slat), 1 - 0.18f * soft_step(3.5f, 7, behind) * slat);
    return texel;
}

GroundTexel shade_plate(const GroundPlace& here, float edge, const Paint& colour) {
    constexpr float kSeam = 0.7f, kBevel = 0.9f;
    GroundTexel texel;
    const float in = std::clamp((edge - kSeam) / kBevel, 0.0f, 1.0f), seam = 1 - soft_step(kSeam - 0.3f, kSeam + 0.1f, edge);
    texel.high = 0.22f - 0.34f * square(1 - in) - 0.45f * seam + 0.05f * here.wide + 0.03f * here.rough;
    texel.gloss = 0.30f + 0.08f * here.wide;
    texel.paint(mixed(colour, 0x1c1a20, 0.85f * seam), (1 + 0.10f * bell((edge - kSeam - 0.6f) / 0.6f)) * (1 + 0.05f * here.wide + 0.04f * here.rough + 0.03f * here.fine));
    return texel;
}

// A knob of brass on a plate of stone. Under a foot it goes down until it is level with that.
GroundTexel shade_switch(const GroundPlace& here, float x, float y, bool is_down) {
    constexpr float kRound = 4.7f, kGap = 0.9f;
    GroundTexel texel = shade_plate(here, edge_at(x, y), 0x86847e);
    const float across = x - 8, down = y - 8, off = std::sqrt(across * across + down * down);
    if (!is_down) texel.darken(1 - 0.45f * (1 - soft_step(kRound, kRound + 2.4f, std::hypot(across - 0.9f, down - 1.1f))));  // its shadow
    if (off > kRound + kGap) return texel;
    if (off > kRound) {
        const float slot = bell((off - kRound - kGap / 2) / (kGap / 2 + 0.25f));
        texel.high -= 0.55f * slot;
        texel.darken(1 - 0.75f * slot);
        return texel;
    }
    const float in = 1 - square(off / kRound), rim = bell((off - 3.3f) / 0.55f);
    GroundTexel knob;
    knob.high = is_down ? -0.30f + 0.10f * std::sqrt(in) : 0.05f + 1.05f * std::sqrt(in) - 0.10f * rim;
    knob.gloss = is_down ? 0.45f : 0.75f;
    knob.metal = 0.9f;
    knob.paint(is_down ? Paint(0x7d6237) : Paint(0xc79a48), (1 - 0.14f * rim) * (1 + 0.05f * here.rough + 0.03f * here.fine));
    // The edge of the hole that it lies in throws its shade on it.
    if (is_down) knob.darken(1 - 0.45f * soft_step(kRound - 1.8f, kRound, off) * soft_step(-1, 2.5f, -(across + down) * 0.7071f));
    texel.mix(knob, 1 - soft_step(kRound - 0.35f, kRound, off));
    return texel;
}

// Rings of gold in dark stone, one in the other, along which light runs outwards.
GroundTexel shade_warp(const GroundPlace& here, float x, float y) {
    const float edge = edge_at(x, y), far = GroundPieces::far(x, y), ring = far / GroundPieces::kRing;
    GroundTexel texel = shade_plate(here, edge, 0x5b4244);
    const float off = std::fabs(ring - std::floor(ring) - 0.5f) * GroundPieces::kRing * 0.7071f, inside = soft_step(1.7f, 2.3f, edge);
    const float line = (1 - soft_step(0.50f, 0.85f, off)) * inside, beside = bell(off / 2.2f) * inside;
    texel.high += 0.20f * line - 0.16f * bell((off - 1.0f) / 0.4f) * inside;
    texel.cover(0xc08a3e, line);
    texel.gloss += (0.6f - texel.gloss) * line;
    texel.glow = std::max(line, 0.30f * beside);
    return texel;
}

}  // namespace

GroundPlan GroundPieces::plan() {
    constexpr int kTiles = kSide / kTile;
    GroundPlan plan;
    plan.columns = kCount * kTiles;
    plan.rows = kTiles;
    plan.number = 1;
    plan.drawn.assign(static_cast<size_t>(plan.width() * plan.height()), 0xff000000);
    plan.grounds.resize(plan.drawn.size());
    for (size_t at = 0; at < plan.grounds.size(); at++) plan.grounds[at] = static_cast<uint8_t>(Style::kPieces + at % static_cast<size_t>(plan.width()) / kSide);
    plan.bare.assign(static_cast<size_t>(plan.columns * plan.rows), 1);
    plan.most = plan.bare;
    plan.walls.assign(static_cast<size_t>((plan.columns + 2) * (plan.rows + 2)), 0);
    plan.ways = plan.walls;
    return plan;
}

GroundTexel shade_piece(const GroundPlace& here, uint8_t ground) {
    const float x = here.at_x - GroundPieces::kSide * static_cast<float>(ground - Style::kPieces), y = here.at_y;
    switch (ground) {
        case Style::kUpward: return shade_belt(-y, x);
        case Style::kDownward: return shade_belt(y, x);
        case Style::kLeftward: return shade_belt(-x, y);
        case Style::kRightward: return shade_belt(x, y);
        case Style::kWarp: return shade_warp(here, x, y);
        default: return shade_switch(here, x, y, ground == Style::kSwitchDown);
    }
}

}  // namespace beyond
