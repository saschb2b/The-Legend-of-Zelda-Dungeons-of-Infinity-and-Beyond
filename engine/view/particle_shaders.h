// The shader of particles that are more than a square (particles.h). All of them are drawn with it at once, so the corners say what they
// are. Like everything in the world that is no figure they are as fine as the screen: round outlines, and shades that run into each other.
// What burns has its colours from fire_shaders.h, and brighter.h says how bright all that shines becomes on a display with HDR.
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
varying vec4 flow;      // what streams up through a flame (fire_shaders.h)
uniform float Time;
vec2 way(float turn, float far) { return vec2(cos(turn), sin(turn) * 0.85) * far; }
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    vec2 number = floor(in_TextureCoord * 0.5);
    how = vec4(mod(number.x, 16.0), floor(number.x / 16.0) / 255.0, floor(number.y / 64.0) / 8.0, mod(number.y, 64.0));
    on = ((in_TextureCoord - number * 2.0) * 2.0 - 1.0) * (how.z + 1.0);
    tint = in_Colour;
    float turn = how.w * 2.4, far = 0.36 + 0.26 * how.y;
    // What bursts falls further apart, but a small puff of it is one, and begins as a ball.
    if (how.x > 0.5) far = mix(0.22 + 0.60 * how.y, 0.41 + 0.36 * how.y, smoothstep(5.0, 8.0, how.z)) * smoothstep(1.5, 6.0, how.z);
    balls = vec4(way(turn, far), way(turn + 1.9, far * 0.92));
    others = vec4(way(turn + 3.3, far * 1.08), way(turn + 4.8, far * 0.96));
    flow = fract(how.w * vec4(0.37, 0.71, 0.53, 0.19) - Time * vec4(0.0, 0.0050, 0.0, 0.0120));
}
)";

constexpr const char* kParticleFragment = R"(
varying vec2 on;
varying vec4 tint;
varying vec4 how;
varying vec4 balls;
varying vec4 others;
varying vec4 flow;
uniform float Time;
uniform float Fine;     // a pixel of the canvas, in pixels of the game
vec4 heap = vec4(0.0);  // of all balls there: which way their surface looks, how thick they are, and how much they weigh
float open = 1.0;       // how much is seen through them
float solid = 1.0;      // whether each of them has an edge, or all of them are one haze
void ball(vec2 away, float wide) {
    away /= wide;
    float high = max(1.0 - dot(away, away), 0.0), much = high * high * high;
    heap += vec4(away, high, 1.0) * much;
    open *= 1.0 - high * mix(high, 1.0, solid) * 0.94;
}
void add_balls(vec2 at) {
    float wide = 0.62 - 0.22 * how.y;
    at *= 1.12;  // so that nothing of them is outside
    at += 0.045 * sin(at.yx * 7.0 + how.w) + 0.02 * sin(at.yx * 17.0 - how.w);
    heap = vec4(0.0, 0.0, 0.0, 0.0001);
    open = 1.0;
    ball(at, wide * 1.08);
    ball(at - balls.xy, wide);
    ball(at - balls.zw, wide * 0.86);
    ball(at - others.xy, wide * 0.94);
    ball(at - others.zw, wide * 0.76);
    heap.xyz /= heap.w;
}
// One of the round puffs of what bursts: which way its surface looks where it is the nearest one, how near it is, and how near the next one.
void puff(vec2 away, float wide) {
    float high = 1.0 - dot(away, away) / (wide * wide);
    heap = high > heap.z ? vec4(away / wide, high, heap.z) : vec4(heap.xyz, max(heap.w, high));
}
// A leaf of the crowns with its stem on the left, or a twig, or a petal. Its halves lie in different light, and its lower side is pale. A petal is broad at its
// end, has a fold where a leaf has its rib, and gets darker towards the heart of its flower.
vec4 leaf(vec2 at, float size, float state, float seed) {
    float pale = step(127.5, state), petal = step(3.5, seed) * step(seed, 5.5), blur = Fine / size + (state - 128.0 * pale) / 127.0;
    at.y += 0.10 * at.x * at.x - 0.04;
    float along = clamp(at.x * 0.5 + 0.5, 0.0, 1.0), off = abs(at.y), wide = 2.2 * along * (1.0 - along) * (1.3 - 0.6 * along);
    wide = seed < 3.5 ? 0.07 + 0.10 * step(0.55, along) * step(along, 0.72) : wide * (1.0 + 0.16 * (fract(along * 6.0) - 0.5));
    wide = mix(wide, 0.74 * sqrt(along * (1.0 - along * along * along)), petal);
    float inside = 1.0 - smoothstep(wide - blur * 0.5, wide + blur, off), stem = (1.0 - smoothstep(0.03, 0.05 + blur, off)) * step(at.x, -0.6) * (1.0 - petal);
    float rib = 1.0 - smoothstep(0.02, 0.07 + blur, off), veins = smoothstep(0.30, 0.0, abs(fract(along * 5.0 - off * 2.2) - 0.5)) * 0.10;
    float light = (at.y < 0.0 ? 1.16 : 0.80) + 0.40 * rib - veins + 0.45 * pale;
    light = mix(light, (at.y < 0.0 ? 1.06 : 0.92) * (0.66 + 0.34 * smoothstep(0.0, 0.55, along)) - 0.16 * rib + 0.10 * pale, petal);
    vec3 tone = seed < 3.5 ? vec3(0.62, 0.40, 0.30) : mix(vec3(1.0), vec3(1.18, 1.02, 0.95), pale * (1.0 - petal));
    float ends = 1.0 - smoothstep(1.0 - blur, 1.0 + blur, abs(at.x));
    return vec4(tone * light, 1.0) * (max(inside, stem) * ends / (1.0 + 1.5 * (blur - Fine / size)));
}
// What has straight sides: which of them is the nearest, how far outside of it this is, and how far the next one.
vec4 sides(vec2 at, float number_of, float uneven, float least, float more) {
    vec4 near = vec4(0.0, 0.0, -2.0, -2.0);
    for (int i = 0; i < 6; i++) {
        float number = float(i);
        if (number >= number_of) break;
        float turn = (number + uneven * fract(sin(number * 5.31 + how.w * 2.17) * 43.7)) * 6.2832 / number_of;
        vec2 way = vec2(cos(turn), sin(turn));
        float off = dot(at, way) - least - more * fract(sin(number * 7.13 + how.w * 3.71) * 43.7);
        near = off > near.z ? vec4(way, off, near.z) : vec4(near.xyz, max(near.w, off));
    }
    return near;
}
// A broken stone: a flat face and the sides around it, each in its own light, with worn edges between them. Or a block, that has fewer.
vec4 stone(vec2 at, float size, float turned) {
    float blur = Fine / size, cosine = cos(turned), sine = sin(turned), block = step(47.5, how.w), worn = smoothstep(0.8, 3.2, size);
    at += 0.028 * sin(at.yx * 9.0 + how.w);
    vec4 near = sides(vec2(at.x * cosine + at.y * sine, at.y * cosine - at.x * sine), 6.0 - block, 0.42 - 0.18 * block, 0.62 + 0.04 * block, 0.30);
    vec2 side = vec2(near.x * cosine - near.y * sine, near.x * sine + near.y * cosine);
    float slope = smoothstep(-0.34 - blur, -0.26 + blur, near.z), edge = 1.0 - smoothstep(0.0, 0.10 + blur, abs(near.z + 0.30));
    edge = max(edge, slope * (1.0 - smoothstep(0.0, 0.07 + blur, near.z - near.w)));
    float light = mix(0.96, 0.70 - 0.40 * dot(side, vec2(0.42, 0.90)), slope) + 0.16 * edge * worn;
    light *= 0.95 + 0.10 * fract(sin(dot(floor(at * 7.0), vec2(12.98, 78.23)) + how.w) * 437.5);
    float outside = max(near.z - 0.10, length(at) - 0.93);  // its corners have broken off
    return vec4(tint.rgb * light, 1.0) * (1.0 - smoothstep(-blur, blur, outside));
}
// A piece of something thin and hard: its outer side, bent like it was, its broken edge and its darker inside. From the seed 32 on it is a
// large round one of a pot with two glazes, from 40 on a long splinter with a ridge along its middle.
vec4 shard(vec2 at, float size, float state) {
    float back = step(127.5, state), turned = (state - 128.0 * back) * 6.2832 / 128.0, blur = Fine / size;
    vec2 to_light = vec2(-0.42 * cos(turned) - 0.90 * sin(turned), 0.42 * sin(turned) - 0.90 * cos(turned));
    if (how.w >= 40.0) {
        float along = at.x + 0.12 * sin(how.w), wide = 0.30 * (1.0 - along * along) * (1.0 + 0.4 * along * sin(how.w * 1.7)), off = at.y / max(wide, 0.02);
        float light = 0.86 + 0.34 * (off < 0.12 ? -to_light.y : to_light.y) + 0.45 * (1.0 - smoothstep(0.0, 0.16, abs(off - 0.12)));
        return vec4(tint.rgb * light, 1.0) * (1.0 - smoothstep(wide - blur, wide + blur, abs(at.y)));
    }
    float glazed = step(31.5, how.w), bent = fract(how.w * 0.37) - 0.5;
    at.y += mix(1.1 * bent, 0.24, glazed) * (at.x * at.x - 0.25);
    vec4 near = sides(at, how.w < 22.0 ? 4.0 : 5.0, 0.55, 0.44 + 0.20 * glazed, 0.36 - 0.12 * glazed);
    float outside = max(near.z, length(at) - 0.96 - 2.0 * (1.0 - glazed)), thick = (0.20 + 0.06 * glazed) * max(-dot(near.xy, to_light), 0.0) + 0.02;
    float face = 1.0 - smoothstep(-blur, blur * 0.5, outside), rim = 0.14 * smoothstep(-0.16, 0.0, outside) * dot(near.xy, to_light);
    float light = 0.92 + (0.22 + 0.16 * glazed) * dot(at, to_light) * (1.0 - 2.0 * back) - 0.30 * back + rim;
    // Its lower half has the darker glaze, which has run down unevenly.
    float dark = glazed * (1.0 - back) * smoothstep(-blur, blur, dot(at, vec2(cos(how.w), sin(how.w))) + 0.12 * sin(at.x * 6.0 + at.y * 5.0 + how.w));
    vec3 tone = tint.rgb * mix(vec3(1.0), vec3(0.64, 0.49, 0.72), dark);
    return vec4(tone * mix(0.52, light, face), 1.0) * (1.0 - smoothstep(thick - blur, thick + blur * 0.5, outside));
}
// The colours of what burns. Of what is cold and magical they are blue at the rim, then pale.
vec3 glowing(float heat) {
    vec3 cold = mix(mix(tint.rgb * 0.92, vec3(0.50, 0.77, 1.0), smoothstep(0.26, 0.62, heat)), vec3(1.0), smoothstep(0.72, 1.02, heat));
    return tint.b > tint.r ? brighter(cold, 1.45, smoothstep(0.42, 0.96, heat)) : burning(heat, tint.rgb);
}
#ifdef HDR
// The fire of a bomb is larger than any flame, so only its core comes near one, and most of it stays far below (brighter.h).
vec3 calmer(vec3 light) {
    float most = max(light.r, max(light.g, light.b)), over = clamp((most - 1.0) / 0.62, 0.0, 1.0);
    return light * ((min(most, 1.0) + 0.34 * over + 0.16 * over * over * over * over) / max(most, 0.01));
}
#else
#define calmer(light) (light)
#endif
float roll(vec2 cell) { return fract(sin(dot(cell, vec2(1.27, 3.11)) + how.w) * 43.76); }
float noise(vec2 at) {
    vec2 cell = floor(at), part = at - cell;
    part *= part * (3.0 - 2.0 * part);
    return mix(mix(roll(cell), roll(cell + vec2(1.0, 0.0)), part.x), mix(roll(cell + vec2(0.0, 1.0)), roll(cell + vec2(1.0)), part.x), part.y);
}
// How hot a whole fire is there, and how much of it: a tall golden flame with the heart, and a lower one of amber on each side.
vec2 blaze(vec2 at) {
    at.y -= 0.14 + 0.24 * at.x * at.x;  // it stands on the floor, and is as round there
    float high = max(at.y - 1.0, 0.0), ends = 1.0 - smoothstep(1.70, 1.86, at.y);
    at.y += 0.5 * high * high;  // it ends before its picture does
    vec2 fire = fire_at(at / 1.50, vec4(0.33, 1.5, 1.1, 0.6), vec3(0.50, 0.24, 0.0), flow);
    vec2 left = fire_at((at + vec2(0.34, 0.0)) / 1.08, vec4(0.28, 1.1, 1.1, 0.0), vec3(0.60, 0.30, 0.06), flow + vec4(0.37, 0.21, 0.53, 0.71));
    vec2 right = fire_at((at - vec2(0.33, 0.0)) / 0.90, vec4(0.31, 1.1, 1.1, 0.0), vec3(0.60, 0.30, -0.06), flow + vec4(0.74, 0.42, 0.06, 0.42));
    return max(fire, max(min(left, vec2(0.27, 1.0)), min(right, vec2(0.25, 1.0)))) * vec2(1.0, ends);
}
// A column of fire: a white rope winds up through it, and between its turns it is yellow with streaks of orange. What rises through it tears
// its edge. As much of it as `torn` says is no more on the floor, and then only the rope is left, a thin spring with a lump at each turn. How
// much of it is there, and how hot. All of it is in pixels: also while it is low it is as wide as that.
vec2 column(vec2 at, float size, float torn) {
    float time = mod(Time * 0.0625, 240.0), up = size - at.y, high = up / (size * 2.0), winds = smoothstep(0.0, 0.28, torn);
    float licks = noise(vec2(at.x * 0.30, at.y * 0.22 + time * 1.7)) * 0.5 + noise(vec2(at.x * 0.85 + 7.0, at.y * 0.70 + time * 2.9)) * 0.5 - 0.5;
    float way = up * 0.24 - time * 5.2 + how.w, lean = 0.84 * cos(way);
    float strand = abs(at.x - 3.5 * sin(way) * smoothstep(0.0, 9.0, up)) / sqrt(1.0 + lean * lean);
    float off = at.x / (7.4 * smoothstep(-0.12, 0.10, high) * (1.0 - 0.20 * smoothstep(20.0, 46.0, up)));
    // Its foot is as round as what it stands on.
    float ends = 1.4 * smoothstep(0.82, 1.0, high) + 1.2 * (1.0 - smoothstep(-0.02, 0.10, high - 0.05 * off * off));
    float body = max(1.0 - off * off, 1.25 - strand / 4.2) + 1.1 * licks - ends;
    float heat = max(1.06 - 0.26 * strand, min(0.12 * strand - 0.06, 0.47)) + 0.8 * licks;
    float turn = up * 0.42 - time * 6.0 + how.w, side = cos(turn), lump = 1.0 - side * side;
    float alone = 1.0 - abs(at.x - (4.6 - 1.3 * lump * lump) * sin(turn)) / (sqrt(1.0 + 3.73 * side * side) * max(1.7 + 2.2 * lump * lump + 3.0 * licks, 0.3));
    body = mix(body, alone - 0.5 * ends, winds) - 1.6 * (1.0 - smoothstep(torn - 0.25, torn + 0.02, high));
    heat = mix(heat, (0.30 + 0.40 * lump) * max(alone, 0.0) + 0.6 * licks + 0.08, winds);
    return vec2(body, min(heat, 0.03 + 0.90 * max(body, 0.0) * max(body, 0.0)));
}
// Crystals of ice that have grown out of the floor so far. Each has a lighter and a darker side, a tip with the same, and a bright ridge, and
// the one in the middle stands in front.
vec4 ice(vec2 at, float size, float grown) {
    vec4 seen = vec4(0.0);
    for (int i = 0; i < 5; i++) {
        float number = float(i), dice = fract(sin(number * 7.31 + how.w * 1.93) * 43.7);
        float side = (mod(number, 2.0) * 2.0 - 1.0) * (1.0 - 0.5 * floor(number * 0.5)), up = size - at.y - 0.13 * size * abs(side);  // the middle one is the last
        float tall = size * 2.0 * (0.98 - 0.50 * abs(side)) * (0.78 + 0.22 * dice) * smoothstep(0.0, 1.0, grown * 1.4 - 0.4 * abs(side));
        float high = up / max(tall, 0.1), off = at.x - side * (0.24 * size + 0.17 * up);
        float wide = size * (0.21 - 0.05 * abs(side)) * min((1.0 - high) * 2.4, 0.76 + 0.36 * high), ridge = wide * (dice - 0.5) * 0.9;
        float is_left = 1.0 - smoothstep(-Fine, Fine, off - ridge), is_tip = smoothstep(0.59 - 0.02, 0.59 + 0.02, high + 0.06 * abs(off - ridge) / max(wide, 0.1));
        float light = mix(0.62, 1.04, is_left) + is_tip * mix(0.12, 0.34, is_left) + 0.10 * sin(up * 0.8 + off * 2.1 + how.w);
        float bright = 0.55 * (1.0 - smoothstep(0.0, Fine + 0.30, abs(off - ridge))) + 0.30 * smoothstep(wide - Fine - 0.7, wide, abs(off));
        float foot = up - 0.30 * off * off / max(wide, 0.1), much = (1.0 - smoothstep(wide - Fine, wide + Fine * 0.5, abs(off))) * step(high, 1.0);
        much *= smoothstep(-Fine, Fine, foot) * mix(0.42, 0.94, smoothstep(0.0, 0.4, high));
        seen = seen * (1.0 - much) + vec4(tint.rgb * light + vec3(0.55, 0.62, 0.66) * bright, 1.0) * much;
    }
    return seen;
}
// Light alone, and what burns: how much of what is behind it is covered.
void main() {
    gl_FragColor = vec4(0.0);
    float shape = how.x, age = how.y, size = how.z, near = max(1.0 - dot(on, on) / (size * size), 0.0);
    if (shape < 0.5) {
        solid = smoothstep(2.5, 9.0, size);
        add_balls(on / size);
        float light = dot(vec3(heap.xy, sqrt(heap.z)), vec3(-0.42, -0.66, 0.62)) * 0.5 + 0.5, there = 1.0 - open;
        there = mix(0.2 * there + 0.8 * near * near, there, smoothstep(2.0, 6.0, size));  // a small one is a breath, and one does not count its balls
        there = mix(there * 0.85, there * there * (1.6 - 0.6 * there), solid);
        gl_FragColor = vec4(tint.rgb * mix(0.90, 0.50 + 0.62 * light, 0.2 + 0.8 * solid), 1.0) * (tint.a * there);
    } else if (shape < 1.5) {
        // Round puffs of gas that push each other aside: white where they bulge, and their colour in the creases between them and at the rim. The
        // older, the smaller they are and the further apart, and the less hot.
        float large = smoothstep(1.5, 6.0, size), wide = mix(0.92 - 0.45 * age, 0.60 - 0.34 * age, large);
        vec2 at = on / (size * mix(0.55, 0.94, smoothstep(0.0, 0.16, age)));
        float rough = noise(on * 0.8 + how.w) - 0.5;  // no crease is straight
        at += 0.045 * sin(at.yx * 6.0 + how.w) + 0.022 * sin(at.yx * 15.0 - how.w) + vec2(0.17, -0.14) * rough;
        heap = vec4(0.0, 0.0, -1.0, -1.0);
        // A small one falls into three unequal parts: five alike would be the leaves of a flower.
        float few = (1.0 - smoothstep(4.5, 7.0, size)) * smoothstep(0.16, 0.50, age);
        puff(at, wide * (1.0 - 0.45 * age * large - 0.35 * few * age));
        puff(at - balls.xy, wide);
        puff(at - balls.zw, wide * (0.90 - 0.40 * few));
        puff(at - others.xy, wide * (0.96 + 0.14 * few));
        puff(at - others.zw, wide * (0.84 - 0.60 * few));
        float apart = smoothstep(0.0, 0.75, heap.z - max(heap.w, 0.0)), heat = heap.z * mix(1.0, mix(0.78, 1.16, apart), large) - 0.13 * dot(heap.xy, vec2(0.42, 0.66));
        heat += 0.14 * (1.0 - dot(at, at)) + 0.26 * rough - 0.30 * age;
        heat -= 0.17 * smoothstep(0.10, 0.50, heat) * step(tint.b, tint.r);  // a flame has its heart in its foot, this one all over it
        gl_FragColor = vec4(calmer(glowing(heat)), 0.96) * (tint.a * smoothstep(0.0, mix(0.50, 0.24, large), heap.z));
    } else if (shape < 2.5) {
        vec2 fire = fire_at(vec2(on.x, size * 0.88 - on.y) / (size * 1.35 * (1.0 - age) + 0.1), vec4(0.36, 1.0, 1.1, 0.0), vec3(0.6, 0.3, 0.0), flow);
        gl_FragColor = vec4(glowing(fire.x), 1.0) * (tint.a * fire.y);
    } else if (shape < 3.5) {
        gl_FragColor = vec4(tint.rgb * (near * near * tint.a), 0.0);
    } else if (shape < 4.5) {
        // A lamp in something polished: a small white core, and four fine rays that have come so far out of it as `age` says. Each of them ends in nothing, and has
        // a breath of cold light there.
        float turn = (how.w - 32.0) * 0.012 * step(0.5, how.w), reaches = max(size * age, 0.05), round = 0.10 * size + 0.17;
        vec2 way = abs(vec2(on.x * cos(turn) + on.y * sin(turn), on.y * cos(turn) - on.x * sin(turn)));
        float arm = max(1.0 - max(way.x, way.y) / reaches, 0.0), thin = min(way.x, way.y) / (Fine * 0.5 + 0.055 * size * arm * arm);
        float ray = max(1.0 - 0.3 * thin * thin, 0.0), core = max(1.0 - dot(on, on) / (4.0 * round * round), 0.0);
        ray *= ray * arm * (0.45 + 0.55 * arm);
        core *= core * core;
        vec3 light = mix(mix(tint.rgb, vec3(0.62, 0.80, 1.0), 0.35 * (1.0 - arm)), vec3(1.0), max(core, 0.55 * arm * arm));
        gl_FragColor = vec4(brighter(light, 1.5, core) * (min(ray + core * 1.25 + 0.15 * near * near * near, 1.0) * tint.a), 0.0);
    } else if (shape < 5.5) {
        // A wave on water is thin, and dark behind its crest.
        float far = length(on), wave = step(31.5, how.w), wide = (1.2 + 2.6 * (1.0 - age)) * (1.0 - 0.58 * wave), off = (size * age - far) / wide;
        float line = off < 0.0 ? max(1.0 + off * 1.4, 0.0) : max(1.0 - off * 0.45, 0.0), trough = wave * max(1.0 - abs(off - 2.4) * 0.6, 0.0);
        gl_FragColor = vec4(tint.rgb * (line * line), 0.34 * trough) * tint.a;
    } else if (shape < 6.5) {
        vec4 seen = leaf(on / size, size, age * 255.0, how.w);
        gl_FragColor = vec4(seen.rgb * tint.rgb, seen.a) * tint.a;
    } else if (shape < 7.5) {
        // A shadow, or a wet spot on stone, which has no edge.
        gl_FragColor = vec4(0.0, 0.0, 0.0, tint.a * near * (how.w > 0.5 ? near * (0.55 + 0.9 * noise(on * 1.3)) : 2.0 - near));
    } else if (shape < 8.5) {
        gl_FragColor = stone(on / size, size, age * 6.2832) * tint.a;
    } else if (shape < 9.5) {
        bool winds = age > 0.002;
        vec2 seen = winds ? column(on, size, age) : blaze(vec2(on.x, size - on.y) / size);
        // A column has its edge in its own colour and a band between that and its inside, which is yellow, or pale if it is cold. Its strand is
        // white.
        vec3 inside = mix(vec3(0.50, 0.69, 1.0), vec3(1.0, 0.86, 0.06), step(tint.b, tint.r)), band = mix(tint.rgb, inside, 0.40);
        vec3 rope = mix(mix(tint.rgb, band, smoothstep(0.15, 0.25, seen.y)), inside, smoothstep(0.38, 0.52, seen.y));
        rope = mix(rope, vec3(1.0), smoothstep(0.68, 0.88, seen.y));
        gl_FragColor = winds ? vec4(brighter(rope, 1.4, smoothstep(0.45, 0.88, seen.y)), 1.0) * (tint.a * smoothstep(0.03, 0.17, seen.x) * step(on.y, size)) : vec4(glowing(seen.x), 1.0) * (tint.a * seen.y);
    } else if (shape < 10.5) {
        gl_FragColor = shard(on / size, size, age * 255.0) * tint.a;
    } else if (shape < 11.5) {
        // A grain in the light of the room. Or one that glows: hottest in its middle as long as it is young, and its edge is air.
        float far = length(on), light = 0.86 - 0.20 * dot(on, vec2(0.42, 0.90)) / size, core = max(1.0 - far / max(size * 2.4, 0.5 + Fine), 0.0);
        vec4 glows = vec4(brighter(mix(tint.rgb, vec3(1.0, 0.96, 0.80), smoothstep(0.35, 0.9, core) * tint.g) * 1.25, 1.3, smoothstep(0.35, 0.9, core)), 0.7) * smoothstep(0.0, 0.55, core);
        gl_FragColor = mix(vec4(tint.rgb * light, 1.0) * (1.0 - smoothstep(size - Fine * 0.5, size + Fine * 0.5, far)), glows, age) * tint.a;
    } else if (shape < 12.5) {
        // Soot on the floor, in rays that chance made longer or shorter. Of something small it is only a smudge.
        vec2 way = on / max(length(on), 0.01);
        float rays = noise(way * 2.4 + 5.0) * 0.5 + noise(way * 5.6 + 11.0) * 0.5, blown = smoothstep(8.0, 15.0, size);
        float much = 1.0 - length(on) / (size * mix(0.78 + 0.22 * rays, 0.50 + 0.50 * rays, blown));
        much += mix(0.5, 0.22, blown) * (noise(on * 0.7) - 0.5);
        gl_FragColor = vec4(tint.rgb, 1.0) * (tint.a * smoothstep(0.0, mix(1.0, 0.62, blown), much));
    } else if (shape < 13.5) {
        // From its tail to its round head. The seed says how much longer than wide it is.
        vec2 at = on / (size + 1.0);
        float far = how.w * 0.25, along = (0.5 + 0.5 * at.x) * far, part = along / far, fine = mix(0.64, 1.0, age);  // a spark is thinner than a drop
        vec2 off = vec2(max(along - far + fine, 0.0), at.y / mix(0.35, 1.0, part)) / fine, away = off - vec2(0.12, -0.30);
        float much = max(1.0 - dot(off, off), 0.0) * mix(part * part, 1.0, step(far, 2.1));
        // Where the picture is fine enough one sees that a slow drop is clear, and that the light stands in it.
        float clear = age * (1.0 - smoothstep(3.0, 7.0, far)) * (1.0 - smoothstep(0.14, 0.34, Fine)), gleam = max(1.0 - 4.6 * dot(away, away), 0.0);
        gl_FragColor = vec4(brighter(tint.rgb, 1.5, 1.0 - age) * mix(1.0, 0.66 + 1.10 * gleam, clear), age) * (min(much * 1.5, 1.0) * tint.a * mix(1.0, 0.58 + 0.42 * gleam, clear));
    } else if (shape > 14.5) {
        gl_FragColor = ice(on, size, age) * tint.a;
    } else {
        // A small light with a core.
        float wide = min(size * 2.2, size + 1.0), core = max(1.0 - dot(on, on) / (wide * wide), 0.0);
        gl_FragColor = vec4(brighter(mix(tint.rgb, vec3(1.0), core * core * core * 0.5), 1.5, core) * (core * core * core * tint.a), 0.0);
    }
}
)";

}  // namespace beyond
