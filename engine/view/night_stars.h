// Seen through the open well and again from the roof.
#pragma once

namespace beyond {
constexpr const char* kNightStars = R"(
vec3 stars(vec2 p, float seed, float size, float time) {
    vec2 cell = floor(p);
    vec3 n = fract(vec3(cell.xyx) * vec3(0.1031,0.1030,0.0973) + seed);
    n += dot(n, n.yzx+33.33);
    vec3 dice = fract((n.xxy+n.yzz)*n.zyx);
    vec2 delta = fract(p) - 0.17 - dice.xy * 0.66;
    float r = length(delta) / size;
    float light = 0.70 + 0.30 * sin(time * (0.014 + 0.023 * dice.x) + 52.0*dice.y);
    float bright = smoothstep(0.49,1.0,dice.z);
    float star = (1.0 - smoothstep(0.007,0.032+0.052*bright,r)) + 0.16 * exp(-r*r*39.0);
    return mix(vec3(0.54,0.75,1.0),vec3(1.0,0.86,0.65),dice.y*dice.y) * bright * light * star;
}

vec3 night_stars(vec2 p, float time) {
    return stars(p*38.0,0.1,0.93,time)*0.65 + stars(p*21.0,0.62,0.58,time);
}
)";
}  // namespace beyond
