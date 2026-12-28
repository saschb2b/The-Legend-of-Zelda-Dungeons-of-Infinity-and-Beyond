// What ground without any stones looks like at one place: sand in ripples, the soil of a garden, a path that people have trodden, clay and gravel.
#pragma once

#include "view/ground_paint.h"
#include "view/ground_styles.h"

namespace beyond {

GroundTexel shade_sand(const GroundPlace& here);
GroundTexel shade_soil(const GroundPlace& here, const GroundStyle& style);
GroundTexel shade_path(const GroundPlace& here, const GroundStyle& style);

// Sand that has been blown over all that lies there. Its own surface goes on, and what looks out of it lies lower. drift_at says up to which
// height it covers things, and `less` how much lower that is.
float drift_at(const GroundPlace& here);
void blow_sand(const GroundPlace& here, GroundTexel& texel, float less = 0, float pale = 0.35f);
// Slabs have it in their joints first. What has come over their edges lies thin on top of them and ends softly. `plane` says how high such a slab is there, and
// `inside` how many pixels away its edge is.
void blow_sand_on(const GroundPlace& here, GroundTexel& texel, float less, float pale, float plane, float inside);
// How deep a foot sinks into what lies at a place, from 0 to 1. All that is loose or soft is dull as well, but not all that is dull is loose.
float loose_at(const GroundStyle& style, const GroundTexel& texel);
// Small stones. `often` may change slowly from place to place.
void add_pebbles(const GroundPlace& here, float often, const Paint& dark, const Paint& light, GroundTexel& texel);
void add_gravel(const GroundPlace& here, const GroundStyle::Earth& earth, GroundTexel& texel);

}  // namespace beyond
