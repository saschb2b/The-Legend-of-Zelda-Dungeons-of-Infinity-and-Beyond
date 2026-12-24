// The shader of the signs by which one knows an effect in the game: its stars, balls of light, bursts, hoops and small bolts (particles.h).
// They have the form, the size and the colours of its drawings, and are as fine as the screen: a white core, the colour, a deeper rim, and
// a little light in the air around them. They cover what is behind them, or none of them would keep its colour on a bright floor.
#pragma once

namespace beyond {

// u and v hold two whole numbers each time, like in particle_shaders.h: which sign it is and its state, how far it is turned and its size.
constexpr const char* kSignVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 on;        // from its middle, in pixels of the game, as it is turned
varying vec4 tint;
varying vec4 how;       // which one, its state, half its size, and its number of dots
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    vec2 number = floor(in_TextureCoord * 0.5);
    how = vec4(mod(number.x, 16.0), floor(number.x / 16.0) / 255.0, floor(number.y / 64.0) / 8.0, mod(number.y, 64.0));
    vec2 at = ((in_TextureCoord - number * 2.0) * 2.0 - 1.0) * (how.z + 2.0);
    float turn = how.w * 0.0981748 * step(how.x, 3.5);  // a hoop has dots instead
    on = vec2(at.x * cos(turn) + at.y * sin(turn), at.y * cos(turn) - at.x * sin(turn));
    tint = in_Colour;
}
)";

constexpr const char* kSignFragment = R"(
varying vec2 on;
varying vec4 tint;
varying vec4 how;
uniform float Fine;     // a pixel of the canvas, in pixels of the game
// From its rim to its core, which is too bright for a colour. What is golden or red gets redder where it is less hot, and yellow where it is
// hotter. Cold light gets deeper, and paler.
vec3 shining(float heat) {
    vec3 rim = tint.rgb * mix(vec3(0.40, 0.50, 0.88), vec3(0.92, 0.42, 0.28), step(tint.b, tint.r));
    vec3 pale = mix(mix(tint.rgb, vec3(1.0), 0.50), min(tint.rgb * vec3(1.1, 1.7, 1.3), 1.0), smoothstep(0.05, 0.25, tint.g - tint.b) * step(tint.g, tint.r));
    vec3 seen = mix(rim, tint.rgb, smoothstep(0.08, 0.34, heat));
    seen = mix(seen, pale, smoothstep(0.42, 0.66, heat));
    return mix(seen, vec3(1.0), smoothstep(0.74, 0.98, heat));
}
// Four points, thin like those of a cross, or as plump as the leaves of a clover. How far outside of it this is, and how hot.
vec2 star(float size, float plump) {
    vec2 way = abs(on);
    float along = max(way.x, way.y) / size, aside = min(way.x, way.y), ends = max(1.0 - along, 0.0);
    float wide = size * mix(0.05 + 0.17 * ends, 0.48 * sqrt(ends), plump) * step(along, 1.0), off = aside / max(wide, 0.01);
    return vec2(max(aside - wide, (along - 1.0) * size), (mix(0.08, 0.26, plump) + 0.95 * ends) * (1.0 - off * off));
}
// One that glows, the smaller the less, or one that is clear: its shell has the colour, it is deep inside, and the light stands in it.
vec2 orb(float size, float clear) {
    vec2 at = on / size, away = at - vec2(-0.12, -0.16);
    float far = length(at), shell = 0.36 * smoothstep(0.40, 0.66, far), gleam = 0.80 * smoothstep(0.42, 0.10, length(away));
    return vec2((far - 1.0) * size, mix((1.0 - far) * mix(0.80, 1.25, smoothstep(2.0, 4.5, size)), max(shell, gleam), clear));
}
// A ball with small teeth that is nearly a square, or one with four long flares.
vec2 burst(float size, float flares) {
    vec2 at = on / size;
    float square = max(dot(at, at), 0.0001), far = sqrt(square), two = (at.x * at.x - at.y * at.y) / square;
    float four = 2.0 * two * two - 1.0, teeth = 2.0 * four * four - 1.0, narrow = two * two;
    narrow *= narrow;
    narrow *= narrow;
    narrow *= narrow;
    float edge = mix(0.79 - 0.09 * four, 0.56, flares) + mix(0.12, 0.08, flares) * teeth * teeth + flares * (0.30 * narrow * narrow + 0.10 * narrow);
    return vec2((far - edge) * size, (1.0 - far / edge) * 2.1);
}
// A small bolt that flies with its tip first.
vec2 bolt(float size) {
    float along = on.x / size, zig = 0.24 * (abs(fract(along * 0.85 + 0.5) * 2.0 - 1.0) * 2.0 - 1.0), wide = 0.27 * (1.0 - along * along);
    float off = abs(on.y / size - zig);
    return vec2(max((off - wide) * 0.8, abs(along) - 1.0) * size, 1.05 - 1.1 * off / max(wide, 0.01));
}
// It opens, and gets thinner. In the end only dots of it are left. It is hotter inside.
vec2 hoop(float size, float thin, float dots) {
    float half_wide = mix(0.24 * size, 0.45 + 0.02 * size, thin), off = length(on) - size + half_wide;
    float broken = dots > 0.5 ? 0.35 - 0.9 * cos(atan(on.y, on.x) * dots) : -1.0;
    return vec2(max(abs(off) - half_wide, broken), min(0.34 - 0.5 * off / half_wide, 0.68));
}
void main() {
    float which = how.x, size = how.z;
    vec2 seen = which < 0.5 ? star(size, how.y) : which < 1.5 ? orb(size, how.y) : which < 2.5 ? burst(size, how.y) : which < 3.5 ? bolt(size) : hoop(size, how.y, how.w);
    float soft = 0.25 + 0.5 * Fine, inside = 1.0 - smoothstep(-soft, soft, seen.x), air = max(1.0 - max(seen.x, 0.0) * 0.5, 0.0);
    air *= air * (1.0 - smoothstep(size, size + 2.0, max(abs(on.x), abs(on.y)) * 0.8));
    gl_FragColor = (vec4(shining(seen.y), 0.94) * inside + vec4(tint.rgb * (0.34 * air * (1.0 - inside)), 0.0)) * tint.a;
}
)";

}  // namespace beyond
