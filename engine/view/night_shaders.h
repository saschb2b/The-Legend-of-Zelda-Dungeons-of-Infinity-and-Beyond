// What the shaders of everything in the light have in common in the night in front of the castle: the moon through travelling clouds, and
// what the rain does to a surface. Between walls the same function says how much light is there that comes from no window.
#pragma once

namespace beyond {

constexpr const char* kNight = R"(
uniform vec4 Night;     // how far the clouds are open, in lightning 4 and its light, how bright they are, how wet everything is, and the time.
                        // All 0 elsewhere
uniform vec4 Broad;     // between walls: the middle of the room and 1 / the half of its size. 0 elsewhere
uniform vec2 Pool;      // how much more of the main light there is in the middle, and how much everywhere (sunlight.h)
uniform vec4 Soaked;    // in the village (hours.h): how wet everything is, how hard it rains, how dark it is, and how many of its windows are lit
// How much of the main light comes through at a place: the moon of night.h, in the same numbers. Behind clouds a little of it is left.
float moonlight(vec2 at) {
    if (Night.z <= 0.0) {
        vec2 part = (at - Broad.xy) * Broad.zw;
        float near = max(1.0 - dot(part, part), 0.0);
        return Pool.y + Pool.x * near * near * (3.0 - 2.0 * near);
    }
    float turn = Night.w * 0.000062831853;
    float cloud = sin(at.x * 0.0131 + turn * 110.0 + 1.4 * sin(at.y * 0.0087 - turn * 21.0 + 0.7)) +
                  0.70 * sin(at.y * 0.0173 - at.x * 0.0071 - turn * 102.0 + 2.0) + 0.40 * sin(at.x * 0.0290 + at.y * 0.0210 + turn * 192.0);
    return 0.20 + 0.80 * smoothstep(-0.30, 0.45, cloud + Night.x);
}
// The moon through the crowns of a wood. Where they leave a gap it falls on a whole patch of the ground, above 0 here,
float gap(vec2 at) {
    float turn = Night.w * 0.000062831853;
    at += 1.4 * sin(turn * vec2(310.0, 230.0) + at.yx * 0.043);
    return sin(at.x * 0.061 + 1.5 * sin(at.y * 0.043 + 0.5)) * sin(at.y * 0.071 + 1.3 * sin(at.x * 0.037 + 2.0) + 0.8) +
           0.45 * sin(at.x * 0.027 - at.y * 0.019 + 1.0 + 0.9 * sin(at.y * 0.023));
}
// and all around that in small spots with a firm core, which the wind in the leaves moves a little. From 0 to 1. Up to `more` higher is what
// catches it first, the tips of blades.
float through_crowns(vec2 at, float more) {
    float turn = Night.w * 0.000062831853, broad = gap(at);
    at += 0.7 * sin(turn * vec2(520.0, 610.0) + at.yx * 0.11);
    at += vec2(2.1 * sin(at.y * 0.29 + 0.7) + 1.1 * sin(at.x * 0.21 - at.y * 0.37), 1.9 * sin(at.x * 0.27 + 1.9) + 0.9 * sin(at.x * 0.41 + at.y * 0.19 + 0.4));
    float leaves = sin(at.x * 0.53 + 0.4) * sin(at.y * 0.61 + 0.6) + 0.7 * sin(dot(at, vec2(0.33, -0.27)) + 2.1) * sin(dot(at, vec2(0.23, 0.39)));
    return smoothstep(0.35, 1.20, 1.5 * broad + 0.75 * leaves + more) * (0.75 + 0.25 * smoothstep(0.2, 1.0, broad));
}
// Wet earth is much darker than grass. With as much of the moon on it, it would be pale stone: with what falls straight on it, or with those spots.
float moon_on(float grass) { return Night.z > 0.0 ? mix(0.35, 1.0, grass) : 1.0; }
float spot_on(float grass) { return mix(0.26, 1.0, grass); }
// In such a spot everything has its own colour, and around it that of the night. `light` is what is there without it, `moon` that of the open sky
// without any clouds, and `open` how much of that nothing has kept from the place already.
vec3 dappled(vec3 light, vec3 moon, vec2 at, float open, float spot) {
    float clouds = moonlight(at);
    return light * mix(vec3(0.76, 0.90, 1.02), vec3(1.0), max(open * clouds, spot)) + moon * vec3(1.40, 1.20, 0.82) * (spot * (0.30 + 0.70 * clouds) * (1.0 - 0.6 * open * clouds));
}
// The same for a card of the meadow, whose corners know only their own place: what its light is multiplied with, and in `more` what comes to that. `up` is 1 at the tips,
// which catch more of it than on a single blade, because a card shows several.
vec3 dappled_card(vec2 at, vec3 moon, float open, float up, out vec3 more) {
    float spot = through_crowns(at, 0.9 * up - 0.4);
    more = dappled(vec3(0.0), moon, at, open, spot);
    return dappled(vec3(1.0), vec3(0.0), at, open, spot);
}
)";

// What is wet is darker, and it shines more and sharper. `much` is how much of the rain gets there and stays.
constexpr const char* kWetness = R"(
void soak(float much, inout vec3 colour, inout float gloss, inout float sharpness) {
    colour *= 1.0 - 0.38 * much;
    gloss += 0.50 * much;
    sharpness = mix(sharpness, max(sharpness, 0.60), much);
}
)";

// Wet ground is too rough for a mirror, but it draws the light of every lamp out into a long soft line towards the eye. That begins where
// still water would show the lamp, and what is uneven tears it. For a low eye it is much longer.
constexpr const char* kLightLines = R"(
vec3 light_lines(vec3 at, vec2 slope) {
    vec3 sum = vec3(0.0), up = EyeAt - at;
    float low = min(1.6 * up.z / length(up), 1.0), ends = 0.020 * low * low;
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a <= 0.0) continue;
        vec2 eye = EyeAt.xy - LampAt[i].xy, way = at.xy - LampAt[i].xy, along = normalize(eye);
        float high = max(LampAt[i].z - at.z, 1.0), down = dot(way, along) - length(eye) * high / (high + EyeAt.z - at.z);
        float across = dot(way, vec2(-along.y, along.x)) + slope.x * 9.0, wide = 2.6 + 0.075 * abs(down), near = across / wide;
        down = (down + slope.y * 16.0) * (down < 0.0 ? 0.060 : ends);
        sum += LampColour[i].rgb * (exp(-near * near) / (1.0 + down * down * (1.0 + down * down)));
    }
    return sum;
}
)";

}  // namespace beyond
