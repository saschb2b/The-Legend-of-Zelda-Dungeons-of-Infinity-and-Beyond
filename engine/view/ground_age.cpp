#include "view/ground_age.h"

#include <algorithm>
#include <cmath>

namespace beyond {

GroundTraces::GroundTraces(const GroundPlan& ground) : columns_(ground.columns) {
    for (const GroundTrace& trace : ground.traces) {
        if (trace.kind == GroundTrace::kLeaves || trace.kind == GroundTrace::kRubble || trace.radius <= 0 || trace.much <= 0) continue;
        if (laid_.size() == kMost) break;
        if (near_.empty()) near_.resize(static_cast<size_t>(ground.columns * ground.rows));
        const float reach = trace.radius * kReach;
        const auto tile = [](float place, int most) { return std::clamp(static_cast<int>(std::floor(place / kTile)), 0, most - 1); };
        for (int row = tile(trace.y - reach, ground.rows); row <= tile(trace.y + reach, ground.rows); row++) {
            for (int column = tile(trace.x - reach, columns_); column <= tile(trace.x + reach, columns_); column++) near_[static_cast<size_t>(row * columns_ + column)] |= 1u << laid_.size();
        }
        laid_.push_back(trace);
    }
}

void GroundTraces::lay(const GroundPlace& here, GroundTexel& texel) const {
    const uint32_t near = near_[static_cast<size_t>(here.row / kTile * columns_ + here.column / kTile)];
    for (size_t at = 0; at < laid_.size() && near >> at; at++) {
        if (!(near >> at & 1)) continue;
        const GroundTrace& trace = laid_[at];
        const float far = std::hypot(here.at_x - trace.x, here.at_y - trace.y) / trace.radius;
        const float much = std::min(trace.much, 1.0f) * soft_step(0, 0.7f, 1 - far + 0.26f * here.warp + 0.13f * here.wide + 0.06f * here.rough);
        if (much > 0) lay_one(trace, much, here, texel);
    }
}

void GroundTraces::lay_one(const GroundTrace& trace, float much, const GroundPlace& here, GroundTexel& texel) const {
    constexpr Paint kSoot = 0x1d1a18, kDust = 0x8b8474;
    const float uneven = 0.6f * here.rough + 0.4f * here.fine;
    switch (trace.kind) {
        case GroundTrace::kWet: {
            // Stone soaks it up and gets darker. It stands in the joints first, and then in whatever else lies low.
            const float level = -1.05f + 1.25f * much, stands = soft_step(0, 0.20f, level - texel.high);
            texel.darken(1 - 0.24f * much);
            texel.gloss += (std::max(texel.gloss, 0.74f) - texel.gloss) * much;
            texel.high += (level - texel.high) * stands;
            // Towards its rim only the deepest spots of a joint have any. That is damp and no water, or it would be a row of bright dots.
            texel.gloss += (0.95f - texel.gloss) * stands * soft_step(0.35f, 0.65f, much), texel.ridge *= 1 - stands;
            break;
        }
        case GroundTrace::kSoot:
            // Feet carry it away.
            much *= (0.86f + 0.14f * uneven) * (1 - 0.45f * here.walked);
            texel.cover(kSoot, 0.74f * much);
            texel.gloss *= 1 - 0.85f * much;
            break;
        case GroundTrace::kSand: case GroundTrace::kDust: {
            // Joints are full of it before any lies on a stone.
            const bool is_sand = trace.kind == GroundTrace::kSand;
            const Paint light = is_sand ? style_of(GroundStyle::kDunes).earth.light : kDust, dark = is_sand ? style_of(GroundStyle::kDunes).earth.dark : mixed(0, kDust, 0.8f);
            const float level = -1 + 1.45f * much * (1 - 0.5f * here.walked), lies = soft_step(-0.12f, 0.30f, level + 0.25f * uneven - texel.high) * (is_sand ? 0.94f : 0.66f);
            texel.cover(mixed(dark, light, 0.55f + 0.45f * uneven), lies);
            texel.high += (std::max(level, texel.high) - texel.high) * lies;
            texel.gloss += (0.03f - texel.gloss) * lies;
            texel.metal *= 1 - lies;
            break;
        }
        default: break;
    }
}

}  // namespace beyond
