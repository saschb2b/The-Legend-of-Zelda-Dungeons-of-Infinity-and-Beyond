// The shaders of fog (fog.h).
#pragma once

namespace beyond {

constexpr const char* kFogVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform float Low;     // whether one sees it from far away. Then lamps light it far around, and what stands before them is dark
varying vec4 fog;      // its light, and how much there is
varying vec3 on;        // its place on the ground, and from 0 at its lower end to 1
void main() {
    vec3 at = vec3(in_Position, in_TextureCoord.x);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    // Light goes through it, so it does not matter from where it comes.
    vec3 light = Ambient * (0.35 + 1.1 * Night.y) + Key * (0.42 * moonlight(at.xy));
    for (int i = 0; i < 8; i++) {
        vec3 way = LampAt[i].xyz - at;
        float near = length(way) * LampAt[i].w * (1.0 - 0.62 * Low), part = max(1.0 - near * near, 0.0);
        light += LampColour[i].rgb * (part * part * (0.42 + 0.50 * Low));
    }
    // Where there is little of it the meadow shines through.
    fog = vec4(limited(light) * mix(vec3(0.66, 1.0, 0.80), vec3(0.80, 0.90, 1.0), smoothstep(0.10, 0.55, in_Colour.a)), in_Colour.a);
    on = vec3(at.xy, in_TextureCoord.y);
}
)";

constexpr const char* kFogFragment = R"(
varying vec4 fog;
varying vec3 on;
uniform float Fog;
uniform vec2 Wind;
void main() {
    // The wind drives it on, a gust a little further.
    vec2 at = on.xy - vec2(0.0, 26.0 * on.z) - vec2(-0.96, 0.28) * (Wind.x * 0.30);
    float much = noise(at / vec2(230.0, 120.0)).r;
#ifdef FULL
    much = 0.62 * much + 0.38 * noise(at / vec2(90.0, 55.0) + vec2(Wind.x * 0.0004, much * 0.3)).g;
#endif
    much = smoothstep(0.30, 0.78, much) * smoothstep(0.0, 0.30, on.z) * (1.0 - smoothstep(0.35, 1.0, on.z));
    gl_FragColor = shown(fog.rgb, min(much * fog.a * Fog, 0.85));
}
)";

}  // namespace beyond
