// How a shader reads the skin of a surface (skin_painter.h) from the canvas that has those of all flat pictures (structure.h).
#pragma once

namespace beyond {

constexpr const char* kSkin = R"(
uniform sampler2D Structure;  // red and green: from where the picture is read. Blue: how high it is. Alpha: how much brighter than its drawing
uniform vec4 OnSkin;          // a place on the canvas of the flat pictures and the first two, times the last two, is its place there, from 0 to 1
#define TEXELS 3.0
#ifdef AROUND
#define TO_STONES vec2(0.0, -608.0)  // which come first for that eye (Structure::top_of_stones)
#else
#define TO_STONES vec2(0.0)
#endif
vec4 skin = vec4(0.5);
vec2 slope_there = vec2(0.0);  // how the surface falls to the right and down
// `at` counts the pixels of that canvas, and so does the result: the place where the picture is read. The stones of walls and what else
// lies below the pictures stays where it is when the camera moves.
vec2 read_skin(vec2 at) {
    vec2 on = (at + (at.y > 607.9 && at.y < 752.0 ? TO_STONES : OnSkin.xy)) * OnSkin.zw, next = OnSkin.zw / TEXELS;
    skin = texture2D(Structure, on);
    slope_there = (skin.bb - vec2(texture2D(Structure, on + vec2(next.x, 0.0)).b, texture2D(Structure, on + vec2(0.0, next.y)).b)) * 2.2;
    return at + (skin.rg - 0.50196) * 3.5;
}
// How deep it lies, from 0 to 1
float depth_there() { return clamp((0.47 - skin.b) * 2.2, 0.0, 1.0); }
)";

// The same for the lighter qualities (skin_texture.h).
constexpr const char* kSkinPlain = R"(
uniform sampler2D Structure;  // red and blue: from where the picture is read. Green: how bright it is there
uniform vec4 OnSkin;
#ifdef AROUND
#define TO_STONES vec2(0.0, -608.0)  // which come first for that eye (Structure::top_of_stones)
#else
#define TO_STONES vec2(0.0)
#endif
float skin_tone = 1.0;        // how much brighter than its drawing
float skin_own = 0.0;         // 1 where it keeps its colours in every area
vec2 read_skin(vec2 at) {
    vec3 skin = texture2D(Structure, (at + (at.y > 607.9 && at.y < 752.0 ? TO_STONES : OnSkin.xy)) * OnSkin.zw).rgb;
    skin_tone = skin.g * 1.3125 + 0.33333;
    skin_own = step(skin.r, 0.016);
    return at + (skin.rb * 31.0 - 16.0) * (0.11667 - 0.11667 * skin_own);
}
)";

// The picture of something without its black lines: each of their pixels shows another one (thing_skins.h).
constexpr const char* kWithoutLinesFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;  // red and green: how far away that is, in steps of 32 from the middle
uniform sampler2D Drawn;
uniform vec4 Part;      // where the picture begins on that canvas, and its size
uniform vec2 Pixel;     // one of it
void main() {
    vec2 way = floor((texture2D(gm_BaseTexture, place).rg * 255.0 - 128.0) / 32.0 + 0.5);
    gl_FragColor = texture2D(Drawn, Part.xy + place * Part.zw + way * Pixel);
}
)";

// Drawings that are finer than the game's (Atlas::fine) are read as they are. This only finds how high they are: bright stands out.
constexpr const char* kFineSkinFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform vec4 Part;      // the first and the last place of this picture on the canvas
uniform vec2 Canvas;    // 1 / its size
vec2 bright = vec2(0.0);  // and how much is there at all
void look(float across, float down, float much) {
    vec4 pixel = texture2D(gm_BaseTexture, clamp(place + vec2(across, down) * Canvas, Part.xy, Part.zw));
    bright += vec2(dot(pixel.rgb, vec3(0.3, 0.6, 0.1)), pixel.a) * much;
}
void main() {
    look(0.0, 0.0, 1.0);
    look(0.35, 0.0, 0.5); look(-0.35, 0.0, 0.5); look(0.0, 0.35, 0.5); look(0.0, -0.35, 0.5);
    vec2 here = bright;
    look(1.6, 0.0, 0.7); look(-1.6, 0.0, 0.7); look(0.0, 1.6, 0.7); look(0.0, -1.6, 0.7);
    look(1.8, 1.8, 0.5); look(-1.8, 1.8, 0.5); look(1.8, -1.8, 0.5); look(-1.8, -1.8, 0.5);
    float mean = bright.x / max(bright.y, 0.01), high = here.y < 0.01 ? 0.0 : (here.x / here.y - mean) / (mean + 0.14) * 1.7;
    gl_FragColor = vec4(0.50196, 0.50196, 0.50196 + 0.5 * high / (1.0 + abs(high)), 0.50196);
}
)";

}  // namespace beyond
