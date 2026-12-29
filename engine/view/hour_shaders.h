// What the hours of the village and its weather (hours.h) do to its windows, its water and its ground. At noon of a dry day nothing of this adds anything.
#pragma once

namespace beyond {

// The windows of the houses. `Soaked` is that of night_shaders.h, for whoever does not have it from there.
constexpr const char* kSoaked = "uniform vec4 Soaked;\n";
constexpr const char* kLitWindows = R"(
uniform vec4 Homes[2];  // so much brighter than usual burns each of the eight lamps behind them at this moment (Burning::home_of)
uniform vec3 BodyFlags; // x: 0 none / 1 crystal / 2 globe; y: 1 if mesh has of_window(); z: 1 if mesh has wet pool film
// How bright a window is, or the light around it, beside what it is by day: `most` as long as somebody has a lamp there, and it breathes as that does. One knows by
// the place in the field of its colour who sleeps behind it, and which light is only there at night (of_window in paint_box.h).
float lit_there(vec2 at, float most) {
    if (BodyFlags.y <= 0.0) return 1.0;
    float part_y = at.y - PAINTS;
    if (part_y > 2.0 || part_y < 0.0) return 1.0;
    float day = step(1.0, part_y), sleeps = mod(at.x, 4.0) - 1.5, home = mod(floor(sleeps * 16.0), 8.0);
    vec4 which = vec4(1.0) - min(abs(vec4(0.0, 1.0, 2.0, 3.0) - mod(home, 4.0)), 1.0);
    float burns = 1.0 + dot(home < 3.5 ? Homes[0] : Homes[1], which);
    if (Soaked.z + Soaked.w <= 0.0) return day * burns;
    return mix(day * (1.0 - Soaked.z), most, clamp((Soaked.w * 1.01 - sleeps) * 100.0, 0.0, 1.0)) * burns;
}
)";

// What lies on everything even in the dark, and on the upper half of whatever one looks for in the village (light_on_things in hours.h).
constexpr const char* kLeastLight = R"(
uniform vec4 Least;     // the light on what looks up there, and that everywhere
vec3 least_on(vec3 facing) { return Least.rgb * smoothstep(-0.10, 0.80, facing.z) + Least.a; }
)";

// How much of the main light gets through the clouds to what stands on the ground, as let_through does it for that. It needs noise() and Time.
constexpr const char* kOvercast = R"(
uniform float Overcast;
float through_clouds(vec2 from) {
    return Overcast > 0.0 ? 1.0 - Overcast * smoothstep(0.45, 0.70, noise(from / 720.0 + vec2(Time * 0.00031, Time * 0.00012)).g) : 1.0;
}
)";

// The sky as one sees it in water. It needs kLight and the place in the room.
constexpr const char* kSkyInWater = R"(
uniform vec4 Zenith;     // the colour of the sky above, and how many stars are in it
uniform vec4 Horizon;    // that of the sky low over the hills, and how much of the whole sky lies on open water
uniform vec4 Moon;       // the way to it, and how bright it is there
uniform float InPools;   // how much of the sky lies on what a shower has left
// The camera looks down, so nobody ever sees the horizon itself in it.
vec3 sky_in(vec3 way) { return mix(Horizon.rgb, Zenith.rgb, smoothstep(0.50, 0.98, way.z)); }
// In still water there is only what stands high over it. That is blue also when the sun is low, and all stones around it are golden.
vec3 sky_in_pool(vec3 way) { return mix(Horizon.rgb, Zenith.rgb, smoothstep(0.20, 0.85, way.z)); }
#ifndef SMALL
vec4 own_of(vec2 cell) { return fract(sin(dot(cell, vec2(12.99, 78.23)) + vec4(0.0, 1.7, 3.1, 4.9)) * 437.585); }
// Only a few of them, and smaller than whatever flies over it. They stay where they are in the picture however far one walks, and every wave moves them.
vec3 stars_in(vec3 way, vec2 stir, float time) {
    vec2 on = way.xy * (38.0 / (0.35 + way.z)) + stir, cell = floor(on);
    vec4 own = own_of(cell);
    vec2 off = (on - cell - 0.2 - 0.6 * own.xy) * 22.0;
    float bright = step(0.80, own.w) * (0.30 + 0.50 * own.z * own.z) * (0.7 + 0.3 * sin(time * 0.09 + own.x * 40.0));
    return mix(vec3(0.72, 0.84, 1.0), vec3(1.0, 0.86, 0.66), step(0.8, own.y)) * (exp(-1.7 * dot(off, off)) * bright);
}
// The moon lies in it as a path of small strokes: there is one wherever a wave turns just so far, and the further that has to be the fewer waves do (C. Cox and
// W. Munk, Measurement of the Roughness of the Sea Surface from Photographs of the Sun's Glitter, 1954).
float moon_in(vec3 view, vec2 lean, float time) {
    vec3 between = normalize(Moon.xyz - view);
    vec2 turns = between.xy / max(between.z, 0.1) * vec2(1.3, 0.8);
    float path = exp(-30.0 * dot(turns, turns));
    if (path < 0.02) return 0.0;
    vec2 on = (world.xy + lean * vec2(10.0, 6.0)) / vec2(8.0, 3.6);
    on.x += 0.37 * floor(on.y);
    vec2 cell = floor(on);
    vec4 own = own_of(cell);
    float turn = time * (0.030 + 0.030 * own.x) + own.y * 6.28;
    vec2 off = (on - cell - 0.5 - vec2(0.4 * (own.z - 0.5), 0.25 * sin(turn * 0.7))) * vec2(4.4 - 1.6 * own.z, 5.0);
    return Moon.a * path * (0.07 + 0.85 * step(own.w, 0.55 * path) * max(sin(turn), 0.0) * exp(-2.0 * dot(off, off)));
}
#endif
)";

// On open water, whose waves lean like this and are so far turned to the sky. The smallest quality has no mist over it, so all of its gold has to come from here.
// It never lies on all of it: a river is blue at every hour, and one sees the net of light on its bed.
constexpr const char* kSkyOnWater = R"(
vec3 sky_on_water(vec2 lean, float fold, float time) {
    if (Horizon.a + Zenith.a + Moon.a <= 0.0) return vec3(0.0);
    // It comes in long soft shapes, as clouds do.
    float wide = noise(world.xy / vec2(760.0, 330.0) + vec2(time * 0.00016, 0.43)).r;
#ifdef SMALL
    // The waves are broad here, and the bed is dark already where they lean away. More of the sky lies there, or one would see holes and no water.
    float much = clamp(0.04 + 0.38 * wide - 0.40 * fold, 0.04, 0.40);
    return sky_in(vec3(0.0, 0.0, 0.72)) * (Horizon.a * much) + Zenith.rgb * (Zenith.a * 0.5 * much);
#else
#ifdef FULL
    float much = clamp(0.12 + 0.60 * fold, 0.03, 0.32) * smoothstep(0.42, 0.66, wide);
#else
    float much = clamp(0.18 + 0.20 * fold, 0.06, 0.30) * smoothstep(0.38, 0.66, wide);
#endif
    vec3 view = normalize(world - EyeAt), all = sky_in(reflect(view, normalize(vec3(lean * 0.5, 1.0)))) * (Horizon.a * much);
    if (Zenith.a > 0.0) all += stars_in(reflect(view, vec3(0.0, 0.0, 1.0)), lean * 0.35, time) * Zenith.a;
    if (Moon.a > 0.0) all += vec3(0.80, 0.90, 1.0) * moon_in(view, lean, time);
    return all;
#endif
}
)";

// How much water a shower has left at a place, from 0 to 1. The noise is turned, each by another angle: on flat stones one would see its grid in the outline of a
// puddle. rings.h works out the same. And how much there has to be to cover the ground, when all is dry and when all is wet: the last puddles go softly, too
// (puddles_from in hours.h).
constexpr const char* kPoolAt = R"(
float water_from(float dry, float wet) { return mix(dry, wet, Soaked.x) + 0.30 * max(1.0 - 8.0 * Soaked.x, 0.0); }
vec2 turned(vec2 at) { return vec2(0.80 * at.x - 0.60 * at.y, 0.60 * at.x + 0.80 * at.y); }
#ifdef SMALL
float pool_at(vec2 at) { return noise(turned(at / vec2(170.0, 110.0))).r; }
#else
float pool_at(vec2 at) {
    vec2 small = at / vec2(96.0, 64.0);
    return 0.55 * noise(turned(at / vec2(230.0, 150.0))).r + 0.45 * noise(vec2(0.92 * small.x + 0.39 * small.y, 0.92 * small.y - 0.39 * small.x)).g;
}
#endif
)";

// What a shower leaves on the ground. It fills the joints between the stones first, which are the last to dry, and where the ground is lowest it covers
// everything. `bare` is how much of it stays on this ground at all. Gives how much of it is under water.
constexpr const char* kRained = R"(
float rained(float bare, float sunk, float time, inout vec3 colour, inout vec2 slope, inout float gloss, inout float sharpness) {
    colour *= 1.0 - 0.22 * LowSun.z * Soaked.x * bare;  // Below clouds it is still darker, so one finds what stands on it.
    float deep = (pool_at(world.xy) - water_from(0.76, 0.585)) * 5.0 + 0.9 * sunk, pool = smoothstep(-0.05, 0.17, deep) * bare;
    if (pool <= 0.0) return 0.0;
    vec2 drops = Soaked.y > 0.0 ? rings(world.xy, time) * Soaked.y : vec2(0.0);
    colour *= 1.0 - 0.66 * pool;
    slope = mix(slope, waves(world.xy, time) * 0.02 + drops * 0.6, pool);
    gloss = mix(gloss, 0.90, pool);
    sharpness = mix(sharpness, 0.72, pool);
    return pool;
}
)";
// The lighter qualities do not know how deep a joint is.
constexpr const char* kRainedPlain = R"(
uniform vec4 LowSun;  // as in kLight
void rained(float bare, inout vec3 colour, inout vec4 light, inout vec3 shines) {
    colour *= 1.0 - (0.26 + 0.22 * LowSun.z) * Soaked.x * bare;
#ifdef SMALL
    float pool = smoothstep(-0.02, 0.08, pool_at(world.xy) - water_from(0.80, 0.63)) * bare;
#else
    float pool = smoothstep(-0.02, 0.05, pool_at(world.xy) - water_from(0.76, 0.585)) * bare;
#endif
    if (pool <= 0.0) return;
    vec3 view = normalize(world - EyeAt), sky = sky_in_pool(vec3(view.xy, -view.z));
#ifndef SMALL
    if (Soaked.y > 0.0) sky *= clamp(1.0 - dot(rings(world.xy, Wet.z), vec2(0.45, 0.90)) * Soaked.y, 0.4, 2.0);
#endif
    // At night the ground is as dark as they are, and only the sky in them says where they lie.
    colour *= 1.0 - (0.45 - 0.22 * Soaked.z) * pool;
    shines += sky * ((0.32 + 0.22 * Soaked.z) * InPools * pool);
    light.a *= 1.0 - 0.6 * pool;
}
)";

}  // namespace beyond
