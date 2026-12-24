// The shaders that prepare the floors: the slopes in the game's drawings, and shadows.
#pragma once

namespace beyond {

// Bright pixels of a drawing stand out, dark ones lie deeper. This finds the slope between them at each pixel of the game: across and
// down it in red and green, and in blue how deep it lies. What stands also gets round towards its edges, and there alpha tells how far
// from the edge a pixel is.
constexpr const char* kStructureFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform vec4 Part;      // the first and the last place of this picture on the canvas
uniform vec2 Canvas;    // 1 / its size
vec4 at(vec2 aside) { return texture2D(gm_BaseTexture, clamp(place + aside * Canvas, Part.xy, Part.zw)); }
float height(vec4 pixel, float here) { return pixel.a < 0.02 ? here : mix(here, dot(pixel.rgb, vec3(0.3, 0.6, 0.1)) / pixel.a, pixel.a); }
void main() {
    float here = height(at(vec2(0.0)), 0.0);
    vec4 w = at(vec2(-1.0, 0.0)), e = at(vec2(1.0, 0.0)), n = at(vec2(0.0, -1.0)), s = at(vec2(0.0, 1.0));
    vec4 ww = at(vec2(-2.0, 0.0)), ee = at(vec2(2.0, 0.0)), nn = at(vec2(0.0, -2.0)), ss = at(vec2(0.0, 2.0));
    vec4 near = vec4(height(w, here), height(e, here), height(n, here), height(s, here));
    vec4 far = vec4(height(ww, here), height(ee, here), height(nn, here), height(ss, here));
    float mean = (here * 2.0 + dot(near, vec4(1.0)) + dot(far, vec4(0.5))) / 8.0, deep = clamp((mean - here) / (mean + 0.10) * 1.5, 0.0, 1.0), inner = 1.0;
    vec2 slope = (vec2(near.x - near.y, near.z - near.w) * 0.60 + vec2(far.x - far.y, far.z - far.w) * 0.34) / (mean + 0.14);
#ifdef STANDS
    vec4 wide = vec4(at(vec2(-4.0, 0.0)).a, at(vec2(4.0, 0.0)).a, at(vec2(0.0, -4.0)).a, at(vec2(0.0, 4.0)).a);
    vec4 most = vec4(at(vec2(-6.5, 0.0)).a, at(vec2(6.5, 0.0)).a, at(vec2(0.0, -6.5)).a, at(vec2(0.0, 6.5)).a);
    vec2 round = vec2(w.a - e.a, n.a - s.a) * 0.16 + vec2(ww.a - ee.a, nn.a - ss.a) * 0.22 + vec2(wide.x - wide.y, wide.z - wide.w) * 0.24 +
                 vec2(most.x - most.y, most.z - most.w) * 0.20;
    inner = (w.a + e.a + n.a + s.a + ww.a + ee.a + nn.a + ss.a + dot(wide, vec4(1.0))) / 12.0;
    slope = slope * 0.55 - round;
#endif
    gl_FragColor = vec4(clamp(slope, -1.0, 1.0) * 0.5 + 0.5, deep, inner);
}
)";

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
// away. Higher up its edges are softer and it is lighter.
constexpr const char* kShapeFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform vec2 Canvas;    // 1 / the size of the page of figures
float there(vec2 aside) { return texture2D(gm_BaseTexture, place + aside * (0.35 + 3.4 * tint.r) * Canvas).a; }
void main() {
    float shape = (there(vec2(0.0)) * 2.0 + there(vec2(-1.0, 0.4)) + there(vec2(0.4, 1.0)) + there(vec2(1.0, -0.4)) + there(vec2(-0.4, -1.0))) / 6.0;
    gl_FragColor = vec4(0.0, tint.gba) * (shape * (1.0 - 0.45 * tint.r));
}
)";

}  // namespace beyond
