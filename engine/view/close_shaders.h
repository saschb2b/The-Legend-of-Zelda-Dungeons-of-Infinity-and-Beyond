// What an eye close to the ground sees of it beyond its skin (skin_shaders.h): crumbs, grains and pores (close_pictures.h). It fades a few steps away, where all of that
// is smaller than a pixel of the screen, so only that eye has it at all.
//
// A shader reads eight pictures at most (Shader::kOfPixels), and that of the relief has eight. So for what has a body (ground_bodies.h) this one lies where otherwise the
// grain of cloth and wood and the turf are (kPatternReads): it is neither.
#pragma once

namespace beyond {

constexpr const char* kClose = R"(
#ifdef AROUND
// How much of it there is here, how steep it is, how much lighter and darker. The last is 0 but for what has a body: that is ground, however steep it is, and has so many
// times the light of a painted floor. Its lumps and grains keep some from each other, and the whole room would be darker.
uniform vec4 CloseBy;
uniform vec4 CloseHue;      // of what is something else in it. The last: how far its crumbs lie from where they belong, in pixels: so one ground ends in no line where another begins
const mat2 kAslant = mat2(0.8, 0.6, -0.6, 0.8);  // No row of it lies along a wall.
// Red and green: how it falls to the right and down. Blue: how much lighter it is, a half for as light as the rest. Alpha: how much is something else. What is
// steep shows what would lie before it.
vec4 close_at(vec3 on, vec3 looks) {
    vec4 seen = texture2D(Grain, kAslant * (on.xy - looks.xy * on.z * 1.4) / 42.6667, -0.6);
    return vec4((seen.rg * 2.0 - 1.0) * kAslant, seen.ba);
}
float close_there(vec3 eye, vec3 on) { return CloseBy.x * (1.0 - smoothstep(110.0, 250.0, distance(eye, on))); }
vec3 close_on(vec4 fine, float near) { return (1.0 + (fine.b - 0.5) * (CloseBy.z * near)) * mix(vec3(1.0), CloseHue.rgb, fine.a * near); }
const vec4 kNothingClose = vec4(0.0, 0.0, 0.5, 0.0);
#endif
)";

}  // namespace beyond
