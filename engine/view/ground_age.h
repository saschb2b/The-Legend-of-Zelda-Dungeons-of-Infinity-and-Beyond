// What has come over a whole floor since somebody laid it, and does not care about its joints: soft patches in which the rock has taken on another colour, dust
// at the foot of the walls, and what has happened at single places (GroundTrace): water that came in there, something that burnt, sand from a gap in the wall.
//
// Whoever builds a floor of the game says what happened, and where (Hall::traces). How that lies there is here. What lies about in pieces, leaves and rubble, is
// in ground_litter.h.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "view/ground.h"
#include "view/ground_paint.h"
#include "view/ground_styles.h"

namespace beyond {

// Another hue for the three channels of a pixel, of which so much is bare stone. Nothing gets lighter or darker from it. A single texel has no hue of its own.
inline void stain(const GroundPlace& here, const GroundStyle::Tint& tint, float bare, float* channels) {
    const float at = here.stain + 0.16f * here.wide + 0.08f * here.rough, off = std::fabs(at), much = tint.stained * bare * (tint.veined ? 1 - soft_step(0.03f, 0.24f, off) : soft_step(0.08f, 0.62f, off));
    if (much <= 0) return;
    const Paint& other = tint.kin[(tint.veined ? here.warp : at) < 0];
    channels[0] *= 1 + (other.red - 1) * much, channels[1] *= 1 + (other.green - 1) * much, channels[2] *= 1 + (other.blue - 1) * much;
}

// Where there is little of it, it is a film that hides nothing: of the three channels of a pixel it takes the colour of the stone and none of its light. That
// is what a foot wipes away (MarkPainter::lay_step).
inline float film_of(float dust) { return 0.45f * soft_step(0.04f, 0.20f, dust); }
inline void lay_film(float dust, const Paint& colour, float bare, float* channels) {
    const float much = film_of(dust) * bare;
    if (much <= 0) return;
    const float light = (0.30f * channels[0] + 0.59f * channels[1] + 0.11f * channels[2]) / colour.light();
    channels[0] += (colour.red * light - channels[0]) * much, channels[1] += (colour.green * light - channels[1]) * much, channels[2] += (colour.blue * light - channels[2]) * much;
}

// How much of a place that lies so high is a damp hollow of something carved: dry dust does not stay there.
inline float bare_hollow(float high, float dry) { return dry * (1 - soft_step(-0.40f, -0.05f, high)); }

// It lies over whatever is there, and its edge is nowhere a line. It fills what lies low, and only where there is much of it the rest goes under. The border
// along the walls stays legible: whoever has laid it swept it for years.
inline void lay_dust(const GroundPlace& here, const GroundStyle::Dust& kind, bool is_border, GroundTexel& texel) {
    constexpr float kLeast = 0.10f;      // Of less there is only the film.
    if (here.dust <= (kind.dry > 0 ? 0.0f : kLeast) || here.near <= 0) return;  // Below a wall nobody sees it.
    const float dust = here.dust * soft_step(-10, -26, here.fire);  // beside lava it has burnt away
    // Where the hollows are damp it stays on what stands out, as on something smooth. The film makes what is carved lower and its hollows lighter, until a foot has
    // wiped it away.
    constexpr float kSmooth = -0.45f;
    const float damp = bare_hollow(texel.high, kind.dry);
    if (kind.dry > 0 && !is_border) {
        const float film = film_of(dust);
        texel.high *= 1 - kind.dry * film;
        texel.cover(kind.colour, kind.veil * film * damp);
    }
    if (dust <= kLeast) return;
    const float level = 1.5f * dust - 1, over = level + dust * (0.60f * here.wide + 0.37f * here.rough) + 0.10f * here.rough - (kind.dry > 0 ? kSmooth : texel.high);
    if (over <= -0.50f) return;
    const float lies = (is_border ? 0.4f : 0.94f) * std::min(5 * (dust - kLeast), 1.0f) * soft_step(-0.50f, 0.30f, over) * (1 - damp);
    // A film of it only takes the colour from what is below, and one still sees that. Where it is thick it has a light of its own.
    const float light = kind.colour.light(), below = 0.30f * texel.red + 0.59f * texel.green + 0.11f * texel.blue;
    texel.cover(lighter(kind.colour, (below + (light - below) * lies) * (1 / light) * (1 + 0.06f * here.rough + 0.05f * here.fine)), lies);
    texel.high += std::max(level - texel.high, 0.0f) * 0.85f * lies;  // smooth, whatever its edge is like
    texel.gloss *= 1 - lies;
}

class GroundTraces {
public:
    explicit GroundTraces(const GroundPlan& ground);
    // Those that a texel has something of. Pieces of the game's, spikes and cloth stay as they are.
    bool is_near(int column, int row) const { return !near_.empty() && near_[static_cast<size_t>(row / kTile * columns_ + column / kTile)]; }
    void lay(const GroundPlace& here, GroundTexel& texel) const;

private:
    static constexpr int kTile = 8;
    static constexpr size_t kMost = 32;               // on one floor
    static constexpr float kReach = 1.5f;             // of its radius: no edge is a circle
    void lay_one(const GroundTrace& trace, float much, const GroundPlace& here, GroundTexel& texel) const;

    const int columns_;
    std::vector<GroundTrace> laid_;                   // the first ones that lie on the ground itself
    std::vector<uint32_t> near_;                      // of every tile: a bit for each of those that reach it. Empty: there is none
};

}  // namespace beyond
