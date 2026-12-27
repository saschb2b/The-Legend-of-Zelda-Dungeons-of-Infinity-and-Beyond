// The shaders of the edges of the picture while something special happens (fringe.h).
#pragma once

namespace beyond {

// Mist in two layers that go past each other. It comes in from all sides, most from the corners, and can close in on a place.
constexpr const char* kFringeMist = R"(
uniform vec4 Mist;      // its colour, and how much of it there is
uniform vec4 Around;    // that place, how far it closes in, and how much it turns around it
uniform vec2 Bars;      // 1 where black follows to the left and right, and above and below
uniform vec2 Whole;     // how wide and how high all of it is, for the height of the game's picture
uniform float Time;
#ifndef SMALL
uniform sampler2D Noise;
#endif
vec4 mist_at(vec2 place) {
    vec2 way = place * 2.0 - 1.0, side = abs(way), middle = Around.xy * Whole, from = place * Whole - middle;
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
    return vec4(Mist.rgb * (0.68 + 0.44 * billow) * much * stays, 1.0 - (1.0 - much) * stays);
}
)";

constexpr const char* kFringeFragment = R"(
varying vec2 place;
void main() { gl_FragColor = mist_at(place); }
)";

// In the smallest quality it has no fine layer, so all of it is soft enough to be worked out at the corners of a net (Fringe::kNet).
constexpr const char* kFringeNetVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 mist;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    mist = mist_at(in_TextureCoord);
}
)";
constexpr const char* kFringeNetFragment = R"(
varying vec4 mist;
void main() { gl_FragColor = mist; }
)";

constexpr const char* kFringeThingVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 at;        // from its middle
varying vec4 looks;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    at = in_TextureCoord * 2.0 - 1.0;
    looks = in_Colour;
}
)";

// Out of focus: a leaf or a petal, a drop of light whose rim is brighter than its middle, or something that glows.
constexpr const char* kFringeThingFragment = R"(
varying vec2 at;
varying vec4 looks;     // half of how bright it is, how it faces us (0 the one side, 0.5 its edge, 1 the other side), and how much there is of it
uniform vec2 Kind;      // which of them, and how much of what is behind it is covered
uniform vec3 Own;       // its colour
void main() {
    float much, light = 1.0, far = length(at);
    if (Kind.x < 1.5) {
        // From its stalk at the left to its tip. All of it is soft by the same measure, so it goes faint when it shows us its edge.
        float faces = looks.g * 2.0 - 1.0, side = at.y + (1.0 - faces * faces) * (0.12 - 0.35 * at.x * at.x), way = at.x * 0.68 + 0.5, wide;
        if (Kind.x < 0.5) wide = 1.5 * way * (1.0 - way);
        else {
            way += 0.16 * side;
            wide = 0.60 * sqrt(max(way * (1.0 - way * way * way * way), 0.0));
        }
        wide = max(wide, 0.0) * abs(faces);
        much = (smoothstep(-0.24, 0.24, wide - side) - smoothstep(-0.24, 0.24, -wide - side)) * (1.0 - smoothstep(0.80, 1.06, way));
        light = (0.76 + 0.32 * way) * (0.94 + 0.10 * faces);
    } else if (Kind.x < 2.5) {
        much = (1.0 - smoothstep(0.56, 1.0, far)) * (0.50 + 0.50 * smoothstep(0.10, 0.80, far));
        light = 0.85 + 0.5 * smoothstep(-0.2, 0.9, dot(at, vec2(-0.6, -0.8)));
    } else {
        much = (exp(far * far * -16.0) + 0.30 * exp(far * far * -4.0)) * (1.0 - smoothstep(0.7, 1.0, far));
    }
    gl_FragColor = vec4(Own * (light * looks.r * 2.0), Kind.y) * (much * looks.a);
}
)";

}  // namespace beyond
