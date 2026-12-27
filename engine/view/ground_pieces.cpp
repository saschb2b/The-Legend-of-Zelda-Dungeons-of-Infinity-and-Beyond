#include "view/ground_pieces.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"

namespace beyond {

namespace {

using Style = GroundStyle;

// From a place in a piece to its nearest edge
float edge_at(float x, float y) { return std::min(std::min(x, GroundPieces::kSide - x), std::min(y, GroundPieces::kSide - y)); }

// Plates of cool steel between black rails, and zigzags across them: a black gap between two edges that are worn light. So one sees at once that this is
// no ordinary floor, and the points of its lines say where it goes. All is even across the way, or the pattern would not fit after a step.
GroundTexel shade_belt(float along, float aside) {
    constexpr float kRail = 1, kTooth = 8, kSharp = 3, kFirst = 5.5f, kSteep = 0.8f;  // as they are drawn
    const float edge = std::min(aside, GroundPieces::kSide - aside), on = soft_step(kRail - 0.15f, kRail + 0.35f, edge);
    const float tooth = std::fabs(aside / kTooth - std::floor(aside / kTooth) - 0.5f) * 2, steps = (along + kSharp * tooth - kFirst) / GroundPieces::kStep;
    const float off = std::fabs(steps - std::round(steps)) * GroundPieces::kStep * kSteep;  // from the middle of a gap
    const float gap = 1 - soft_step(0.35f, 0.70f, off), worn = bell((off - 1.0f) / 0.85f);
    GroundTexel texel;
    texel.paint(mixed(mixed(0x565a70, 0xb2b7cc, worn), 0x07080a, std::max(gap, 1 - on)), 1 + 0.10f * bell((edge - kRail - 0.5f) / 0.6f));
    // Each lies like a flat cushion between its gaps.
    texel.high = 0.42f - 0.95f * gap - 0.55f * (1 - on) - 0.22f * bell(off / 1.8f) - 0.12f * bell((edge - kRail) / 1.2f);
    texel.metal = 0.40f * on * (1 - gap);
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

// Rings of gold in a plate of rose, one in the other, with a dark one between each two, and light that runs outwards along them.
GroundTexel shade_warp(const GroundPlace& here, float x, float y) {
    const float edge = edge_at(x, y), inside = soft_step(1.3f, 1.9f, edge), ring = GroundPieces::far(x, y) / GroundPieces::kRing;
    // How far it is from the middle of the next gold ring and of the next dark one
    const float dark = std::fabs(ring - std::round(ring)) * GroundPieces::kRing * 0.7071f, gold = 0.5f * GroundPieces::kRing * 0.7071f - dark;
    const float line = (1 - soft_step(0.30f, 0.62f, gold)) * inside, beside = bell(gold / 2.2f) * inside;
    GroundTexel texel = shade_plate(here, edge, mixed(0x37302f, 0x94605e, inside));
    texel.cover(0x5a2a2c, (1 - soft_step(0.18f, 0.48f, dark)) * inside);
    texel.high += 0.20f * line - 0.16f * bell((gold - 0.85f) / 0.35f) * inside;
    texel.cover(0xd8a01c, line);
    texel.gloss += (0.6f - texel.gloss) * line;
    texel.glow = std::max(line, 0.30f * beside);
    return texel;
}

// The tops of blocks that have sunk into the floor: one smooth plate, however long it is. Their picture is the game's.
GroundTexel shade_sunk(const GroundPlace& here) {
    GroundTexel texel;
    texel.high = 0.04f * here.fine;
    texel.gloss = 0.30f;
    texel.paint(0x8f8f96, 1 + 0.04f * here.fine);
    return texel;
}

}  // namespace

GroundPlan GroundPieces::plan() {
    constexpr int kTiles = kSide / kTile;
    GroundPlan plan;
    plan.columns = kCount * kTiles;
    plan.rows = kTiles;
    plan.number = plan.whole = 1;
    plan.drawn.assign(static_cast<size_t>(plan.width() * plan.height()), 0xff000000);
    plan.grounds.resize(plan.drawn.size());
    for (size_t at = 0; at < plan.grounds.size(); at++) plan.grounds[at] = static_cast<uint8_t>(Style::kPieces + at % static_cast<size_t>(plan.width()) / kSide);
    for (int kind = Style::kPieces; kind < Style::kPieces + kCount; kind++) plan.kinds[static_cast<size_t>(kind)].is_there = true;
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
        case Style::kSunk: return shade_sunk(here);
        default: return shade_switch(here, x, y, ground == Style::kSwitchDown);
    }
}

}  // namespace beyond
