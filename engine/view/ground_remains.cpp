#include "view/ground_remains.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"

namespace beyond {

static float bright_of(const GroundTexel& texel) { return 0.30f * texel.red + 0.59f * texel.green + 0.11f * texel.blue; }

GroundRemains::GroundRemains(const GroundPlan& ground, int fine) : ground_(ground), close_(), broad_() {
    // Of a bell around the texel, the share that lies in each of these pixels
    const auto fill = [&](float (&to)[4][kRow], float wide) {
        for (int i = 0; i < std::min(fine, 4); i++) {
            const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(fine) - 0.5f;
            float sum = 0;
            for (int pixel = 0; pixel < kRow; pixel++) {
                const float left = static_cast<float>(pixel - kReach) - 0.5f - at;
                sum += to[i][pixel] = std::erf((left + 1) / wide) - std::erf(left / wide);
            }
            for (float& part : to[i]) part /= sum;
        }
    };
    fill(close_, 0.72f);
    fill(broad_, 0.85f);
    if (ground.upon.empty()) return;
    tiles_.resize(static_cast<size_t>(ground.columns * ground.rows));
    for (int at = 0; at < ground.width() * ground.height(); at++) {
        if (!ground.upon[static_cast<size_t>(at)]) continue;
        const int x = at % ground.width(), y = at / ground.width();
        for (const int row : {(y - kReach) / kTile, (y + kReach) / kTile}) {
            for (const int column : {(x - kReach) / kTile, (x + kReach) / kTile}) {
                if (column < ground.columns && row < ground.rows) tiles_[static_cast<size_t>(row * ground.columns + column)] = 1;
            }
        }
    }
}

void GroundRemains::lay(const GroundPlace& here, GroundTexel& texel) const {
    const int column = here.column, row = here.row;
    const float *const across = close_[here.right], *const down = close_[here.below], *const broad_across = broad_[here.right], *const broad_down = broad_[here.below];
    float bone = 0, light = 0, line = 0, blood = 0, fresh = 0, dry = 0, paint = 0, thick = 0;
    for (int i = 0; i < kRow * kRow; i++) {
        const uint32_t pixel = ground_.lies_at(column + i % kRow - kReach, row + i / kRow - kReach);
        const float say = across[i % kRow] * down[i / kRow], broad = broad_across[i % kRow] * broad_down[i / kRow];
        if (!pixel) {
            dry += broad;
            continue;
        }
        constexpr float kOne = 1 / 255.0f;
        const float red = static_cast<float>(pixel & 255) * kOne, green = static_cast<float>(pixel >> 8 & 255) * kOne, blue = static_cast<float>(pixel >> 16 & 255) * kOne;
        const bool is_paint = pixel >> 24 < 250;
        if (is_paint) paint += say, thick += say * static_cast<float>(pixel >> 24) * kOne, dry += broad;
        else if (red > 2 * green + 0.06f) blood += broad, fresh += broad * red;
        else if (red < 0.25f || red - blue > 0.22f) line += say;  // of black, or of shaded sand
        else bone += say, light += say * red;
    }
    if (paint > 0) {
        // It has no body. Feet have rubbed it away where the stone is roughest.
        const float left = 1 - (0.12f + 0.28f * here.walked) * soft_step(0, 0.7f, here.rough + 0.4f * here.fine), much = soft_step(0.42f, 0.64f, paint) * left;
        texel.cover(0xe4e4dc, much * thick / paint);
        texel.gloss *= 1 - 0.4f * much;
    }
    if (blood > 0) {
        // What a bone hides of it goes on below.
        const float stain = blood / (blood + dry) + 0.06f * here.rough + 0.04f * here.wide, much = soft_step(0.30f, 0.43f, stain), inside = soft_step(0.5f, 0.95f, stain);
        const float stone = std::clamp(0.58f + 0.9f * bright_of(texel), 0.70f, 1.1f);  // darker over a joint
        // It has dried from its edges, which are nearly black. On a red floor one sees it by them.
        const Paint colour = mixed(mixed(0x540305, 0x980709, soft_step(0.33f, 0.50f, fresh / blood)), 0x2a0103, 0.75f * (1 - soft_step(0.46f, 0.74f, stain)));
        texel.cover({colour.red * stone, colour.green * stone, colour.blue * stone}, 0.97f * much);
        texel.high += (std::max(texel.high, -0.15f) - texel.high) * 0.6f * much;
        // It has dried as one flat stain. Behind its edge nothing is left of the shape of the stones, which would make a cut red stone of it.
        if (here.cloth <= 0) texel.high += (0.15f - texel.high) * soft_step(0.40f, 0.90f, stain);
        const float gloss = here.cloth > 0 ? 0.08f : 0.07f + 0.08f * inside;
        texel.gloss += (gloss - texel.gloss) * much;
        texel.metal *= 1 - much;
        // A little light of its own keeps it red where the air and the lamps would turn it brown.
        texel.glow += (0.16f - texel.glow) * much;
    }
    if (bone + line <= 0) return;
    // The black line around it stands for its shade, and inside of it for what is hollow.
    const float open = 1 - bone - line, hollow = soft_step(0.30f, 0.55f, line) * (1 - soft_step(0.02f, 0.12f, open)), much = soft_step(0.30f, 0.48f, bone);
    const float below = bright_of(texel);
    texel.darken(1 - 0.80f * soft_step(0, 0.70f, bone + line));
    const float round = soft_step(0.30f, 1, bone + 0.5f * line), pale = bone > 0 ? soft_step(0.60f, 0.88f, light / bone) : 0.0f;
    GroundTexel own;
    // They are the lightest thing on a floor, as in the game. On light ground, like sand, the sun has bleached them.
    own.paint(mixed(mixed(0xa8a297, 0xf4f0e4, pale), 0x15120f, hollow), (0.84f + 0.16f * round + 0.04f * here.rough) * std::clamp(2.2f * below, 1.0f, 1.2f));
    own.high = 0.10f + 0.42f * round + 0.22f * pale - 0.45f * hollow;
    own.gloss = 0.20f * (1 - hollow), own.bare = 0;
    // They show what light there is, also beside a wall or in a coloured one.
    own.glow = 0.36f * (1 - hollow);
    texel.mix(own, std::max(much, hollow));
}

}  // namespace beyond
