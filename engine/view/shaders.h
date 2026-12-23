// The shaders of the scene, in the GLSL ES 1.00 that every platform's graphics accept. shader_set.cpp puts them together from the
// pieces here.
//
// With LIT defined they are those for real light, which light_shaders.h lays out in a picture of its own. Without it the look is that
// of the smallest quality, with nothing but a little shade on every slope.
#pragma once

namespace beyond {

constexpr const char* kLit = "#define LIT\n";
constexpr const char* kBest = "#define FULL\n";  // the best quality

constexpr const char* kPrecision = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
)";

// Before anything else in a shader that uses them.
constexpr const char* kDerivatives = "#ifdef GL_OES_standard_derivatives\n#extension GL_OES_standard_derivatives : enable\n#endif\n";

// Reads a canvas so that its pixels stay sharp however large they are shown: between two of them there is a soft edge as wide as a
// pixel of the target. `at` counts the pixels of the canvas, and so does the result.
constexpr const char* kSharp = R"(
uniform vec3 Canvas;    // 1 / its size, and how many pixels of the target show one of it
vec2 sharp(vec2 at) {
    vec2 seam = floor(at + 0.5);
    return seam + clamp((at - seam) * Canvas.z, -0.5, 0.5);
}
)";

// Nothing burns out: the brighter a colour is, the slower it gets closer to white. The canvas of the scene keeps some room above white,
// which is only for what shines by itself.
constexpr const char* kSoftened = R"(
vec3 softened(vec3 colour, float shines) {
    vec3 over = clamp(colour - 0.82, 0.0, 0.457);
    return (min(colour, 0.82) + over * (0.69 - 0.755 * over)) * (0.8 + 0.2 * shines);
}
)";

// A pixel in its light, of which alpha says whether it burns by itself. That of the pixel said what a floor is made of
// (Scene::mark), and from here on only how much of it there is.
constexpr const char* kLight = R"(
uniform sampler2D Light;
vec4 lit(vec4 pixel, vec4 light) {
    pixel.a = min(pixel.a * 1.07, 1.0);
    vec3 colour = pixel.rgb * light.rgb * 2.0;
#ifdef FULL
    colour += vec3(0.56, 0.54, 0.48) * (smoothstep(0.72, 1.0, min(light.r, min(light.g, light.b))) * pixel.a);
#endif
    return vec4(softened(colour, light.a), pixel.a);
}
)";

// Drapes the flat picture of a floor over the heights of the room. relief.h says what the corners carry.
constexpr const char* kReliefVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Edges;     // the part of the room that can be shown: its corner and its size
uniform vec4 Flat;      // where that corner lies on the canvas with the flat pictures, and the way for one pixel of the game, in its pixels
uniform vec4 Beside;    // the same in the picture of the light, or on the canvas of the shadows, from 0 to 1
varying vec2 place;     // from that corner
varying vec2 at;        // on the canvas
varying vec2 at_beside;
varying vec3 tone;      // how bright the slope is, how much is there at all, and whether water can stand on it
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    place = in_Position.xy - Edges.xy;
    at = Flat.xy + place * Flat.zw;
    at_beside = Beside.xy + place * Beside.zw;
    float level = smoothstep(0.85, 0.97, sqrt(1.0 - min(dot(in_TextureCoord, in_TextureCoord), 1.0)));
    tone = vec3(in_Colour.rg, level * step(in_Position.z, 6.0));
}
)";
constexpr const char* kReliefFragment = R"(
varying vec2 place;
varying vec2 at;
varying vec2 at_beside;
varying vec3 tone;
uniform sampler2D gm_BaseTexture;
uniform vec4 Edges, Flat;
uniform vec4 Inside;    // the first and the last place of the room on the canvas
uniform vec2 Rim;       // whether these are the walls around the room, which go on past its edges, and whether that ends at the top
#ifdef LIT
uniform vec4 Cell;      // the part of the picture of the light that belongs to this floor
uniform vec4 Water;     // how much there is of water on the floor, puddles and polish, and the time
uniform float Pools;    // and of water in pools
#ifdef FULL
uniform sampler2D Mirror;  // what stands on both floors, upside down
uniform vec3 Screen;    // 1 / the size of the target, and which half of that belongs to this floor
// What stands on a floor mirrors in water, in puddles and in polished stone, but not in carpets, earth and pits.
vec3 wet(vec4 pixel, float water, vec2 world) {
    float pool = Water.y > 0.0 ? puddle(floor(world), pixel.rgb) * tone.z : 0.0, stirred = max(water, pool), drops = 0.0;
    if (Water.y * stirred > 0.0) drops = (ring(world, Water.w) + ring(world.yx + 31.0, Water.w * 0.83)) * stirred;
    float polish = Water.z * tone.z * (1.0 - smoothstep(0.0, 0.12, pixel.r - pixel.b)) * smoothstep(0.04, 0.16, pixel.g);
    float much = max(max(water * 0.42, pool * 0.46), polish);
    vec3 colour = mix(pixel.rgb, pixel.rgb * 0.38 + vec3(0.13, 0.22, 0.25) * pixel.a, pool * 0.85) + vec3(0.15, 0.20, 0.25) * drops;
    if (much <= 0.0) return colour;
    vec2 on = gl_FragCoord.xy * Screen.xy + waves(world, Water.w) * (stirred * 0.0022) + drops * 0.002;
    vec4 mirrored = texture2D(Mirror, vec2((clamp(on.x, 0.002, 0.998) + Screen.z) * 0.5, on.y));
    return colour * (1.0 - mirrored.a * much) + mirrored.rgb * mix(vec3(1.0), vec3(0.70, 0.90, 1.08), stirred) * much;
}
#endif
#else
uniform sampler2D Shadow;
uniform float Dark;     // how dark the shadows are
#endif
void main() {
    vec2 from = clamp(at, Inside.xy, Inside.zw), beside = at_beside;
    float seen = tone.y;
    if (Rim.x > 0.0) {
        // Past its edges the picture is mirrored. Raised parts at the bottom edge show up to 13 rows from below it.
        vec2 size = Edges.zw;
        from = Flat.xy + clamp(size - abs(abs(place) - size), vec2(0.125), size - 0.125) * Flat.zw;
        seen *= (1.0 - Rim.y * (1.0 - smoothstep(-2.0, 0.0, place.y))) * (1.0 - 0.45 * smoothstep(-2.0, 13.0, place.y - size.y));
#ifdef LIT
        beside = clamp(beside, Cell.xy, Cell.zw);
#endif
    }
    vec4 pixel = texture2D(gm_BaseTexture, sharp(from) * Canvas.xy);
#ifdef LIT
    if (Water.x + Water.y + Water.z + Pools > 0.0) {
        vec2 world = place + Edges.xy;
        float pool = is_pool(pixel), water = max(Water.x, Pools * pool) * tone.z * is_water(pixel);
        if (water > 0.0) {
            // The shore of a pool is darker. A floor that looks like water shows more of its drawing.
            vec3 colour = sea(pixel.rgb, floor(world), Water.w) * pixel.a;
            pixel.rgb = mix(pixel.rgb, colour, water * (0.60 + 0.26 * pool)) * (1.0 - 1.3 * pool * (1.0 - pool));
        }
#ifdef FULL
        pixel.rgb = wet(pixel, water, world);
#endif
    }
    pixel = lit(pixel, texture2D(Light, beside));
#else
    seen *= tone.x * (1.0 - Dark * texture2D(Shadow, beside).a);
#endif
    gl_FragColor = vec4(pixel.rgb * seen, pixel.a * tone.y);
}
)";

// What the corners of scenery carry (props.h), and the wind in it.
constexpr const char* kSceneryCorner = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Window;    // the part of the room whose tiles are on the canvas: its corner and its size
uniform vec4 Balls[5];  // for each kind: the middle of the crown over its foot, its radius to both sides and upwards, and how soft it is
uniform vec2 Wind;      // its strength and the time
float number(float byte) { return floor(byte * 255.0 + 0.5); }
float overhead() { return mod(number(in_Colour.g), 2.0); }
bool is_copy() { return mod(number(in_Colour.g), 4.0) > 1.5; }
int ball_kind() { return int(floor(number(in_Colour.g) / 4.0)); }
float height() { return number(in_Colour.b); }           // over the foot of what stands
float beside() { return number(in_Colour.a) - 128.0; }   // the middle of it
float sway() {
    vec4 crown = Balls[ball_kind()];
    return Wind.x * crown.w * max(height() - crown.x + crown.z, 0.0) *
           (sin(Wind.y * 0.031 + in_Position.x * 0.021 + in_Position.y * 0.017) + 0.5 * sin(Wind.y * 0.083 + in_Position.x * 0.05));
}
)";

constexpr const char* kSceneryVertex = R"(
uniform vec3 Lean;      // where a point comes for each pixel that it lies above its foot
uniform vec4 Flat;      // where the window for the tiles of both floors lies on the canvas, and its size there. The one for those overhead is beside it
uniform vec4 LightMap;  // the same in the picture of the light, from 0 to 1
#ifdef MIRRORED
uniform float Floor;    // the height of the one that mirrors it
#endif
varying vec2 at;        // in the window, in pixels of the canvas
varying vec3 corner;    // of the window there, and the light on this face
varying vec2 at_light;  // in the picture of the light
void main() {
    vec3 stands = in_Position + Lean * height();
    stands.x += sway();
#ifdef MIRRORED
    stands.z += 2.0 * (Floor - in_Position.z);
#endif
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
    vec2 place = (in_TextureCoord - Window.xy) / Window.zw, half_of_canvas = vec2(overhead(), 0.0);
    at = place * Flat.zw;
    corner = vec3(Flat.xy + half_of_canvas * Flat.zw, in_Colour.r);
    at_light = LightMap.xy + (place + half_of_canvas) * LightMap.zw;
}
)";
constexpr const char* kSceneryFragment = R"(
varying vec2 at;
varying vec3 corner;
varying vec2 at_light;
uniform sampler2D gm_BaseTexture;
uniform vec4 Flat;
void main() {
    vec2 from = sharp(at), inside = step(vec2(0.5), from) * step(from, Flat.zw - 0.5);
    vec4 pixel = texture2D(gm_BaseTexture, (corner.xy + from) * Canvas.xy);
    pixel.rgb *= corner.z;
#ifdef LIT
    // Its light ends where it does: nothing from beside it comes in.
    vec4 light = texture2D(Light, at_light);
    pixel = lit(pixel, vec4(light.rgb / max(light.a, 0.02), 0.0));
#endif
    gl_FragColor = pixel * (inside.x * inside.y);
}
)";

// Something flat, in one light. The edge that faces the strongest lamp is brighter.
constexpr const char* kFigureVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 v_vTexcoord;
varying vec4 tint;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    v_vTexcoord = in_TextureCoord;
    tint = in_Colour;
}
)";
constexpr const char* kFigureLight = R"(
uniform vec4 FigureLight;  // and whether it shines by itself
uniform vec3 FigureEdge;
uniform vec2 FigureWay;    // one pixel of the game towards the lamp, in pixels of the target
uniform vec4 FigureForm;   // how round it looks, the row of its feet and 1 / its height in the target, and the size of a pixel of the game there
float covered(vec2 beside) {
#ifdef GL_OES_standard_derivatives
    return texture2D(gm_BaseTexture, v_vTexcoord + dFdx(v_vTexcoord) * beside.x + dFdy(v_vTexcoord) * beside.y).a;
#else
    return 1.0;
#endif
}
vec4 in_light(vec4 pixel) {
    vec3 light = FigureLight.rgb;
#ifdef FULL
    if (FigureForm.x > 0.0) {
        // Darker towards the lower right edge and at the feet.
        vec2 near = vec2(1.25 * FigureForm.w, 0.0), far = near * 1.8;
        vec2 slope = vec2(covered(-near) - covered(near), covered(-near.yx) - covered(near.yx));
        slope += 0.7 * vec2(covered(-far) - covered(far), covered(-far.yx) - covered(far.yx));
        light *= 1.0 - FigureForm.x * dot(slope, vec2(0.45, 0.60));
        if (FigureForm.y > 0.0) light *= 0.90 + 0.21 * clamp((FigureForm.y - gl_FragCoord.y) * FigureForm.z, 0.0, 1.0);
    }
#endif
    light += FigureEdge * (1.0 - covered(FigureWay));
    return vec4(softened(pixel.rgb * light, FigureLight.a), pixel.a);
}
)";
constexpr const char* kFigureFragment = R"(
uniform sampler2D gm_BaseTexture;
varying vec2 v_vTexcoord;
)";
constexpr const char* kFigureMain = R"(
varying vec4 tint;
void main() { gl_FragColor = in_light(texture2D(gm_BaseTexture, v_vTexcoord) * tint); }
)";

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

// The soft glow that a room stands in, at a place of the picture.
constexpr const char* kGlow = R"(
uniform vec3 Back;
vec3 glow(vec2 at) { return Back * (0.8 - 0.64 * smoothstep(0.34, 0.66, length((at - vec2(0.5, 0.46)) * vec2(1.0, 0.95)))); }
)";
// Behind everything. Alpha is the row in the picture, which says the lens how far away it is.
constexpr const char* kBackVertex = R"(
attribute vec2 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 colour;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    colour = vec4(glow(in_TextureCoord), in_TextureCoord.y);
}
)";
constexpr const char* kBackFragment = "varying vec4 colour;\nvoid main() { gl_FragColor = colour; }\n";
// Where the ceiling of a room ends, over what lies below it.
constexpr const char* kBeyondVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
void main() { gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0); }
)";
constexpr const char* kBeyondFragment = R"(
uniform vec2 Screen;    // 1 / the size of the target
void main() { gl_FragColor = vec4(glow(gl_FragCoord.xy * Screen), 1.0); }
)";

// The light that falls on who has found something. It gets narrower up to where it comes from.
constexpr const char* kShaftFragment = R"(
varying vec2 place;
uniform vec3 Shaft;     // the height of its picture and how much of that is below the feet, both in heights of the whole one, and its strength
void main() {
    float up = (1.0 - place.y) * Shaft.x - Shaft.y, side = abs(place.x * 2.0 - 1.0) / (1.0 - up * 0.53);
    float ray = (1.0 - smoothstep(0.55, 1.0, side)) * smoothstep(-0.035, 0.03, up + 0.02 * sqrt(max(1.0 - side * side, 0.0)));
    gl_FragColor = vec4(vec3(0.80, 0.70, 0.48) * (ray * (0.17 - 0.10 * up) * Shaft.z), 1.0);
}
)";

// Turning rays behind something found: broad ones in gold and blue, a few thin ones, and a glow in the middle.
constexpr const char* kRaysFragment = R"(
varying vec2 place;
uniform vec2 Turning;   // the time, and how strong they are
float chance(float at) { return fract(sin(at * 12.9898 + 4.1) * 437.5453); }
vec4 rays(float turn, float far, float count, float seed, float thin) {
    float at = turn * count, cell = mod(floor(at), count), side = abs(fract(at) - 0.5);
    float a = chance(cell + seed), b = chance(cell * 1.7 + seed + 31.0), blink = 0.65 + 0.35 * sin(Turning.x * (0.05 + 0.06 * a) + b * 6.2832);
    float wide = thin > 0.0 ? thin / max(far, 0.05) : 0.16 + 0.22 * a;
    float ray = (1.0 - smoothstep(wide * 0.35, wide, side)) * (1.0 - smoothstep(0.30 * (0.4 + b), 0.42 + 0.55 * b, far)) * blink * step(0.25, b);
    return vec4(mix(vec3(1.0, 0.80, 0.42), vec3(0.62, 0.80, 1.0), step(0.55, a)), 1.0) * ray;
}
void main() {
    vec2 way = place * 2.0 - 1.0;
    float far = length(way), turn = atan(way.y, way.x) * 0.1591549 + 0.5;
    vec3 sum = rays(fract(turn + Turning.x * 0.00035), far, 19.0, 3.0, 0.0).rgb * 0.75 + rays(fract(turn - Turning.x * 0.0002), far * 0.72, 11.0, 57.0, 0.022).rgb * 0.9;
    // Who holds it stands right below and stays visible.
    float holder = smoothstep(-0.02, 0.14, way.y) * (1.0 - smoothstep(0.10, 0.24, abs(way.x))) * (1.0 - smoothstep(0.40, 0.62, way.y));
    sum *= smoothstep(0.03, 0.16, far) * (1.0 - 0.80 * holder);
    float glow = exp(far * far * -42.0) * (1.0 - 0.75 * holder);
    gl_FragColor = vec4((sum * 0.34 + vec3(0.42, 0.62, 1.0) * glow * 0.42) * Turning.y, 1.0);
}
)";

}  // namespace beyond
