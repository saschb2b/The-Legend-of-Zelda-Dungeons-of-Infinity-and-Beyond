#include "view/ground_remains.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"

namespace beyond {

static float bright_of(const GroundTexel& texel) { return 0.30f * texel.red + 0.59f * texel.green + 0.11f * texel.blue; }

GroundRemains::GroundRemains(const GroundPlan& ground, int fine) : ground_(ground), fine_(fine), close_(), broad_() {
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
    fill(broad_, 1.05f);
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
    const int column = here.x / fine_, row = here.y / fine_;
    if (tiles_.empty() || !tiles_[static_cast<size_t>(row / kTile * ground_.columns + column / kTile)]) return;
    const float *const across = close_[here.x % fine_], *const down = close_[here.y % fine_], *const broad_across = broad_[here.x % fine_], *const broad_down = broad_[here.y % fine_];
    float bone = 0, light = 0, line = 0, blood = 0, fresh = 0, dry = 0;
    for (int i = 0; i < kRow * kRow; i++) {
        const uint32_t pixel = ground_.lies_at(column + i % kRow - kReach, row + i / kRow - kReach);
        const float say = across[i % kRow] * down[i / kRow], broad = broad_across[i % kRow] * broad_down[i / kRow];
        const float red = static_cast<float>(pixel & 255) / 255, green = static_cast<float>(pixel >> 8 & 255) / 255, blue = static_cast<float>(pixel >> 16 & 255) / 255;
        if (!pixel) dry += broad;
        else if (red > 2 * green + 0.06f) blood += broad, fresh += broad * red;
        else if (red < 0.25f || red - blue > 0.22f) line += say;  // of black, or of shaded sand
        else bone += say, light += say * red;
    }
    if (blood > 0) {
        // What a bone hides of it goes on below.
        const float stain = blood / (blood + dry), much = soft_step(0.36f, 0.54f, stain + 0.07f * here.rough + 0.05f * here.wide), inside = soft_step(0.5f, 0.95f, stain);
        const float stone = std::clamp(0.55f + bright_of(texel), 0.6f, 1.1f);
        const Paint colour = mixed(0x4d1012, 0x8a1517, soft_step(0.33f, 0.50f, fresh / blood));
        texel.cover({colour.red * stone, colour.green * stone, colour.blue * stone}, 0.92f * much);
        texel.high += (std::max(texel.high, -0.15f) - texel.high) * 0.6f * much;
        const float gloss = here.cloth > 0 ? 0.12f : 0.34f + 0.30f * inside;
        texel.gloss += (gloss - texel.gloss) * much;
        texel.metal *= 1 - much;
    }
    if (bone + line <= 0) return;
    // The black line around it stands for its shade, and inside of it for what is hollow.
    const float open = 1 - bone - line, hollow = soft_step(0.30f, 0.55f, line) * (1 - soft_step(0.02f, 0.12f, open)), much = soft_step(0.30f, 0.48f, bone);
    const float below = bright_of(texel);
    texel.darken(1 - 0.62f * soft_step(0, 0.75f, bone + line));
    const float round = soft_step(0.30f, 1, bone + 0.5f * line), pale = bone > 0 ? soft_step(0.60f, 0.88f, light / bone) : 0.0f;
    GroundTexel own;
    // On light ground, like sand, the sun has bleached them.
    own.paint(mixed(mixed(0x7d7363, 0xdacdb2, pale), 0x2c2722, hollow), (0.74f + 0.26f * round + 0.05f * here.rough) * std::max(2.2f * below, 1.0f));
    own.high = 0.10f + 0.42f * round + 0.22f * pale - 0.45f * hollow;
    own.gloss = 0.20f * (1 - hollow);
    texel.mix(own, std::max(much, hollow));
}

}  // namespace beyond
