#include "view/ground_rain.h"

#include <cmath>

#include "view/cells.h"

namespace beyond {

GroundPlan::Drip drip_below(const GroundPlan& ground, float x, float y, float out_x, float out_y, float half) {
    constexpr float kFurthest = 7 * kTile;  // from a window to the foot of its wall
    constexpr float kBeside = 8, kDeep = 15, kBefore = 10;
    const float far = std::hypot(out_x, out_y);
    if (far < 0.01f) return {};
    out_x /= far, out_y /= far;
    for (float way = 0; way < kFurthest; way += 2) {
        const float foot_x = x + out_x * way, foot_y = y + out_y * way;
        const int column = static_cast<int>(std::floor(foot_x / kTile)), row = static_cast<int>(std::floor(foot_y / kTile));
        if (column < 0 || row < 0 || column >= ground.columns || row >= ground.rows || ground.walls[ground.around(column, row)]) continue;
        if (ground.ground(static_cast<int>(foot_x), static_cast<int>(foot_y)) == GroundStyle::kNothing) continue;
        const bool is_across = std::fabs(out_y) > std::fabs(out_x);
        return {foot_x + out_x * kBefore, foot_y + out_y * kBefore, is_across ? half + kBeside : kDeep, is_across ? kDeep : half + kBeside};
    }
    return {};
}

float rain_at(const GroundPlace& here, const std::vector<GroundPlan::Drip>& drips) {
    float level = -1;
    for (const GroundPlan::Drip& drip : drips) level = std::max(level, 1 - std::hypot((here.at_x - drip.x) / drip.wide, (here.at_y - drip.y) / drip.tall));
    if (level < -0.9f) return 0;
    return soft_step(0, 0.42f, level + 0.55f * here.warp + 0.30f * here.blotch + 0.05f * here.wide);
}

void lay_rain(float much, bool is_cloth, GroundTexel& texel) {
    if (much <= 0) return;
    texel.darken(1 - (is_cloth ? 0.26f : 0.18f) * much);
    if (is_cloth) return;
    texel.high *= 1 - 0.97f * much;
    texel.gloss += (1 - texel.gloss) * much;
    texel.metal *= 1 - much;
}

}  // namespace beyond
