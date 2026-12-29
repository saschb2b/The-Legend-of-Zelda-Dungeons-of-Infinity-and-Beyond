// Wet earth, and the prints of feet in it.
#pragma once

namespace beyond {

// Between the puddles the ground lies in soft lumps, each of which shines on one side. Around a puddle it is smooth and dark. `deep` is how much
// water has collected at a place (kRings).
constexpr const char* kMud = R"(
void lay_mud(float deep, float bare, inout vec3 colour, inout vec2 slope, inout float gloss, inout float sharpness) {
    vec4 lump = noise(world.xy / vec2(84.0, 66.0));
    float rim = smoothstep(0.480, 0.560, deep) * bare;
    colour *= 1.0 + bare * (lump.r - 0.5) * 0.34 - 0.20 * rim;
    slope = slope * (1.0 - 0.6 * rim) + (lump.rg - 0.5) * (1.10 * bare - 0.4 * rim);
    gloss = gloss * mix(1.0, 0.55 + 0.75 * lump.b, bare) + 0.20 * rim;
    sharpness = mix(sharpness, 0.52, bare);
}
)";

// A thread of water (rills.h) in its furrow. It shows the sky like the puddles, and small waves hurry along it.
constexpr const char* kRillVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 rill;      // from one edge to the other from -1 to 1, along it in pixels, 0 at both ends, and a number of its own
varying vec3 light;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    rill = vec4(in_TextureCoord, in_Colour.rg);
    vec3 sum = dull_light(in_Position, vec3(0.0, 0.0, 1.0), 1.0, 0.7 * moonlight(in_Position.xy), 0.2);
    light = limited(max(sum, vec3(0.80, 0.92, 1.05) * Night.y));
}
)";
constexpr const char* kRillFragment = R"(
varying vec4 rill;
varying vec3 light;
uniform float Time;
void main() {
    vec2 since = fract(rill.y / vec2(13.0, 31.0) - Time * vec2(0.021, 0.0110) + rill.w * vec2(3.0, 7.0));
    float waves = since.x * since.x * since.x * (1.0 - since.x) * 6.0 + since.y * since.y * since.y * since.y * (1.0 - since.y) * 7.0;
    float wide = 0.26 + 0.08 * sin(rill.y * 0.41 + rill.w * 40.0) + 0.05 * waves, far = abs(rill.x);
    // Its ends lie in puddles, which have no furrow, and are lost in what those show.
    float water = (1.0 - smoothstep(wide * 0.6, wide, far)) * smoothstep(0.1, 0.6, rill.z) * 0.85, bank = smoothstep(1.0, 0.3, far) * smoothstep(0.4, 0.8, rill.z) * 0.42;
    vec3 colour = mix(vec3(0.08, 0.12, 0.15), vec3(0.34, 0.48, 0.56), min(0.25 + waves, 1.3)) * light;
    gl_FragColor = shown(shoulder(colour), water) + vec4(0.0, 0.0, 0.0, bank * (1.0 - water));
}
)";

// The print of a foot (prints.h) on the canvas of the slopes: a sole and a heel that lie deeper, with some mud pressed up around them. What it
// takes away from alpha is how wet it is there, and the more water is in it, the further from its middle that is a puddle.
constexpr const char* kPrintVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 foot;      // across the foot and along it from its middle, in pixels, how deep it is, and how much of it is full
varying vec2 along;     // the way it points
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy, 0.0, 1.0);
    foot = vec4(in_TextureCoord, in_Colour.rg);
    along = in_Colour.ba * 2.0 - 1.0;
}
)";
constexpr const char* kPrintFragment = R"(
varying vec4 foot;
varying vec2 along;
uniform float Soft;     // how wide its edge is for an eye that is close to it. Without that it is where one point ends
void main() {
    vec2 sole = (foot.xy - vec2(0.0, 1.4)) / vec2(1.8, 2.9), heel = (foot.xy + vec2(0.0, 3.1)) / vec2(1.45, 1.35);
    vec2 out_of = dot(sole, sole) < dot(heel, heel) ? sole : heel;
    float far = length(out_of), wet = 0.80 + 0.36 * (mix(-0.33, 0.50, foot.w) - far * far);
    float steep = far < 1.0 ? -0.85 * far * far : 0.30 * (1.0 - smoothstep(1.1, 1.7, far));
    if (Soft > 0.0) steep = mix(-0.85 * far * far, 0.30 * (1.0 - smoothstep(1.1, 1.7, far)), smoothstep(1.0 - Soft, 1.0 + Soft, far));
    vec2 slope = (vec2(-along.y, along.x) * out_of.x + along * out_of.y) * (steep * foot.z / max(far, 0.1));
    gl_FragColor = vec4(slope * 0.5 + 0.5, 0.5, clamp(wet, 0.0, 1.0) * foot.z);
}
)";

}  // namespace beyond
