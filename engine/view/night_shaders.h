// What the shaders of everything in the light have in common in the night in front of the castle: the moon through travelling clouds, and
// what the rain does to a surface. Between walls the same function says how much light is there that comes from no window.
#pragma once

namespace beyond {

constexpr const char* kNight = R"(
uniform vec4 Night;     // how far the clouds are open, in lightning 4 and its light, how bright they are, how wet everything is, and the time.
                        // All 0 elsewhere
uniform vec4 Broad;     // between walls: the middle of the room and 1 / the half of its size. 0 elsewhere
uniform vec2 Pool;      // how much more of the main light there is in the middle, and how much everywhere (sunlight.h)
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
