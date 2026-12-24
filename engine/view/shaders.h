// The pieces that many shaders of the view have in common, in the GLSL ES 1.00 that every platform's graphics accept. shader_set.cpp puts
// the shaders together. In those of the best quality FULL is defined, and in those of the smallest one SMALL.
#pragma once

namespace beyond {

constexpr const char* kFull = "#define FULL\n";
constexpr const char* kBest = "#define FULL\n#define BEST\n";
constexpr const char* kSmall = "#define SMALL\n";

constexpr const char* kPrecision = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
)";

// A weak graphics processor does a straight step in a quarter of the time that a soft one takes. For the pixels of the smallest quality.
constexpr const char* kStraight = R"(
#ifdef SMALL
float straight_step(float from, float to, float at) { return clamp((at - from) / (to - from), 0.0, 1.0); }
vec2 straight_step(float from, float to, vec2 at) { return clamp((at - from) / (to - from), 0.0, 1.0); }
#define smoothstep straight_step
#endif
)";

// Before anything else in a shader that uses them.
constexpr const char* kDerivatives = "#ifdef GL_OES_standard_derivatives\n#extension GL_OES_standard_derivatives : enable\n#endif\n";

// Reads a canvas so that its pixels stay sharp however large they are shown: between two of them there is a soft edge as wide as a
// pixel of the target. `at` counts the pixels of the canvas, and so does the result.
constexpr const char* kSharp = R"(
uniform vec4 Canvas;    // 1 / its size, and how many pixels of the target show one of it
uniform float Fine;     // 1 if it is finer than the pixels that `at` counts, so that nobody sees them
vec2 sharp_at(vec2 at, vec2 many) {
    vec2 seam = floor(at + 0.5);
    return seam + clamp((at - seam) * many, -0.5, 0.5);
}
vec2 shown_by(vec2 at) {
#ifdef FULL
#ifdef GL_OES_standard_derivatives
    // What is further away or leans back has fewer pixels.
    return 1.0 / max(fwidth(at), 0.001);
#endif
#endif
    return Canvas.zw;
}
vec2 sharp(vec2 at) { return mix(sharp_at(at, shown_by(at)), at, Fine); }
)";

// Pictures of made_pictures.h. All of them go on past their edges. The fine structures, grass, pebbles and what lies on the ground are
// side by side.
constexpr const char* kPatternReads = R"(
uniform sampler2D Noise;
uniform sampler2D Grain;
vec4 noise(vec2 at) { return texture2D(Noise, at); }
vec4 pattern_at(vec2 at, float which) { return texture2D(Grain, vec2((fract(at.x) * 255.0 + 0.5) / 1024.0 + which * 0.25, at.y)); }
vec4 grain_at(vec2 at) { return pattern_at(at, 0.0); }
vec4 turf_at(vec2 at) { return pattern_at(at, 1.0); }
)";

// The wind of wind.h, in the same numbers. Everything that moves in it asks at its own place, so that one sees a gust come and go.
constexpr const char* kGusts = R"(
const vec2 kDownwind = vec2(-0.96, 0.28);
float gust_wave(float turn) {
    turn = fract(turn);
    return smoothstep(0.0, 0.15, turn) * (1.0 - smoothstep(0.22, 0.55, turn));
}
// How many steps ago the front of the first kind of gust was here, more or less
float gust_passed(vec2 at, float time) { return time - dot(at, kDownwind) / 2.8 + 9.0 * sin(dot(at, vec2(0.006, 0.021)) + time * 0.00402124); }
float gust_of(float passed) {
    return min(0.58 * gust_wave(passed / 400.0) + 0.34 * gust_wave(passed / 278.55 + 0.37) + 0.22 * gust_wave(passed / 1612.9 + 0.74), 1.0);
}
float gust(vec2 at, float time) { return gust_of(gust_passed(at, time)); }
float downpour(vec2 at, float time) {
    float curtain = 0.80 + 0.20 * sin((time - dot(at, kDownwind) / 2.8) * 0.13 + 1.6 * sin(dot(at, vec2(0.011, 0.027))));
    return (0.30 + 0.70 * gust(at, time)) * curtain;
}
)";

// How bright a colour is shown. What gets close to white gets there slower. The canvas of the scene holds four fifths of that, so that
// there is some room above white for what shines.
constexpr const char* kShoulder = R"(
#ifdef SMALL
vec3 shoulder(vec3 colour) { return min(colour, 0.56 + 0.20 * colour); }
#else
vec3 shoulder(vec3 colour) { return min(colour, 0.70) + 0.16 * (1.0 - exp(max(colour - 0.70, 0.0) * -4.17)); }
#endif
vec4 shown(vec3 colour, float there) { return vec4(colour * 0.8, 1.0) * there; }
)";

// All light at a point (lighting.h). The first four lamps have shadows, two in each channel of the canvas.
constexpr const char* kLight = R"(
uniform vec4 LampAt[8];      // the place, and 1 / its reach
uniform vec4 LampColour[8];  // and 1 if there is one
uniform vec3 Ambient, Key, KeyFrom, KeyShine;  // the way to the main light, and to where one sees it in what shines
uniform vec3 EyeAt;
uniform vec3 Strength;       // of all light, of what shines, and of the surroundings in that: there are none in the dark
// Much light at one place must not turn everything white.
vec3 limited(vec3 light) { return light * (Strength.x / (1.0 + 0.72 * max(max(light.r, max(light.g, light.b)) - 1.0, 0.0))); }
)";
// The light that comes back from something dull. `wrap` is how far it reaches around an edge.
constexpr const char* kDull = R"(
vec3 dull_light(vec3 at, vec3 normal, float open, float key, float wrap) {
    vec3 sum = Ambient * open + Key * (max(dot(normal, KeyFrom), 0.0) * key);
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a <= 0.0) continue;
        vec3 way = LampAt[i].xyz - at;
        float far = max(length(way), 1.0), near = far * LampAt[i].w, part = max(1.0 - near * near, 0.0);
        sum += LampColour[i].rgb * (part * part * (max((dot(normal, way) / far + wrap) / (1.0 + wrap), 0.0) * 0.8 + 0.2));
    }
    return sum;
}
)";
// The same and what a surface throws towards the eye, for every pixel.
constexpr const char* kShining = R"(
vec3 dull = vec3(0.0), shine = vec3(0.0);
// Between walls (floor_light_shaders.h): how much they keep of each lamp's light, what the floor throws back, and in alpha how much light comes from everywhere
vec4 kept_first = vec4(0.0), kept_second = vec4(0.0), thrown = vec4(0.0, 0.0, 0.0, 1.0);
float narrow(float turned, float power) { turned = clamp(turned, 0.0, 1.0); return turned / (power - power * turned + turned); }
void add_lamp(vec4 lamp, vec3 colour, float arrives, vec3 at, vec3 normal, vec3 back, vec3 how) {
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    part *= part * arrives;
    way /= far;
    dull += colour * (part * (max((dot(normal, way) + how.z) / (1.0 + how.z), 0.0) * 0.8 + 0.2));
    shine += colour * (part * how.y * narrow(dot(back, way), how.x));
}
void light_up(vec3 at, vec3 normal, float open, float key, vec2 shadow, float sharp, float wrap) {
    vec3 back = reflect(normalize(at - EyeAt), normal);
    float power = 3.0 + 110.0 * sharp * sharp * sharp;
    vec3 how = vec3(power, smoothstep(0.25, 0.55, open), wrap);
    dull = Ambient * (open * thrown.a) + thrown.rgb + Key * (max(dot(normal, KeyFrom), 0.0) * key);
    shine = Key * (narrow(dot(back, KeyShine), power) * key) + Ambient * (0.16 * Strength.z * open * thrown.a * smoothstep(0.2, 1.0, back.z));
    for (int i = 0; i < 4; i++) {
        // Two lamps share a channel of the shadows.
        float dark = i == 0 || i == 2 ? shadow.x : shadow.y;
        if (LampColour[i].a > 0.0) add_lamp(LampAt[i], LampColour[i].rgb, (1.0 - dark) * (1.0 - kept_first[i]), at, normal, back, how);
    }
    for (int i = 0; i < 4; i++) {
        if (LampColour[i + 4].a <= 0.0) break;
        add_lamp(LampAt[i + 4], LampColour[i + 4].rgb, 1.0 - kept_second[i], at, normal, back, how);
    }
}
// Metal has bands of light and dark, and its shine has its own colour.
vec3 finished(vec3 colour, vec3 normal, float gloss, float metal) {
    vec3 body = colour * limited(dull);
    if (metal > 0.0) {
        float turn = normal.x * 0.9 + normal.y * 0.5 - normal.z * 0.7;
        float band = smoothstep(-0.55, -0.25, turn) * (1.0 - smoothstep(-0.15, 0.10, turn)) + 0.55 * smoothstep(0.30, 0.55, turn);
        body *= 1.0 + metal * (band * 0.75 - 0.42);
    }
    body = shoulder(body);
    vec3 bright = shine * mix(vec3(1.0), colour * 1.8, metal) * (gloss * Strength.y);
    return body + (1.0 - body * 0.5) * (1.0 - exp(-bright));
}
// Whether a colour is that of a flame.
float burns(vec3 colour) { return smoothstep(0.30, 0.55, colour.r - colour.b) * smoothstep(0.80, 0.95, colour.r); }
// A surface with a slope across and down its picture.
vec3 tilted(vec3 normal, vec2 slope) {
    vec3 side = vec3(sqrt(max(1.0 - normal.x * normal.x, 0.0)), 0.0, -normal.x);
    vec3 down = vec3(0.0, sqrt(max(1.0 - normal.y * normal.y, 0.0)), -normal.y);
    return normalize(normal + side * slope.x + down * slope.y);
}
)";

// A picture over a rectangle.
constexpr const char* kPlainVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 place;
varying vec4 tint;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
    tint = in_Colour;
}
)";

}  // namespace beyond
