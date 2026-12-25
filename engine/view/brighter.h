// How bright on a display with HDR becomes what shines: flames, lava, lamps, lightning, magic, and what glints. All the rest stays as it is on any other.
//
// The canvas of the scene holds four fifths of a colour (shown() in shaders.h), so there 0.8 is white, and 1 as much as any other canvas can hold. The one
// for HDR goes on above that, and the lens lays what is above 1 on the finished picture. With white at 203 candelas for a square metre
//     1.155 becomes 300,   1.29 400,   1.405 500,   1.51 600,   1.69 800   and 1.85 1000.
// Large things stay below 500, or one would have to look away in a dark room. What glints may be as bright as it likes: it is tiny, and gone at once.
//
// A text that has HDR in it is a shader of its own there (shader_set.cpp), in which that is defined. Without it nothing of this is left.
#pragma once

namespace beyond {

constexpr const char* kBrighter = R"(
#ifdef HDR
// Light that is so many times as strong where `much` is 1. What is dim stays as it is, or a weak light would be as bright as a strong one.
vec3 brighter(vec3 light, float times, float much) {
    return light * (1.0 + (times - 1.0) * clamp(much, 0.0, 1.0) * smoothstep(0.35, 0.75, max(light.r, max(light.g, light.b))));
}
#else
#define brighter(light, times, much) (light)
#endif
)";

// What is as smooth as metal, glass or wet stone shows a lamp in a few pixels nearly as bright as that is. After finished() in shaders.h.
constexpr const char* kGlints = R"(
#ifdef HDR
vec3 with_glints(vec3 lit, vec3 colour, float gloss, float metal) {
    vec3 bright = shine * mix(vec3(1.0), colour * 1.8, metal) * (gloss * Strength.y);
    return lit + bright * (0.45 * smoothstep(1.3, 3.2, max(bright.r, max(bright.g, bright.b))));
}
#else
#define with_glints(lit, colour, gloss, metal) (lit)
#endif
)";

}  // namespace beyond
