// The shaders of what is around and above the floors: the glow behind the rooms, the night sky, light that falls on something found,
// and flames.
#pragma once

namespace beyond {

// The soft glow that a room stands in. Alpha is the row in the picture, which says the lens how far away it is.
constexpr const char* kBackVertex = R"(
attribute vec2 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec3 Back;
varying vec4 colour;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    vec2 away = (in_TextureCoord - vec2(0.5, 0.46)) * vec2(1.0, 0.95);
    colour = vec4(Back * (0.8 - 0.68 * smoothstep(0.20, 0.64, length(away))), in_TextureCoord.y);
}
)";
constexpr const char* kBackFragment = "varying vec4 colour;\nvoid main() { gl_FragColor = colour; }\n";

// Under the open sky at night: clouds of light far away, and stars before them that twinkle.
constexpr const char* kStarsFragment = R"(
varying vec2 place;
uniform sampler2D Noise;
uniform vec4 Sky;       // the corner of the picture in the room, in pictures, the time, and how bright they are
void main() {
    vec2 at = place * vec2(1.143, 1.0) + Sky.xy * 0.30;
    float broad = texture2D(Noise, at * 0.33 + vec2(Sky.z * 0.00004, 0.0)).r, fine = texture2D(Noise, at * 0.85 - vec2(Sky.z * 0.00007, 0.0)).g;
    vec3 sum = vec3(0.020, 0.018, 0.055) + mix(vec3(0.10, 0.06, 0.26), vec3(0.10, 0.22, 0.38), fine) * smoothstep(0.42, 0.80, broad * 0.65 + fine * 0.35);
    for (int i = 0; i < 2; i++) {
        vec2 cell = at * (17.0 + 16.0 * float(i)) + 3.7 * float(i);
        float a = fract(sin(dot(floor(cell), vec2(12.9898, 78.233))) * 437.5453), b = fract(a * 91.7);
        float near = length(fract(cell) - 0.2 - 0.6 * vec2(fract(a * 57.3), b)), size = (0.035 + 0.055 * b * b) * (1.0 + float(i));
        float star = (1.0 - smoothstep(size * 0.4, size, near)) + 0.22 * exp(near * near * -90.0) * step(0.8, b);
        star *= step(0.40, a) * (0.62 + 0.38 * sin(Sky.z * (0.03 + 0.05 * b) + a * 40.0));
        sum += mix(vec3(0.70, 0.82, 1.0), vec3(1.0, 0.90, 0.72), fract(a * 13.7)) * star;
    }
    gl_FragColor = vec4(sum * (0.8 * Sky.w), 1.0);
}
)";

// The light that falls on who has found something. It gets narrower up to where it comes from.
constexpr const char* kShaftFragment = R"(
varying vec2 place;
uniform vec3 Shaft;     // the height of its picture and how much of that is below the feet, both in heights of the whole one, and its strength
void main() {
    float up = (1.0 - place.y) * Shaft.x - Shaft.y, side = abs(place.x * 2.0 - 1.0) / (1.0 - up * 0.53);
    float ray = (1.0 - smoothstep(0.55, 1.0, side)) * smoothstep(-0.035, 0.03, up + 0.02 * sqrt(max(1.0 - side * side, 0.0)));
    gl_FragColor = vec4(vec3(0.80, 0.70, 0.48) * (ray * (0.17 - 0.10 * up) * Shaft.z), 1.0);
}
)";

// Turning rays behind something found: broad ones in gold and blue, a few thin ones, and a glow in the middle.
constexpr const char* kRaysFragment = R"(
varying vec2 place;
uniform vec2 Turning;   // the time, and how strong they are
float chance(float at) { return fract(sin(at * 12.9898 + 4.1) * 437.5453); }
vec4 rays(float turn, float far, float count, float seed, float thin) {
    float at = turn * count, cell = mod(floor(at), count), side = abs(fract(at) - 0.5);
    float a = chance(cell + seed), b = chance(cell * 1.7 + seed + 31.0), blink = 0.65 + 0.35 * sin(Turning.x * (0.05 + 0.06 * a) + b * 6.2832);
    float wide = thin > 0.0 ? thin / max(far, 0.05) : 0.16 + 0.22 * a;
    float ray = (1.0 - smoothstep(wide * 0.35, wide, side)) * (1.0 - smoothstep(0.30 * (0.4 + b), 0.42 + 0.55 * b, far)) * blink * step(0.25, b);
    return vec4(mix(vec3(1.0, 0.80, 0.42), vec3(0.62, 0.80, 1.0), step(0.55, a)), 1.0) * ray;
}
void main() {
    vec2 way = place * 2.0 - 1.0;
    float far = length(way), turn = atan(way.y, way.x) * 0.1591549 + 0.5;
    vec3 sum = rays(fract(turn + Turning.x * 0.00035), far, 19.0, 3.0, 0.0).rgb * 0.75 +
               rays(fract(turn - Turning.x * 0.0002), far * 0.72, 11.0, 57.0, 0.022).rgb * 0.9;
    // Who holds it stands right below and stays visible.
    float holder = smoothstep(-0.02, 0.14, way.y) * (1.0 - smoothstep(0.10, 0.24, abs(way.x))) * (1.0 - smoothstep(0.40, 0.62, way.y));
    sum *= smoothstep(0.03, 0.16, far) * (1.0 - 0.80 * holder);
    float glow = exp(far * far * -42.0) * (1.0 - 0.75 * holder);
    gl_FragColor = vec4((sum * 0.34 + vec3(0.42, 0.62, 1.0) * glow * 0.42) * Turning.y, 1.0);
}
)";

// A flame over a burning bowl, in the pixels of the game's pictures and as fast as they change.
constexpr const char* kFlameFragment = R"(
varying vec2 place;
uniform vec3 How;       // time, what tells it from others, and how bright it is
uniform vec2 Grid;      // pixels
void main() {
    vec2 at = (floor(place * Grid) + 0.5) * vec2(16.0, 20.0) / Grid;
    float time = floor(How.x / 5.0) * 0.55 + How.y, high = (19.0 - at.y) / (13.5 + 2.5 * sin(time * 0.83) + sin(time * 2.1));
    float sway = high * (1.5 * sin(high * 3.6 - time * 1.1) + 0.9 * sin(high * 7.5 - time * 1.9 + 1.0));
    float wide = 4.7 * smoothstep(-0.12, 0.20, high) * (1.0 - smoothstep(0.10, 1.05, high)) + 0.35, off = abs(at.x - 8.0 - sway) / wide;
    float tongue = abs(at.x - 8.0 - 3.6 * sin(time * 0.37 + 2.0)) + abs(at.y - 6.0 - 5.0 * fract(time * -0.11));
    float heat = (1.0 - off * off) * (1.12 - 0.62 * high) * step(high, 1.0) * step(0.0, high), much = smoothstep(0.05, 0.12, heat);
    vec3 colour = heat > 0.74 ? vec3(1.0, 0.98, 0.80) : heat > 0.46 ? vec3(1.0, 0.86, 0.38) : heat > 0.24 ? vec3(1.0, 0.62, 0.17) : vec3(0.93, 0.34, 0.10);
    if (much < 0.5 && tongue < 1.0) {
        colour = vec3(1.0, 0.56, 0.16);
        much = 0.9;
    }
    gl_FragColor = vec4(colour * How.z, 1.0) * (much * (heat > 0.24 ? 1.0 : 0.88));
}
)";

}  // namespace beyond
