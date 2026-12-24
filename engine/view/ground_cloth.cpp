#include "view/ground_cloth.h"

#include <algorithm>
#include <cmath>

#include "view/arcade_carpet.h"

namespace beyond {

// A pile that lies one way and has been stroked the other way in places
GroundTexel shade_cloth(const GroundPlace& here, const Grit& grit, const GroundStyle& style, float ornament) {
    const GroundStyle::Weave& weave = style.weave;
    const bool is_hem = style.sort == GroundStyle::kHem;
    const float pile = *grit.row(Grit::kRough, here.x + here.y, here.y / 2), hair = *grit.row(Grit::kFine, here.x + here.y / 2, here.y);
    const float stroked = soft_step(-0.15f, 0.15f, here.blotch + 0.5f * here.warp);
    GroundTexel texel;
    Paint colour = is_hem ? weave.hem : weave.cloth;
    float bright = 1 + 0.06f * pile + 0.05f * hair + 0.09f * (stroked - 0.5f) + 0.05f * here.walked;
    texel.high = 0.30f + 0.07f * pile + 0.05f * hair - 0.12f * here.walked;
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
        colour = mixed(colour, mixed(mixed(weave.cord, 0x201c18, 0.15f), mixed(weave.cord, 0xe6d8b8, 0.18f), 0.5f + 0.5f * twist), much);
        texel.high += much * (0.22f * std::sqrt(std::max(1 - off * off, 0.0f)) + 0.07f * twist);
        texel.gloss += (0.45f - texel.gloss) * much;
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
    if (weave.shines && !is_hem) weave_pattern(here, texel), sew_threads(here, texel);
    return texel;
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
// What they are set in, the frames and the pieces: their colours on the game's sheet for the upper floor and for the lower one, and what they are here
struct Kerb {
    uint32_t bright[kKerbPieces], dark[kKerbPieces];
    Piece pieces[kKerbPieces];
};
constexpr Kerb kAreaKerbs[GroundStyle::kAreas] = {
    // Red stones in brass
    {{0x292910, 0x847329, 0x733939}, {0x292910, 0x524a21, 0x4a1818}, {{0x3a3630, -0.34f, 0.04f, 0}, {0xa28651, 0.16f, 0.72f, 0.9f}, {0x6b353a, 0.06f, 0.56f, 0}}},
    // Brown stones in slate
    {{0x1b1b2d, 0x52497b, 0x6b4939}, {0x181828, 0x383058, 0x523021}, {{0x1d1d20, -0.42f, 0.10f, 0}, {0x57565f, 0.14f, 0.26f, 0}, {0x5a4c43, 0.06f, 0.20f, 0}}},
    // Slate in iron
    {{0x202020, 0x505060, 0x306030}, {0x202020, 0x404048, 0x0e3e0e}, {{0x24262a, -0.34f, 0.06f, 0}, {0x5b5f66, 0.12f, 0.46f, 0.8f}, {0x4c564f, 0.05f, 0.28f, 0}}},
    // Bone in dark earth
    {{0x181818, 0x686868, 0x4c5a4c}, {0x181818, 0x404040, 0x313f31}, {{0x2a2622, -0.30f, 0.04f, 0}, {0x857a64, 0.10f, 0.18f, 0}, {0x575143, 0.04f, 0.12f, 0}}},
    // Bricks in lead
    {{0x181828, 0x504878, 0x403020}, {0x181828, 0x383058, 0x312519}, {{0x22262b, -0.36f, 0.30f, 0}, {0x5c6168, 0.12f, 0.45f, 0.5f}, {0x5a4537, 0.06f, 0.30f, 0}}},
    // Wood
    {{0x212121, 0x6b4a31, 0x5a3931}, {0x212121, 0x4a3121, 0x4a3129}, {{0x241c15, -0.30f, 0.04f, 0}, {0x7a5f45, 0.10f, 0.26f, 0}, {0x5e4838, 0.05f, 0.20f, 0}}},
    // Turquoise tiles
    {{0x181818, 0x7b5a52, 0x396363}, {0x181818, 0x5a314a, 0x294a4a}, {{0x2c2825, -0.30f, 0.03f, 0}, {0x7d6352, 0.06f, 0.20f, 0}, {0x476e69, 0.10f, 0.58f, 0}}},
    // Violet stones with moss around them
    {{0x181818, 0x42734a, 0x525273}, {0x181818, 0x315231, 0x39395a}, {{0x2b2a26, -0.30f, 0.03f, 0}, {0x535f42, 0.04f, 0, 0}, {0x5c5668, 0.06f, 0.14f, 0}}},
    // Glaze with lines of blue glass
    {{0x1c2260, 0x4850d0, 0x6c826c}, {0x1c2260, 0x2f37a5, 0x3f533f}, {{0x24343f, -0.25f, 0.30f, 0}, {0x3f6f9e, 0.10f, 0.95f, 0}, {0x7b958d, 0.06f, 0.84f, 0}}},
    // Green copper
    {{0x312018, 0x524131, 0x478566}, {0x312018, 0x423021, 0x3c7056}, {{0x2c221b, -0.34f, 0.04f, 0}, {0x6b4c36, 0.10f, 0.40f, 0.6f}, {0x4c7a62, 0.05f, 0.30f, 0.2f}}},
    // Red stone in iron
    {{0x171717, 0x525152, 0x683030}, {0x171717, 0x292829, 0x460e0e}, {{0x19191d, -0.34f, 0.10f, 0}, {0x55555b, 0.10f, 0.50f, 0.8f}, {0x5a2a2c, 0.05f, 0.40f, 0}}},
    // Wine red marble in silver
    {{0x171717, 0x525152, 0x683030}, {0x171717, 0x292829, 0x460e0e}, {{0x1c1820, -0.22f, 0.50f, 0}, {0x9a9aa8, 0.10f, 0.80f, 0.9f}, {0x5a2830, 0.04f, 0.90f, 0}}},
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

GroundTexel shade_kerb(const GroundPlace& here, int area, const float (&votes)[kKerbPieces]) {
    const int best = votes[0] >= votes[1] && votes[0] >= votes[2] ? 0 : votes[1] >= votes[2] ? 1 : 2;
    const float second = std::max(votes[(best + 1) % 3], votes[(best + 2) % 3]), in = std::min((votes[best] - second) / 0.55f, 1.0f);  // 0 at its edge
    const Piece& piece = kAreaKerbs[area].pieces[best];
    const float dust = 0.5f + 0.5f * here.blotch;
    GroundTexel texel;
    texel.high = piece.high - (best == 0 ? 0.0f : 0.20f * square(1 - in)) + 0.04f * here.rough;
    texel.gloss = piece.gloss * (1 - 0.35f * dust);
    texel.metal = piece.metal;
    texel.paint(piece.colour, (0.66f + 0.34f * std::min(in * 2.2f, 1.0f)) * (1 + 0.05f * here.rough + 0.04f * here.fine + 0.06f * here.wide) * (1 - 0.12f * dust));
    return texel;
}

}  // namespace beyond
