// The shaders that prepare the floors: the shadows on them.
#pragma once

namespace beyond {

// Dark where something touches a floor. The corners are those of feet (props.h).
constexpr const char* kTouchVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 touch;     // from the middle, how dark it is there, and whether it is round
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy, 0.0, 1.0);
    touch = vec4(in_TextureCoord, in_Colour.r, in_Colour.b);
}
)";
constexpr const char* kTouchFragment = R"(
varying vec4 touch;
void main() {
    vec2 way = abs(touch.xy);
    float far = mix(max(way.x, way.y), length(way), step(0.5, touch.w));
    gl_FragColor = vec4(touch.z * (1.0 - smoothstep(0.30, 1.0, far)), 0.0, 0.0, 0.0);
}
)";

// The shade of walls that stand between the main light and the floor. That of a steep face towards the light would lie inside of its own wall. The
// place is left free for the shadows that climb it (relief_shaders.h).
constexpr const char* kWallShadeVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
uniform mat4 gm_Matrices[5];
uniform vec3 Fall;      // for every pixel of height, and the height of the floor
varying vec2 high;      // and whether it is such a face
void main() {
    const float kRound = 3.0;  // the edges of walls, which take no shadow of what lies on top
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    float up = sqrt(max(1.0 - dot(aside, aside), 0.0));
    high = vec2(in_Position.z - Fall.z, smoothstep(0.02, 0.12, -dot(aside, Fall.xy)) * (1.0 - smoothstep(0.35, 0.55, up)));
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy + Fall.xy * (high.x + kRound * up), 0.0, 1.0);
}
)";
constexpr const char* kWallShadeFragment = R"(
varying vec2 high;
void main() { gl_FragColor = vec4(0.0, 0.0, 0.0, clamp(high.x / 3.0, 0.0, 1.0) * (1.0 - high.y)); }
)";

// The shape of something that stands, laid down on the floor. Red says how far above its feet a point is, the other colours whose light it takes
// away. Higher up its edges are softer and it is lighter. Of what lies in the air, with BELOW, it is the mark straight under it, which takes some of all light.
constexpr const char* kShapeFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform vec2 Canvas;    // 1 / the size of the page of figures
float there(vec2 aside) { return texture2D(gm_BaseTexture, place + aside * (0.35 + 3.4 * tint.r) * Canvas).a; }
void main() {
    float shape = (there(vec2(0.0)) * 2.0 + there(vec2(-1.0, 0.4)) + there(vec2(0.4, 1.0)) + there(vec2(1.0, -0.4)) + there(vec2(-0.4, -1.0))) / 6.0;
#ifdef BELOW
    gl_FragColor = vec4(tint.a * min(shape * 1.3, 1.0), 0.0, 0.0, 0.0);
#else
    gl_FragColor = vec4(0.0, tint.gba) * (shape * (1.0 - 0.45 * tint.r));
#endif
}
)";

}  // namespace beyond
