// The shader of the torches on the castle's outer wall (torches.h).
#pragma once

namespace beyond {

// An iron bowl on an arm that comes out of the wall, and a flame in it that the wind bends and tears. All of it in the pixels of the
// game's pictures, 24 across and 34 down.
constexpr const char* kTorchFragment = R"(
varying vec2 place;
uniform vec4 How;       // time, what tells it from others, how strong it burns, and the wind
float box(vec2 at, vec2 from, vec2 to) { vec2 in_it = step(from, at) * step(at, to); return in_it.x * in_it.y; }
void main() {
    vec2 at = floor(place * vec2(24.0, 34.0)) + 0.5;
    // The bowl, lit from above, and the arm below it
    float bowl = max(box(at, vec2(8.0, 23.0), vec2(16.0, 25.0)), max(box(at, vec2(9.0, 25.0), vec2(15.0, 26.0)), box(at, vec2(10.0, 26.0), vec2(14.0, 27.0))));
    float arm = max(box(at, vec2(11.0, 27.0), vec2(13.0, 33.0)), box(at, vec2(10.0, 31.0), vec2(14.0, 32.0)));
    vec3 iron = mix(vec3(0.07, 0.07, 0.11), vec3(0.24, 0.19, 0.18), step(at.x, 12.0) * arm);
    iron = mix(iron, mix(vec3(0.95, 0.52, 0.20), vec3(0.34, 0.20, 0.16), step(24.0, at.y)), bowl * step(8.9, at.x) * step(at.x, 15.1) * step(at.y, 25.0));
    vec4 made = vec4(iron * (0.55 + 0.45 * How.z), 1.0) * max(bowl, arm);

    float time = floor(How.x / 3.0) * 0.36 + How.y, tall = (15.0 + 2.0 * sin(time * 0.83) + sin(time * 2.1)) * (0.45 + 0.55 * How.z);
    float high = (23.5 - at.y) / tall, much = max(high, 0.0);
    float sway = much * (1.2 * sin(much * 3.6 - time * 1.1) + 0.8 * sin(much * 7.5 - time * 1.9 + 1.0)) - (0.8 + 8.5 * How.w) * much * sqrt(much);
    float wide = 4.4 * smoothstep(-0.12, 0.16, high) * (1.0 - smoothstep(0.05, 1.05, high)) + 0.35, off = abs(at.x - 12.0 - sway) / wide;
    // Pieces that the wind has torn off
    float turn = fract(time * 0.13), loose = abs(at.x - 12.0 + (3.0 + 9.0 * How.w) * turn - 2.0 * sin(time * 0.37)) + abs(at.y - 11.0 + 9.0 * turn);
    float heat = (1.0 - off * off) * (1.15 - 0.62 * high) * step(high, 1.0) * step(0.0, high), there = smoothstep(0.05, 0.12, heat);
    vec3 fire = heat > 0.74 ? vec3(1.0, 0.98, 0.80) : heat > 0.46 ? vec3(1.0, 0.86, 0.38) : heat > 0.24 ? vec3(1.0, 0.62, 0.17) : vec3(0.93, 0.34, 0.10);
    if (there < 0.5 && loose < 1.2) {
        fire = vec3(1.0, 0.56, 0.16);
        there = 0.9;
    }
    there *= heat > 0.24 ? 1.0 : 0.88;
    gl_FragColor = vec4(fire * 0.94, 1.0) * there + made * (1.0 - there) * vec4(vec3(0.8), 1.0);
}
)";

}  // namespace beyond
