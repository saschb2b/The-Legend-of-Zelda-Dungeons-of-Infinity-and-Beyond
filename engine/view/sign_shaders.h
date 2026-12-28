// The shader of the signs by which one knows an effect in the game: its stars, balls of light, bursts, hoops, small bolts and the skull (particles.h).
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
varying vec4 how;       // which one, its state, half its size, and its number of dots, or whether a ball is of water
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
// hotter. Cold light gets deeper, and paler. What has no colour is grey there.
vec3 shining(float heat, float wet) {
    vec3 hue = mix(vec3(0.40, 0.50, 0.88), vec3(0.92, 0.42, 0.28), step(tint.b, tint.r));
    vec3 rim = tint.rgb * mix(vec3(0.58, 0.52, 0.52), hue, smoothstep(0.06, 0.24, abs(tint.r - tint.b)));
    vec3 pale = mix(mix(tint.rgb, vec3(1.0), 0.50), min(tint.rgb * vec3(1.1, 1.7, 1.3), 1.0), smoothstep(0.05, 0.25, tint.g - tint.b) * step(tint.g, tint.r));
    vec3 seen = mix(rim, tint.rgb, smoothstep(0.08, 0.34, heat));
    seen = mix(seen, pale, smoothstep(0.42, 0.66, heat));
    return mix(seen, mix(vec3(1.0), vec3(max(tint.r, max(tint.g, tint.b))), wet), smoothstep(0.74, 0.98, heat));
}
// Four fine rays that run out of a white core. They are pale, with a breath of its colour, and each of them ends in nothing. Or as plump as the leaves of a
// clover, bent like those of a pinwheel, and white in a rim of its colour. How far outside of it this is, and how hot.
float ending = 1.0;     // what is left of a ray towards its end
vec2 star(float size, float plump) {
    float bent = 0.7 * plump * length(on) / size, cosine = cos(bent), sine = sin(bent);
    vec2 way = abs(vec2(on.x * cosine + on.y * sine, on.y * cosine - on.x * sine));
    float along = max(way.x, way.y) / size, aside = min(way.x, way.y), ends = max(1.0 - along, 0.0);
    float wide = size * mix(0.03 + 0.15 * ends * ends * ends, 0.60 * sqrt(ends), plump) * step(along, 1.0), deep = min(wide - aside, ends * size);
    ending = mix(smoothstep(0.0, 0.62, ends), 1.0, min(plump * 4.0, 1.0));
    return vec2(max(aside - wide, (along - 1.0) * size), mix(0.36 + 0.74 * ends, 0.20 + 0.56 * deep, plump));
}
// One that glows, the smaller the less, or one that is clear: its shell has the colour, it is deep inside, and the light stands in it.
// A great one is white and has a rim, which is as wide for all of them.
vec2 orb(float size, float clear) {
    vec2 at = on / size, away = at - vec2(-0.12, -0.16);
    float far = length(at), shell = 0.36 * smoothstep(0.40, 0.66, far), gleam = 0.80 * smoothstep(0.42, 0.10, length(away));
    float heat = mix((1.0 - far) * (0.80 + 0.62 * smoothstep(2.0, 4.0, size)), (1.0 - far) * size * 0.25 - 0.05, smoothstep(4.5, 6.5, size));
    return vec2((far - 1.0) * size, mix(heat, max(shell, gleam), clear));
}
// A round core whose rim has two teeth on each side, and at each corner a ray with a white tip. Or a ball with four long flares.
vec2 burst(float size, float flares) {
    vec2 at = on / size;
    float square = max(dot(at, at), 0.0001), far = sqrt(square), two = (at.x * at.x - at.y * at.y) / square;
    float four = 2.0 * two * two - 1.0, eight = 2.0 * four * four - 1.0, corner = max(-four, 0.0), narrow = two * two;
    eight *= eight;
    corner *= corner;
    corner *= corner;
    narrow *= narrow;
    narrow *= narrow;
    narrow *= narrow;
    float rays = 0.66 + 0.15 * (1.0 - eight) * step(0.0, four) + 0.34 * corner, long_ones = 0.56 + 0.08 * eight + 0.30 * narrow * narrow + 0.10 * narrow;
    float edge = mix(rays, long_ones, flares), tip = corner * (1.0 - smoothstep(0.04, 0.13, abs(far - 0.86)));
    return vec2((far - edge) * size, mix(max(0.98 - 3.4 * (far - 0.47), tip), (1.0 - far / edge) * 2.1, flares));
}
// A small bolt that flies with its thick end first. In its middle it makes a step aside.
vec2 bolt(float size) {
    float along = on.x / size, square = along * along, off = abs(on.y / size - 0.11 * (smoothstep(-0.16, 0.16, along) * 2.0 - 1.0));
    float wide = (0.27 + 0.13 * along) * (1.0 - square * mix(1.0, square, step(0.0, along))) * (0.92 + 0.20 * smoothstep(0.0, 0.12, square));
    return vec2(max(off - wide, abs(along) - 1.0) * size, 1.05 - 1.0 * off / max(wide, 0.01));
}
// It opens, and gets thinner. In the end only dots of it are left. It is hotter inside, and a great one is white like a ball of that size.
vec2 hoop(float size, float thin, float dots) {
    float large = smoothstep(9.0, 12.0, size), half_wide = mix(size * mix(0.16, 0.27, large), 0.45 + 0.02 * size, thin), off = length(on) - size + half_wide;
    float broken = dots > 0.5 ? (dots > 4.5 ? 0.35 : 0.0) + 1.2 * cos(atan(on.y, on.x) * dots) : -1.0;  // four are long
    float great = (half_wide - abs(off)) * 0.33 + 0.18 * smoothstep(0.5, -0.5, off) - 0.05;
    return vec2(max(abs(off) - half_wide, broken), mix(min(0.34 - 0.5 * off / half_wide, 0.68), great, large * (1.0 - thin)));
}
// On crossed bones, each end of which is two knobs. It is the cloud in which an enemy ends, so its eyes are only as deep as its rim.
vec2 skull(float size) {
    vec2 at = on * 8.0 / size, side = vec2(abs(at.x), at.y), chin = max(abs(side - vec2(0.0, 2.2)) - vec2(3.4, 2.0), 0.0);
    float head = min(length(at + vec2(0.0, 1.3)) - 6.7, length(chin) - 1.6);
    float high = min(length(side - vec2(4.9, -6.4)), length(side - vec2(6.4, -4.9))), low = min(length(side - vec2(6.3, 3.5)), length(side - vec2(4.9, 5.4)));
    float bones = min(high, low) - 1.8, heat = mix(0.08 - 0.42 * head, 0.05 - 0.85 * bones, smoothstep(-0.2, 0.2, head));
    float eye = length((side - vec2(2.6, -1.8)) / vec2(2.0, 2.6)), mouth = max(side.x / 1.1, abs(at.y - 4.3) / 1.4);
    heat = mix(0.24, heat, smoothstep(0.70, 1.15, eye) * smoothstep(0.75, 1.25, mouth));
    return vec2(min(head, bones) * size / 8.0, heat);
}
void main() {
    float which = how.x, size = how.z, wet = step(0.5, how.w) * step(abs(which - 1.0), 0.5);
    vec2 seen = which < 0.5 ? star(size, how.y) : which < 1.5 ? orb(size, how.y) : which < 2.5 ? burst(size, how.y) : which < 3.5 ? bolt(size) : which < 4.5 ? hoop(size, how.y, how.w) : skull(size);
    float soft = 0.25 + 0.5 * Fine, inside = (1.0 - smoothstep(-soft, soft, seen.x)) * ending, air = max(1.0 - max(seen.x, 0.0) * 0.5, 0.0) * ending;
    air *= air * (1.0 - smoothstep(size, size + 2.0, max(abs(on.x), abs(on.y)) * 0.8)) * (1.0 - wet);
    // On a display with HDR a large one is calmer than a small one.
    vec3 light = brighter(shining(seen.y, wet), 1.45 - 0.10 * smoothstep(7.0, 12.0, size), smoothstep(0.50, 0.98, seen.y) * (1.0 - wet) * step(which, 4.5));
    gl_FragColor = (vec4(light, 0.94) * inside + vec4(tint.rgb * (0.34 * air * (1.0 - inside)), 0.0)) * tint.a;
}
)";

}  // namespace beyond
