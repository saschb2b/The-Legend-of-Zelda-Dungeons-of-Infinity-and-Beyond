// The shader of dust and sand that run down in threads (threads.h), and of the heaps on which sand lands. All of it is worked out and nothing is read. What falls keeps
// its number, which is that of the beat in which it has set off: so each streak and each cloud stays the same on its whole way, and nobody has to keep it.
#pragma once

namespace beyond {

// u and v hold whole numbers, like in particle_shaders.h. In u: on which side of it this corner is, its seed, whether it is dust, and the part of its way that it has
// come. In v: how many eighths of a beat ago it has set off, and half its width. That is 0 for a heap. Then the side says whether it is the floor around it, and the part
// and the beats say in eighths of a pixel where on that a corner is, counted from its tip: from 8 further north on, and from 32 further west on.
constexpr const char* kThreadVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 tint;      // its colour in its light, and how much of it is there
varying vec4 at;        // across it and half its width, in pixels of the game, beats since it has set off, and the part of its way
varying vec2 self;      // its seed, and whether it is dust
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    float number = floor(in_TextureCoord.x * 0.5), side = in_TextureCoord.x - number * 2.0, wide = floor(in_TextureCoord.y / 1024.0);
    self = vec2(mod(number, 64.0), mod(floor(number / 64.0), 2.0));
    at = vec4((side * 2.0 - 1.0) * (wide / 32.0 + 1.0), wide / 32.0, (in_TextureCoord.y - wide * 1024.0) / 8.0, floor(number / 128.0) / 255.0);
    if (wide < 0.5) at.zw = vec2(at.z - 32.0, floor(number / 128.0) / 8.0 - 8.0);
    tint = in_Colour;
}
)";

constexpr const char* kThreadFragment = R"(
varying vec4 tint;
varying vec4 at;
varying vec2 self;
uniform vec2 Beat;      // of sand and of dust, both of which begin anew after 64
uniform float Fine;     // a pixel of the canvas, in pixels of the game
float chance(float a, float b) { return fract(sin(a * 1.93 + b * 2.71 + self.x) * 43.7); }
// Softly from one beat to the next, and anew after so many of them
float flow(float left, float many) {
    float beat = floor(left), part = left - beat;
    return mix(chance(beat, 5.0), chance(mod(beat + 1.0, many), 5.0), part * part * (3.0 - 2.0 * part));
}
// The same across it, too
float cloth(float place, float left, float many) {
    vec2 cell = floor(vec2(place, left)), part = vec2(place, left) - cell;
    part *= part * (3.0 - 2.0 * part);
    float next = mod(cell.y + 1.0, many);
    return mix(mix(chance(cell.x, cell.y), chance(cell.x + 1.0, cell.y), part.x), mix(chance(cell.x, next), chance(cell.x + 1.0, next), part.x), part.y);
}
// A thin thread at first, which the air blows apart: it wanders to the sides, and there are clouds in it.
vec4 dust(float left) {
    float slow = flow(left * 0.25, 16.0), quick = flow(left, 64.0), off = abs(at.x + (slow - 0.5) * 1.5 * at.w);
    float veil = 1.0 - smoothstep(0.0, at.y * (0.80 + 0.35 * slow) + 0.9, off), there = veil * veil * (0.36 + 0.42 * slow + 0.26 * quick) * (1.0 - 0.45 * at.w) * (1.0 - smoothstep(0.84, 1.0, at.w));
    return vec4(tint.rgb, 1.0) * (tint.a * there);
}
// A stream that is one at first. The faster it gets the more it opens, into streaks that get longer and longer, and near its end one looks through it. A wide one is a
// fall: it runs out of the same notches for a while, so its streaks stand, and only what is in them runs. When it dries up its thin places are gone first.
vec4 sand(float left) {
    float off = abs(at.x), falls = smoothstep(0.7, 1.5, at.y), blur = 0.5 * Fine + 0.10;
    float wide = cloth(at.x * 0.8 + 40.0, left * 0.125, 8.0), runs = cloth(at.x * 1.5 + 80.0, left * 0.75, 48.0), streak = mix(wide, runs, 0.35) * 1.4 - 0.2;
#ifndef SMALL
    // Where one can see them, thinner ones lie in these.
    streak = mix(streak, cloth(at.x * 3.1 + 120.0, left * 0.25, 16.0), 0.45 * (1.0 - smoothstep(0.25, 0.45, Fine)));
#endif
    float rim = 1.0 - smoothstep(0.0, 1.9, at.y - off), gone = mix(0.12 + 0.38 * at.w, 0.52 * at.w - 0.10, falls) + 0.42 * falls * rim * rim + 1.1 * (1.0 - tint.a);
    float core = 1.0 - smoothstep(at.y - blur * (1.0 - falls), at.y + blur, off), there = core * smoothstep(gone - 0.34, gone + 0.30, streak) * (0.96 - 0.24 * at.w);
    there *= mix(1.0, smoothstep(0.0, 0.06, at.w - 0.06 * wide) * (1.0 - smoothstep(0.95, 1.0, at.w + 0.04 * wide)), falls);
    float light = (1.02 - 0.16 * clamp(at.x / max(at.y, 0.2), -1.0, 1.0) * (1.0 - falls)) * (mix(0.68, 0.84, falls) + mix(0.52, 0.36, falls) * streak);
    if (falls > 0.0) {
        float grain = chance(floor(at.x * 2.1), floor(left * 1.5));
        float across = at.x / at.y;
        float ragged = abs(across + (runs - 0.5) * 0.44 + (grain - 0.5) * 0.17);
        float body = 1.0 - smoothstep(0.48, 1.04, ragged);
        float end = smoothstep(0.0, 0.05, at.w) * (1.0 - smoothstep(0.89, 1.0, at.w));
        there = max(there, body * end * tint.a * (0.86 + 0.14 * grain));
        float shadow = (1.0 - smoothstep(0.55, 1.05, abs(across + 0.34))) * 0.55 * end * tint.a;
        float side = 0.68 + 0.49 * smoothstep(-0.65, 0.68, across);
        vec3 sand = vec3(1.0, 0.86, 0.53) * dot(tint.rgb, vec3(0.24, 0.56, 0.20)) * (side + 0.25 * (grain - 0.5) + 0.36 * (streak - 0.25));
        return vec4(sand * there + vec3(0.15, 0.06, 0.11) * shadow * (1.0 - there), there + shadow * (1.0 - there));
    }
    return vec4(tint.rgb * light, 1.0) * there;
}
// Its form is in its corners and their light. This gives it its grain, and lets it end in single grains instead of a line.
vec4 heap() {
#ifdef SMALL
    float many = 1.3, soft = 0.5;
#else
    float many = 2.2, soft = cloth(at.z * 0.7 + 60.0, at.w * 0.7 + 30.0, 128.0);
#endif
    vec2 place = at.zw * many + 90.0, cell = floor(place);
    float away = at.x * 0.5 + 0.5, grain = chance(cell.x, cell.y), there = smoothstep(-0.04, 0.04, grain - 1.05 * sqrt(max(away, 0.0)));
    there *= 1.0 - smoothstep(0.0, 0.25, away) * smoothstep(0.42 - Fine, 0.42 + Fine, length(place - cell - 0.5));
    return vec4(tint.rgb * (0.88 + 0.14 * grain + 0.10 * soft), 1.0) * (tint.a * there);
}
void main() {
    if (at.y < 0.02) gl_FragColor = heap();
    else gl_FragColor = self.y > 0.5 ? dust(mod(Beat.y - at.z + 64.0, 64.0)) : sand(mod(Beat.x - at.z + 64.0, 64.0));
}
)";

}  // namespace beyond
