// The shaders of the edges of the picture while something special happens (fringe.h).
#pragma once

namespace beyond {

// Mist in two layers that go past each other. It comes in from all sides, most from the corners, and can close in on a place.
constexpr const char* kFringeFragment = R"(
varying vec2 place;
uniform vec4 Mist;      // its colour, and how much of it there is
uniform vec4 Around;    // that place, how far it closes in, and how much it turns around it
uniform vec2 Bars;      // 1 where black follows to the left and right, and above and below
uniform float Time;
uniform sampler2D Noise;
void main() {
    vec2 way = place * 2.0 - 1.0, side = abs(way), middle = Around.xy * vec2(1.33, 1.0), from = place * vec2(1.33, 1.0) - middle;
    way *= way;
    float near = length(from), bend = Around.w / (1.0 + 9.0 * near * near), c = cos(bend), s = sin(bend), closes = min(Around.z, 1.0);
    vec2 flow = middle + vec2(from.x * c - from.y * s, from.x * s + from.y * c);
    // 1 in the middle of a side, and 2 in a corner. Around the place it is 1 at a fifth of the height.
    float far = mix(dot(way, way), near * 5.0 + 3.0 * max(Around.z - 1.0, 0.0), closes);
#ifdef SMALL
    float slow = 0.5 + 0.20 * sin(flow.x * 9.0 + Time * 0.011) * sin(flow.y * 7.0 - Time * 0.008), fine = slow;
#else
    float slow = texture2D(Noise, flow * 0.36 + Time * vec2(0.00050, -0.00020)).r;
    float fine = texture2D(Noise, flow * 1.05 - Time * vec2(0.00036, 0.00046)).g;
#endif
    // Soft: what is seen of it are its large billows, and the fine layer only breaks their rims.
    float billow = slow * 0.74 + fine * 0.26, much = smoothstep(0.14, 1.85, far + (billow - 0.5) * 0.60) * Mist.a * mix(0.80, 1.0, closes);
    vec2 last = smoothstep(0.80, 0.94, side + (billow - 0.5) * 0.10) * Bars;
    float stays = 1.0 - (1.0 - (1.0 - last.x) * (1.0 - last.y)) * smoothstep(0.0, 0.3, Mist.a);
    gl_FragColor = vec4(Mist.rgb * (0.68 + 0.44 * billow) * much * stays, 1.0 - (1.0 - much) * stays);
}
)";

constexpr const char* kFringeThingVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 at;        // from its middle
varying vec4 tint;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    at = in_TextureCoord * 2.0 - 1.0;
    tint = in_Colour;
}
)";

// Out of focus: a leaf or a petal, a drop of light whose rim is brighter than its middle, or something that glows.
constexpr const char* kFringeThingFragment = R"(
varying vec2 at;
varying vec4 tint;
uniform vec2 Kind;      // which of them, and how much of what is behind it is covered
void main() {
    float much, light = 1.0, far = length(at);
    if (Kind.x < 0.5) {
        float side = at.y + 0.22 * at.x * at.x - 0.08, wide = 0.50 * (1.0 - at.x * at.x) * (1.0 - 0.25 * at.x);
        much = 1.0 - smoothstep(-0.24, 0.10, abs(side) - wide);
        light = 0.72 + 0.50 * smoothstep(-0.12, 0.20, side);
    } else if (Kind.x < 1.5) {
        much = (1.0 - smoothstep(0.56, 1.0, far)) * (0.50 + 0.50 * smoothstep(0.10, 0.80, far));
        light = 0.85 + 0.5 * smoothstep(-0.2, 0.9, dot(at, vec2(-0.6, -0.8)));
    } else {
        much = (exp(far * far * -16.0) + 0.30 * exp(far * far * -4.0)) * (1.0 - smoothstep(0.7, 1.0, far));
    }
    gl_FragColor = vec4(tint.rgb * light, Kind.y) * (much * tint.a);
}
)";

}  // namespace beyond
