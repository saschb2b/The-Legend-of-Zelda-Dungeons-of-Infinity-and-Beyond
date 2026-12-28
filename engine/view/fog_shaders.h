// The shaders of fog (fog.h).
#pragma once

namespace beyond {

constexpr const char* kFogVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Air;      // the colour that it has in the village, and whether it lies there
uniform float Low;     // whether one sees it from far away. Then lamps light it far around, what stands before them is dark, and it is calm
varying vec4 fog;      // its light, and how much there is
varying vec4 on;       // its place on the ground, from 0 at its lower end to 1, and how calm it is
void main() {
    vec3 at = vec3(in_Position, in_TextureCoord.x);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    // Light goes through it, so it does not matter from where it comes.
    vec3 light = Ambient * (0.35 + 1.1 * Night.y) + Key * (0.42 * moonlight(at.xy)), lamps = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        vec3 way = LampAt[i].xyz - at;
        float near = length(way) * LampAt[i].w * (1.0 - 0.62 * Low), part = max(1.0 - near * near, 0.0);
        lamps += LampColour[i].rgb * (part * part * (0.42 + 0.50 * Low));
    }
    // Where there is little of it the meadow shines through.
    vec3 near = limited(light + lamps) * mix(vec3(0.66, 1.0, 0.80), vec3(0.80, 0.90, 1.0), smoothstep(0.10, 0.55, in_Colour.a));
    near = mix(near, Air.rgb * Strength.x + limited(lamps) * vec3(1.0, 0.92, 0.80), Air.a);
    // From far away it has two colours: that of the flames goes over into that of the night, and neither gets white.
    float much = 1.0 - exp(-1.2 * lamps.r);
    vec3 far = mix(limited(light) * vec3(0.80, 0.90, 1.0), vec3(0.54, 0.345, 0.165) * Strength.x, much);
    fog = vec4(mix(near, far, Low), in_Colour.a);
    on = vec4(at.xy, in_TextureCoord.y, max(Low, 0.75 * Air.a));
}
)";

constexpr const char* kFogFragment = R"(
varying vec4 fog;
varying vec4 on;
uniform float Fog;
uniform vec2 Wind;
void main() {
    // The wind drives it on, a gust a little further.
    vec2 at = on.xy - vec2(0.0, 26.0 * on.z) - vec2(-0.96, 0.28) * (Wind.x * 0.30);
    float much = noise(at / vec2(230.0, 120.0)).r;
#ifdef FULL
    much = mix(much, noise(at / vec2(90.0, 55.0) + vec2(Wind.x * 0.0004, much * 0.3)).g, 0.38 - 0.26 * on.w);
#endif
    much = mix(smoothstep(0.30, 0.78, much), 0.28 + 0.66 * smoothstep(0.10, 0.95, much), on.w) * smoothstep(0.0, 0.30, on.z) * (1.0 - smoothstep(0.35, 1.0, on.z));
    gl_FragColor = shown(fog.rgb, min(much * fog.a * Fog, 0.85));
}
)";

}  // namespace beyond
