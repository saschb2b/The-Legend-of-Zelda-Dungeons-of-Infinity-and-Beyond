// The shader of particles that are more than a square (particles.h). All of them are drawn with it at once, so the corners say what they
// are. Smoke and fire have the size of the game's pixels, light is soft.
#pragma once

namespace beyond {

// u and v hold two whole numbers each time, and which corner this is: the shape and how far its life has gone, the seed and the size.
constexpr const char* kParticleVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 on;        // from its middle, in pixels of the game
varying vec4 tint;
varying vec4 how;       // shape, how far its life has gone, half its size, seed
varying vec4 balls;     // where four of them are around the one in the middle
varying vec4 others;
vec2 way(float turn, float far) { return vec2(cos(turn), sin(turn) * 0.85) * far; }
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    vec2 number = floor(in_TextureCoord * 0.5);
    how = vec4(mod(number.x, 16.0), floor(number.x / 16.0) / 255.0, floor(number.y / 64.0) / 8.0, mod(number.y, 64.0));
    on = ((in_TextureCoord - number * 2.0) * 2.0 - 1.0) * (how.z + 1.0);
    tint = in_Colour;
    float turn = how.w * 2.4, far = 0.36 + 0.26 * how.y;
    balls = vec4(way(turn, far), way(turn + 1.9, far * 0.92));
    others = vec4(way(turn + 3.3, far * 1.08), way(turn + 4.8, far * 0.96));
}
)";

constexpr const char* kParticleFragment = R"(
varying vec2 on;
varying vec4 tint;
varying vec4 how;
varying vec4 balls;
varying vec4 others;
uniform float Time;
uniform float Fine;     // a pixel of the canvas, in pixels of the game
vec3 best;              // the way from the middle of the ball that is in front, and how much it stands out
void ball(vec2 away, float wide) {
    away /= wide;
    float high = 1.0 - dot(away, away);
    if (high > best.z) best = vec3(away, high);
}
void add_balls(vec2 at) {
    float wide = 0.62 - 0.22 * how.y;
    best = vec3(0.0, 0.0, -1.0);
    ball(at, wide * 1.08);
    ball(at - balls.xy, wide);
    ball(at - balls.zw, wide * 0.86);
    ball(at - others.xy, wide * 0.94);
    ball(at - others.zw, wide * 0.76);
}
// From its darkest edge to its core.
vec3 burning(float heat, vec3 colour) {
    vec3 hot = min(colour * 1.8, vec3(1.0));
    return heat > 0.78 ? mix(hot, vec3(1.0), 0.72) : heat > 0.50 ? hot : heat > 0.24 ? colour : colour * vec3(0.72, 0.42, 0.50);
}
// A leaf of the crowns with its stem on the left, or a twig. Its halves lie in different light, and its lower side is pale.
vec4 leaf(vec2 at, float size, float state, float seed) {
    float pale = step(127.5, state), blur = Fine / size + (state - 128.0 * pale) / 127.0;
    at.y += 0.10 * at.x * at.x - 0.04;
    float along = clamp(at.x * 0.5 + 0.5, 0.0, 1.0), off = abs(at.y), wide = 2.2 * along * (1.0 - along) * (1.3 - 0.6 * along);
    wide = seed < 6.0 ? 0.07 + 0.10 * step(0.55, along) * step(along, 0.72) : wide * (1.0 + 0.16 * (fract(along * 6.0) - 0.5));
    float inside = 1.0 - smoothstep(wide - blur * 0.5, wide + blur, off), stem = (1.0 - smoothstep(0.03, 0.05 + blur, off)) * step(at.x, -0.6);
    float rib = 1.0 - smoothstep(0.02, 0.07 + blur, off), veins = smoothstep(0.30, 0.0, abs(fract(along * 5.0 - off * 2.2) - 0.5)) * 0.10;
    float light = (at.y < 0.0 ? 1.16 : 0.80) + 0.40 * rib - veins + 0.45 * pale;
    vec3 tone = seed < 6.0 ? vec3(0.62, 0.40, 0.30) : mix(vec3(1.0), vec3(1.18, 1.02, 0.95), pale);
    float ends = 1.0 - smoothstep(1.0 - blur, 1.0 + blur, abs(at.x));
    return vec4(tone * light, 1.0) * (max(inside, stem) * ends / (1.0 + 1.5 * (blur - Fine / size)));
}
// A broken stone: a flat face and six sides around it, each in its own light.
float stone(vec2 at, float turned) {
    float nearest = -1.0;
    vec2 side = vec2(0.0);
    for (int i = 0; i < 6; i++) {
        float number = float(i), turn = number * 1.0472 + turned;
        vec2 way = vec2(cos(turn), sin(turn));
        float off = dot(at, way) - 0.60 - 0.34 * fract(sin(number * 7.13 + how.w * 3.71) * 43.7);
        if (off > nearest) {
            nearest = off;
            side = way;
        }
    }
    return nearest > 0.12 ? 0.0 : nearest > -0.30 ? 0.74 - 0.38 * dot(side, vec2(0.42, 0.90)) : 0.98;
}
float roll(vec2 cell) { return fract(sin(dot(cell, vec2(1.27, 3.11)) + how.w) * 43.76); }
float noise(vec2 at) {
    vec2 cell = floor(at), part = at - cell;
    part *= part * (3.0 - 2.0 * part);
    return mix(mix(roll(cell), roll(cell + vec2(1.0, 0.0)), part.x), mix(roll(cell + vec2(0.0, 1.0)), roll(cell + vec2(1.0)), part.x), part.y);
}
// How hot a whole fire is there. What rises through it tears its upper end into tongues. A column stands as wide as it is and turns around
// itself, and as much of it as `torn` says is no more on the floor.
float blaze(vec2 at, float size, float torn) {
    float time = mod(floor(Time / 4.0), 240.0) * 0.25, high = (size - at.y) / (size * 2.0), side = at.x / size, column = step(0.004, torn);
    float licks = noise(vec2(at.x * 0.24, at.y * 0.17 + time * 1.7)) * 0.65 + noise(vec2(at.x * 0.47 + 7.0, at.y * 0.36 + time * 2.9)) * 0.35 - 0.5;
    side -= (0.05 + 0.08 * column) * sin(high * (4.0 + 5.0 * column) - time * 2.1 + how.w) * high * (2.0 - column);
    float wide = mix(0.64 - 0.34 * high, 0.34, column) * smoothstep(-0.10, 0.12, high), off = side / wide;
    float heat = 1.02 - 0.14 * column - off * off - mix(0.95 * high * high, 0.7 * smoothstep(0.78, 1.0, high), column) + licks * (0.7 + 1.5 * high);
    return heat * 0.82 - column * 1.6 * (1.0 - smoothstep(torn - 0.25, torn + 0.02, high));
}
void main() {
    gl_FragColor = vec4(0.0);
    float shape = how.x, age = how.y, size = how.z;
    vec2 pixel = floor(on) + 0.5;
    if (shape < 0.5) {
        add_balls(pixel / size);
        if (best.z < 0.0) return;
        float light = dot(vec3(best.xy, sqrt(best.z)), vec3(-0.42, -0.66, 0.62)) * 0.5 + 0.5;
        gl_FragColor = vec4(tint.rgb * (0.56 + 0.16 * floor(light * 3.99)), 1.0) * (tint.a * (best.z > 0.22 ? 1.0 : 0.62));
    } else if (shape < 1.5) {
        add_balls(pixel / size);
        float heat = best.z * 0.80 + 0.46 - 1.0 * age;
        if (best.z < 0.0 || heat < 0.06) return;
        gl_FragColor = vec4(burning(heat, tint.rgb), 1.0) * tint.a;
    } else if (shape < 2.5) {
        float time = floor(Time / 5.0) * 0.55 + how.w * 3.7;
        float high = (size - pixel.y) / (size * (1.42 + 0.22 * sin(time * 0.83) + 0.10 * sin(time * 2.1)) * (1.0 - age));
        float sway = high * size * (0.15 * sin(high * 3.6 - time * 1.1) + 0.09 * sin(high * 7.5 - time * 1.9 + 1.0));
        float wide = size * 0.47 * smoothstep(-0.12, 0.20, high) * (1.0 - smoothstep(0.10, 1.05, high)) + 0.35, off = abs(pixel.x - sway) / wide;
        float heat = (1.0 - off * off) * (1.12 - 0.62 * high);
        if (high < 0.0 || high > 1.0 || heat < 0.08) return;
        gl_FragColor = vec4(burning(heat, tint.rgb), 1.0) * (tint.a * (heat > 0.24 ? 1.0 : 0.85));
    } else if (shape < 3.5) {
        float near = max(1.0 - dot(on, on) / (size * size), 0.0);
        gl_FragColor = vec4(tint.rgb * (near * near * tint.a), 0.0);
    } else if (shape < 4.5) {
        // Its arms are one pixel wide, and only close to its middle there is more.
        vec2 way = abs(floor(on + 0.5));
        float arm = max(1.0 - max(way.x, way.y) / size, 0.0), thin = min(way.x, way.y);
        float star = thin < 0.5 ? arm : thin < 1.5 ? max(arm * 2.4 - 1.35, 0.0) : thin < 2.5 ? max(arm * 4.0 - 3.0, 0.0) : 0.0;
        gl_FragColor = vec4(mix(tint.rgb, vec3(tint.a > 0.0 ? 1.0 : 0.0), arm * arm * 0.6) * (star * tint.a), 0.0);
    } else if (shape > 8.5) {
        float heat = blaze(pixel, size, age);
        if (heat < 0.08 || pixel.y > size) return;
        gl_FragColor = vec4(burning(heat, tint.rgb), 1.0) * tint.a;
    } else if (shape > 7.5) {
        float light = stone(pixel / size, age * 6.2832);
        gl_FragColor = light > 0.0 ? vec4(tint.rgb * light, 1.0) * tint.a : vec4(0.0);
    } else if (shape > 6.5) {
        float near = max(1.0 - dot(on, on) / (size * size), 0.0);
        gl_FragColor = vec4(0.0, 0.0, 0.0, tint.a * near * (2.0 - near));
    } else if (shape > 5.5) {
        vec4 seen = leaf(on / size, size, age * 255.0, how.w);
        gl_FragColor = vec4(seen.rgb * tint.rgb, seen.a) * tint.a;
    } else {
        float far = length(pixel), wide = 1.2 + 2.6 * (1.0 - age), off = (size * age - far) / wide;
        float line = off < 0.0 ? max(1.0 + off * 1.4, 0.0) : max(1.0 - off * 0.45, 0.0);
        gl_FragColor = vec4(tint.rgb, 0.0) * (line * line * tint.a);
    }
}
)";

}  // namespace beyond
