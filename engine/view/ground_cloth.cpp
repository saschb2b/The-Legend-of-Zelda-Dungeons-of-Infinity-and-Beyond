#include "view/ground_cloth.h"

#include <algorithm>
#include <cmath>

#include "view/arcade_carpet.h"
#include "view/cells.h"
#include "view/ground.h"

namespace beyond {

namespace {

// A rug with loose ends is not nailed down. Feet have pushed it, so low waves run across it in places, and at one end of it a longer one has stayed.
struct Ruck {
    float high = 0, slope = 0;  // the second towards the light
};
Ruck ruck_at(const GroundPlace& here) {
    constexpr float kWave = 2 * 3.14159265f / 19, kAcross = 0.88f, kDown = 0.47f;
    const float along = (kAcross * here.at_x + kDown * here.at_y + 7 * here.warp) * kWave, much = soft_step(-0.10f, 0.55f, here.blotch) * soft_step(0, 9, here.cloth);
    return {0.34f * much * std::sin(along), 0.34f * much * std::cos(along)};
}

}  // namespace

// A pile that lies one way and has been stroked the other way in places
GroundTexel shade_cloth(const GroundPlace& here, const Grit& grit, const GroundStyle& style, float ornament) {
    const GroundStyle::Weave& weave = style.weave;
    const bool is_hem = style.sort == GroundStyle::kHem;
    const float pile = *grit.row(Grit::kRough, here.x + here.y, here.y / 2), hair = *grit.row(Grit::kFine, here.x + here.y / 2, here.y);
    const float stroked = soft_step(-0.15f, 0.15f, here.blotch + 0.5f * here.warp);
    GroundTexel texel;
    Paint colour = is_hem ? weave.hem : weave.cloth;
    float bright = 1 + 0.06f * pile + 0.05f * hair + 0.09f * (1 - 0.6f * weave.woven) * (stroked - 0.5f) + 0.05f * here.walked;
    texel.high = 0.30f + 0.07f * pile + 0.05f * hair - 0.12f * here.walked;
    if (weave.woven > 0) {
        // Every thread is a pixel wide, lies over one and goes under the next, and is round.
        const float x = 2 * (here.at_x - static_cast<float>(here.column)) - 1, y = 2 * (here.at_y - static_cast<float>(here.row)) - 1;
        const bool is_over = (here.column + here.row) & 1;
        const float across = is_over ? y : x, along = is_over ? x : y, round = (1 - 0.75f * across * across) * (1 - 0.35f * along * along);
        bright *= 1 + weave.woven * (0.30f * (round - 0.66f) + (is_over ? 0.02f : -0.02f));
        texel.high += weave.woven * 0.16f * (round - 0.66f);
    }
    if (weave.fringe) {
        const Ruck ruck = ruck_at(here);
        texel.high += ruck.high;
        bright *= 1 + 0.22f * ruck.slope + 0.14f * std::min(ruck.high, 0.0f);
    }
    texel.gloss = 0.05f;
    if (is_hem && !weave.shines) {
        // The drawing's ornament, as a thicker thread
        const float much = soft_step(0.38f, 0.60f, ornament);
        colour = mixed(colour, weave.thread, much * 0.8f);
        texel.high += 0.10f * much;
        texel.gloss += 0.10f * much;
    }
    const auto cord = [&](float off) {
        if (std::fabs(off) >= 1.25f) return;
        const float much = 1 - soft_step(0.85f, 1.25f, std::fabs(off)), twist = std::sin((here.at_x + here.at_y) * 3.4f + off * 0.8f);
        colour = mixed(colour, mixed(mixed(weave.cord, 0x201c18, 0.15f), mixed(weave.cord, 0xe6d8b8, weave.metal > 0 ? 0.18f : 0.05f), 0.5f + 0.5f * twist), much);
        texel.high += much * (0.22f * std::sqrt(std::max(1 - off * off, 0.0f)) + 0.07f * twist);
        texel.gloss += ((weave.metal > 0 ? 0.45f : 0.10f) - texel.gloss) * much;
        texel.metal += (weave.metal - texel.metal) * much;
    };
    // The edge is as round as a finger.
    const float round = std::clamp(here.cloth / 1.1f, 0.0f, 1.0f);
    texel.high -= 0.55f * square(1 - round);
    bright *= 0.70f + 0.30f * round;
    cord((here.inner + 0.55f) / 0.55f);
    cord((here.cloth - 1.05f) / 0.62f);
    texel.paint(colour, bright);
    if (weave.shines && is_hem) sew_beads(here, texel);
    if (weave.shines && !is_hem && here.carpet) here.carpet->sew(here, texel);
    return texel;
}

void soak_hem(const GroundPlace& here, const GroundPlan& ground, GroundTexel& texel) {
    const int column = here.column / kTile, row = here.row / kTile;
    const auto wet = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < ground.columns && y < ground.rows && ground.puddles[static_cast<size_t>(y * ground.columns + x)];
    };
    const float x = here.at_x - static_cast<float>(column * kTile), y = here.at_y - static_cast<float>(row * kTile);
    float far = kTile;
    if (wet(column - 1, row)) far = std::min(far, x);
    if (wet(column + 1, row)) far = std::min(far, kTile - x);
    if (wet(column, row - 1)) far = std::min(far, y);
    if (wet(column, row + 1)) far = std::min(far, kTile - y);
    if (far >= kTile) return;
    const float edge = 4.7f + 2.4f * here.wide + 1.2f * here.rough + 0.6f * here.fine;
    const float soaked = 1 - soft_step(edge - 1.8f, edge + 0.8f, far);
    texel.darken(1 - 0.50f * soaked);
    texel.gloss += 0.28f * soaked;
}

void add_fringe(const GroundPlace& here, const GroundStyle& style, GroundTexel& texel) {
    constexpr float kEach = 1.0f;
    const float out = -here.cloth, at = here.at_x / kEach + 0.25f * here.wide * out;
    const int number = static_cast<int>(at);
    const float own = static_cast<float>(chance(number, static_cast<int>(here.at_y) / 8, 31)), length = kTassel * (0.55f + 0.45f * own);
    const float off = std::fabs(at - static_cast<float>(number) - 0.5f + 0.14f * (own - 0.5f) * out), much = (1 - soft_step(0.24f, 0.42f, off)) * (1 - soft_step(length - 0.4f, length, out));
    texel.darken(1 - 0.25f * (1 - soft_step(length - 0.2f, length + 0.5f, out)));
    texel.cover(mixed(mixed(style.weave.cord, 0xe6d8b8, 0.30f), style.weave.thread, own), 0.9f * much);
    texel.high += 0.22f * much;
    texel.gloss *= 1 - much;
}

namespace {

struct Piece {
    Paint colour;
    float high, gloss, metal;
};
// What they are set in, the frames and the pieces: their colours on the game's sheet for the upper floor and for the lower one, and what they are here.
// One knows some floors by their border. Here it lies in the shade of the walls, which the game does not have, so its paint is lighter than there.
struct Kerb {
    uint32_t bright[kKerbPieces], dark[kKerbPieces];
    Piece pieces[kKerbPieces];
    float joints = 1;  // how much of what is drawn dark is left. The rest belongs to the frames
};
constexpr Kerb kAreaKerbs[GroundStyle::kAreas] = {
    // Red stones in frames of the walls' own stone, as flush and as smooth as the slate beside them
    {{0x292910, 0x847329, 0x733939}, {0x292910, 0x524a21, 0x4a1818}, {{0x35301b, -0.05f, 0.25f, 0}, {0x907d34, 0.02f, 0.58f, 0}, {0x7f3f3c, 0.02f, 0.58f, 0}}, 0.40f},
    // Rust brown ones in slate
    {{0x1b1b2d, 0x52497b, 0x6b4939}, {0x181828, 0x383058, 0x523021}, {{0x1c1c28, -0.42f, 0.10f, 0}, {0x635a8a, 0.14f, 0.26f, 0}, {0x9c5a3c, 0.06f, 0.20f, 0}}},
    // Green ones in frames of grey stone, as flush and as dull as the cobbles beside them
    {{0x202020, 0x505060, 0x306030}, {0x202020, 0x404048, 0x0e3e0e}, {{0x212224, -0.10f, 0.06f, 0}, {0x5a5c6c, 0.03f, 0.30f, 0}, {0x3f7a41, 0.02f, 0.14f, 0}}, 0.6f},
    // A chain of bones
    {{0x181818, 0x686868, 0x4c5a4c}, {0x181818, 0x404040, 0x313f31}, {{0x1e1f1c, -0.34f, 0.04f, 0}, {0x89867a, 0.14f, 0.20f, 0}, {0x566454, 0.02f, 0.12f, 0}}},
    // A cord on brown stone
    {{0x181828, 0x504878, 0x403020}, {0x181828, 0x383058, 0x312519}, {{0x1a1b26, -0.36f, 0.30f, 0}, {0x5e5688, 0.14f, 0.45f, 0}, {0x5a4430, 0.04f, 0.30f, 0}}},
    // Wood
    {{0x212121, 0x6b4a31, 0x5a3931}, {0x212121, 0x4a3121, 0x4a3129}, {{0x221a15, -0.30f, 0.04f, 0}, {0x805a39, 0.10f, 0.26f, 0}, {0x744a33, 0.05f, 0.20f, 0}}},
    // A zigzag of clay on petrol tiles
    {{0x181818, 0x7b5a52, 0x396363}, {0x181818, 0x5a314a, 0x294a4a}, {{0x1f1e1d, -0.30f, 0.03f, 0}, {0x9a6d60, 0.14f, 0.24f, 0}, {0x3e7270, 0.06f, 0.58f, 0}}},
    // A green key on violet stone
    {{0x181818, 0x42734a, 0x525273}, {0x181818, 0x315231, 0x39395a}, {{0x1d1e1e, -0.32f, 0.03f, 0}, {0x4d8155, 0.12f, 0.24f, 0}, {0x5e5e84, 0.02f, 0.18f, 0}}},
    // Sage glaze with a line of blue glass
    {{0x1c2260, 0x4850d0, 0x6c826c}, {0x1c2260, 0x2f37a5, 0x3f533f}, {{0x222a58, -0.25f, 0.30f, 0}, {0x4f5cc8, 0.10f, 0.95f, 0}, {0x7d957d, 0.06f, 0.84f, 0}}},
    // A chain on jade
    {{0x312018, 0x524131, 0x478566}, {0x312018, 0x423021, 0x3c7056}, {{0x2a1d16, -0.34f, 0.04f, 0}, {0x6e543c, 0.12f, 0.40f, 0.3f}, {0x4b8c69, 0.05f, 0.50f, 0}}},
    // An iron chain on dark red stone
    {{0x171717, 0x525152, 0x683030}, {0x171717, 0x292829, 0x460e0e}, {{0x18181a, -0.34f, 0.10f, 0}, {0x666468, 0.12f, 0.50f, 0.6f}, {0x783838, 0.04f, 0.36f, 0}}},
    // A line of silver on red marble
    {{0x171717, 0x525152, 0x683030}, {0x171717, 0x292829, 0x460e0e}, {{0x19181b, -0.26f, 0.40f, 0}, {0x86848c, 0.10f, 0.80f, 0.8f}, {0x7d3a3b, 0.04f, 0.85f, 0}}},
};

}  // namespace

uint8_t kerb_piece(int area, uint32_t drawn) {
    const Kerb& kerb = kAreaKerbs[area];
    int least = 1 << 30;
    uint8_t found = 0;
    for (uint8_t piece = 0; piece < kKerbPieces; piece++) {
        for (const uint32_t colour : {kerb.bright[piece], kerb.dark[piece]}) {
            const int red = static_cast<int>(drawn & 255) - static_cast<int>(colour >> 16 & 255), green = static_cast<int>(drawn >> 8 & 255) - static_cast<int>(colour >> 8 & 255),
                blue = static_cast<int>(drawn >> 16 & 255) - static_cast<int>(colour & 255), far = red * red + green * green + blue * blue;
            if (far < least) least = far, found = piece;
        }
    }
    return found;
}

GroundTexel shade_kerb(const GroundPlace& here, int area, bool lower, const float (&votes)[kKerbPieces]) {
    const float joint = votes[0] * kAreaKerbs[area].joints;
    const int best = joint >= votes[1] && joint >= votes[2] ? 0 : votes[1] >= votes[2] ? 1 : 2;
    const float second = std::max(votes[(best + 1) % 3], votes[(best + 2) % 3]), in = std::min((votes[best] - second) / 0.55f, 1.0f);  // 0 at its edge
    const Piece& piece = kAreaKerbs[area].pieces[best];
    const float dust = 0.5f + 0.5f * here.blotch;
    GroundTexel texel;
    texel.high = piece.high - (best == 0 ? 0.0f : 0.20f * square(1 - in)) + 0.04f * here.rough;
    texel.gloss = piece.gloss * (1 - 0.35f * dust);
    texel.metal = piece.metal;
    texel.paint(piece.colour, (lower ? 0.88f : 1.0f) * (0.66f + 0.34f * std::min(in * 2.2f, 1.0f)) * (1 + 0.05f * here.rough + 0.04f * here.fine + 0.06f * here.wide) * (1 - 0.12f * dust));
    return texel;
}

}  // namespace beyond
