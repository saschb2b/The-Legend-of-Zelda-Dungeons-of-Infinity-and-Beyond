// The shader of the torches on the castle's outer wall (torches.h).
#pragma once

namespace beyond {

// An iron bowl on an arm that comes out of the wall, and a flame in it that the wind bends and tears (fire_shaders.h).
constexpr const char* kTorchFragment = R"(
varying vec2 place;
uniform vec4 How;       // time, what tells it from others, how strong it burns, and the wind
float box(vec2 at, vec2 from, vec2 to, float round) {
    vec2 off = abs(at - (from + to) * 0.5) - (to - from) * 0.5 + round;
    return 1.0 - smoothstep(round - 0.3, round + 0.3, length(max(off, 0.0)));
}
void main() {
    vec2 at = place * vec2(24.0, 34.0);
    // The bowl, whose coals light its rim, and the arm below it
    float deep = clamp((at.y - 23.0) / 4.4, 0.0, 1.0), half_wide = 4.3 * sqrt(1.0 - deep * deep);
    float bowl = (1.0 - smoothstep(half_wide - 0.3, half_wide + 0.3, abs(at.x - 12.0))) * smoothstep(22.7, 23.3, at.y) * step(at.y, 27.4);
    float arm = max(box(at, vec2(11.1, 26.0), vec2(12.9, 33.0), 0.6), box(at, vec2(10.0, 30.8), vec2(14.0, 32.4), 0.7));
    vec3 iron = mix(vec3(0.07, 0.07, 0.11), vec3(0.24, 0.19, 0.18), smoothstep(12.6, 11.4, at.x));
    vec3 lit = mix(vec3(0.95, 0.52, 0.20), mix(vec3(0.40, 0.24, 0.18), iron, deep), smoothstep(23.6, 24.4, at.y));
    vec4 made = vec4(mix(iron, lit, bowl) * (0.55 + 0.45 * How.z), 1.0) * max(bowl, arm);

    float time = How.x * 0.12 + How.y, heat = tongue(vec2(at.x - 12.0, 23.8 - at.y) / (15.5 * (0.45 + 0.55 * How.z)), time, 0.05 + 0.55 * How.w);
    // Pieces that the wind has torn off
    float turn = fract(time * 0.13);
    vec2 loose = at - vec2(12.0 - (3.0 + 9.0 * How.w) * turn + 2.0 * sin(time * 0.37), 11.0 - 9.0 * turn);
    heat = max(heat, (0.60 - 0.40 * turn) - dot(loose, loose * vec2(0.45, 0.30)));
    float there = smoothstep(0.02, 0.20, heat);
    gl_FragColor = vec4(burning(heat, vec3(1.0, 0.55, 0.14)) * 0.94, 1.0) * there + made * (1.0 - there) * vec4(vec3(0.8), 1.0);
}
)";

}  // namespace beyond
