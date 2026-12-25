// What burns looks alike everywhere: torches, lamps, fires and explosions (docs/VIEW.md).
#pragma once

namespace beyond {

// The colours of a fire from its darkest edge, at a heat of nothing, to its core at 1. That is the brightest thing in most rooms (brighter.h).
constexpr const char* kBurning = R"(
vec3 burning(float heat, vec3 colour) {
    vec3 hot = min(colour * vec3(1.8, 1.72, 1.8), vec3(1.0));
    vec3 fire = mix(colour * vec3(0.74, 0.36, 0.40), colour, smoothstep(0.06, 0.30, heat));
    fire = mix(fire, hot, smoothstep(0.30, 0.58, heat));
    return brighter(mix(fire, mix(hot, vec3(1.0), 0.72), smoothstep(0.58, 0.90, heat)), 1.62, smoothstep(0.42, 0.96, heat));
}
)";

// How hot a flame is there that stands on its foot, which is 0, and is about 1 high. The higher, the more it sways and licks. `wind` is
// how far its tip leans to the left.
constexpr const char* kTongue = R"(
float tongue(vec2 at, float time, float wind) {
    float high = at.y / (0.96 + 0.13 * sin(time * 0.83) + 0.07 * sin(time * 2.1)), up = max(high, 0.0);
    float sway = up * (0.105 * sin(up * 3.6 - time * 1.1) + 0.075 * sin(up * 7.5 - time * 1.9 + 1.0)) - wind * up * sqrt(up);
    float wide = 0.325 * smoothstep(-0.16, 0.18, high) * (1.0 - smoothstep(0.05, 1.06, high)) + 0.020, off = abs(at.x - sway) / wide;
    float licks = 0.10 * sin(up * 11.0 - time * 3.1 + at.x * 9.0) * up;
    return ((1.0 - off * off) * (1.14 - 0.64 * high) + licks) * step(high, 1.0) * smoothstep(-0.14, 0.0, high);
}
)";

}  // namespace beyond
