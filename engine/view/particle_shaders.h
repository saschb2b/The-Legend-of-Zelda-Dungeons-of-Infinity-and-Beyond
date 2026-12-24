// The shader of particles that are more than a square (particles.h). All of them are drawn with it at once, so the corners say what they
// are. Like everything in the world that is no figure they are as fine as the screen: round outlines, and shades that run into each other.
// What burns has its colours from fire_shaders.h.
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
vec4 heap = vec4(0.0);  // of all balls there: which way their surface looks, how thick they are, and how much they weigh
float open = 1.0;       // how much is seen through them
void ball(vec2 away, float wide) {
    away /= wide;
    float high = max(1.0 - dot(away, away), 0.0), much = high * high * high;
    heap += vec4(away, high, 1.0) * much;
    open *= 1.0 - high * 0.94;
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
// What has straight sides: which of them is the nearest, how far outside of it this is, and how far the next one.
vec4 sides(vec2 at, float number_of, float least, float more) {
    vec4 near = vec4(0.0, 0.0, -2.0, -2.0);
    for (int i = 0; i < 6; i++) {
        float number = float(i);
        if (number >= number_of) break;
        float turn = (number + 0.55 * fract(sin(number * 5.31 + how.w * 2.17) * 43.7)) * 6.2832 / number_of;
        vec2 way = vec2(cos(turn), sin(turn));
        float off = dot(at, way) - least - more * fract(sin(number * 7.13 + how.w * 3.71) * 43.7);
        near = off > near.z ? vec4(way, off, near.z) : vec4(near.xyz, max(near.w, off));
    }
    return near;
}
// A broken stone: a flat face and six sides around it, each in its own light, with worn edges between them.
vec4 stone(vec2 at, float size, float turned) {
    float blur = Fine / size, cosine = cos(turned), sine = sin(turned);
    at += 0.05 * sin(at.yx * 9.0 + how.w);
    vec4 near = sides(vec2(at.x * cosine + at.y * sine, at.y * cosine - at.x * sine), 6.0, 0.62, 0.32);
    vec2 side = vec2(near.x * cosine - near.y * sine, near.x * sine + near.y * cosine);
    float slope = smoothstep(-0.34 - blur, -0.26 + blur, near.z), edge = 1.0 - smoothstep(0.0, 0.10 + blur, abs(near.z + 0.30));
    edge = max(edge, slope * (1.0 - smoothstep(0.0, 0.07 + blur, near.z - near.w)));
    float light = mix(0.96, 0.70 - 0.40 * dot(side, vec2(0.42, 0.90)), slope) + 0.16 * edge;
    light *= 0.95 + 0.10 * fract(sin(dot(floor(at * 7.0), vec2(12.98, 78.23)) + how.w) * 437.5);
    return vec4(tint.rgb * light, 1.0) * (1.0 - smoothstep(0.10 - blur, 0.10 + blur, near.z));
}
// A piece of something thin and hard: the outer side of a pot, bent like it was, its broken edge and its darker inside. Or a long splinter
// with a ridge along its middle.
vec4 shard(vec2 at, float size, float state) {
    float back = step(127.5, state), turned = (state - 128.0 * back) * 6.2832 / 128.0, blur = Fine / size;
    vec2 to_light = vec2(-0.42 * cos(turned) - 0.90 * sin(turned), 0.42 * sin(turned) - 0.90 * cos(turned));
    if (how.w >= 40.0) {
        float along = at.x + 0.12 * sin(how.w), wide = 0.30 * (1.0 - along * along) * (1.0 + 0.4 * along * sin(how.w * 1.7)), off = at.y / max(wide, 0.02);
        float light = 0.86 + 0.34 * (off < 0.12 ? -to_light.y : to_light.y) + 0.45 * (1.0 - smoothstep(0.0, 0.16, abs(off - 0.12)));
        return vec4(tint.rgb * light, 1.0) * (1.0 - smoothstep(wide - blur, wide + blur, abs(at.y)));
    }
    at.y += (fract(how.w * 0.37) - 0.5) * 1.1 * (at.x * at.x - 0.25);
    vec4 near = sides(at, how.w < 22.0 ? 4.0 : 5.0, 0.44, 0.36);
    float thick = 0.20 * max(-dot(near.xy, to_light), 0.0) + 0.02, face = 1.0 - smoothstep(-blur, blur * 0.5, near.z);
    float light = 0.92 + 0.22 * dot(at, to_light) * (1.0 - 2.0 * back) - 0.30 * back + 0.14 * smoothstep(-0.16, 0.0, near.z) * dot(near.xy, to_light);
    return vec4(tint.rgb * mix(0.52, light, face), 1.0) * (1.0 - smoothstep(thick - blur, thick + blur * 0.5, near.z));
}
float roll(vec2 cell) { return fract(sin(dot(cell, vec2(1.27, 3.11)) + how.w) * 43.76); }
float noise(vec2 at) {
    vec2 cell = floor(at), part = at - cell;
    part *= part * (3.0 - 2.0 * part);
    return mix(mix(roll(cell), roll(cell + vec2(1.0, 0.0)), part.x), mix(roll(cell + vec2(0.0, 1.0)), roll(cell + vec2(1.0)), part.x), part.y);
}
// How hot a whole fire is there: three tongues, and what tears off them.
float blaze(vec2 at) {
    float time = Time * 0.11 + how.w * 3.7, turn = fract(time * 0.13);
    at.y -= 0.34 * at.x * at.x;  // it stands on the floor, and is as round there
    float heat = tongue(at / 1.72, time, 0.0);
    heat = max(heat, tongue((at + vec2(0.36, 0.0)) / (1.02 + 0.26 * sin(time * 1.27 + 1.0)), time * 1.3 + 2.0, 0.0) * 0.90);
    heat = max(heat, tongue((at + vec2(-0.35, 0.03)) / (0.96 + 0.28 * sin(time * 1.09 + 4.0)), time * 1.2 + 5.0, 0.0) * 0.90);
    vec2 loose = (at - vec2(0.36 * sin(time * 0.37 + 2.0), 0.95 + 0.80 * turn)) * 7.0;
    return max(heat, (0.60 - 0.34 * turn) - dot(loose, loose * vec2(0.55, 0.26)));
}
// A column of fire turns around itself. What rises through it tears its upper end, and as much of it as `torn` says is no more on the floor.
float column(vec2 at, float size, float torn) {
    float time = mod(Time * 0.0625, 240.0), high = (size - at.y) / (size * 2.0), off = at.x / size - 0.13 * sin(high * 9.0 - time * 2.1 + how.w) * high;
    float licks = noise(vec2(at.x * 0.24, at.y * 0.17 + time * 1.7)) * 0.60 + noise(vec2(at.x * 0.47 + 7.0, at.y * 0.33 + time * 2.9)) * 0.40 - 0.5;
    off /= 0.34 * smoothstep(-0.10, 0.12, high);
    float heat = 0.88 - off * off - 1.9 * smoothstep(0.66, 1.0, high) + licks * (0.7 + 1.5 * high);
    return heat * 0.82 - 1.6 * (1.0 - smoothstep(torn - 0.25, torn + 0.02, high));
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
        add_balls(on / size);
        float light = dot(vec3(heap.xy, sqrt(heap.z)), vec3(-0.42, -0.66, 0.62)) * 0.5 + 0.5, there = 1.0 - open;
        gl_FragColor = vec4(tint.rgb * (0.50 + 0.62 * light), 1.0) * (tint.a * there * there * (1.6 - 0.6 * there));
    } else if (shape < 1.5) {
        // The older, the more of it has burnt away from its edges.
        add_balls(on / size);
        float there = 1.0 - open;
        there *= mix(there, 1.0, min(size * 0.08, 1.0));  // a small one is not all core
        float heat = there * 1.06 + 0.16 - age + (noise(on * (1.7 / sqrt(size))) - 0.5) * (0.20 + 1.1 * age);
        gl_FragColor = vec4(burning(heat, tint.rgb), 1.0) * (tint.a * smoothstep(0.02, 0.24, heat) * smoothstep(0.0, 0.25, 1.0 - open));
    } else if (shape < 2.5) {
        float heat = tongue(vec2(on.x, size - on.y) / (size * 1.45 * (1.0 - age) + 0.1), Time * 0.11 + how.w * 3.7, 0.0);
        gl_FragColor = vec4(burning(heat, tint.rgb), 1.0) * (tint.a * smoothstep(0.02, 0.20, heat));
    } else if (shape < 3.5) {
        gl_FragColor = vec4(tint.rgb * (near * near * tint.a), 0.0);
    } else if (shape < 4.5) {
        // Two fine rays that cross in a bright point.
        vec2 way = abs(on);
        float arm = max(1.0 - max(way.x, way.y) / size, 0.0), thin = min(way.x, way.y) / (Fine * 0.6 + 0.10 * size * arm * arm);
        float star = arm * max(1.0 - thin * thin * 0.5, 0.0) + near * near * near * 0.30;
        gl_FragColor = vec4(mix(tint.rgb, vec3(tint.a > 0.0 ? 1.0 : 0.0), arm * arm * 0.6) * (star * tint.a), 0.0);
    } else if (shape < 5.5) {
        float far = length(on), wide = 1.2 + 2.6 * (1.0 - age), off = (size * age - far) / wide;
        float line = off < 0.0 ? max(1.0 + off * 1.4, 0.0) : max(1.0 - off * 0.45, 0.0);
        gl_FragColor = vec4(tint.rgb, 0.0) * (line * line * tint.a);
    } else if (shape < 6.5) {
        vec4 seen = leaf(on / size, size, age * 255.0, how.w);
        gl_FragColor = vec4(seen.rgb * tint.rgb, seen.a) * tint.a;
    } else if (shape < 7.5) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, tint.a * near * (2.0 - near));
    } else if (shape < 8.5) {
        gl_FragColor = stone(on / size, size, age * 6.2832) * tint.a;
    } else if (shape < 9.5) {
        float heat = age < 0.002 ? blaze(vec2(on.x, size - on.y) / size) : column(on, size, age);
        gl_FragColor = vec4(burning(heat, tint.rgb), 1.0) * (tint.a * smoothstep(0.03, 0.17, heat) * step(on.y, size));
    } else if (shape < 10.5) {
        gl_FragColor = shard(on / size, size, age * 255.0) * tint.a;
    } else if (shape < 11.5) {
        float far = length(on), light = 0.86 - 0.20 * dot(on, vec2(0.42, 0.90)) / size;
        gl_FragColor = vec4(tint.rgb * light, 1.0) * (tint.a * (1.0 - smoothstep(size - Fine * 0.5, size + Fine * 0.5, far)));
    } else if (shape < 12.5) {
        // Soot on the floor, in rays that chance made longer or shorter.
        vec2 way = on / max(length(on), 0.01);
        float rays = noise(way * 2.4 + 5.0) * 0.5 + noise(way * 5.6 + 11.0) * 0.5, much = 1.0 - length(on) / (size * (0.50 + 0.50 * rays));
        much += 0.22 * (noise(on * 0.7) - 0.5);
        gl_FragColor = vec4(tint.rgb, 1.0) * (tint.a * smoothstep(0.0, 0.62, much));
    } else if (shape < 13.5) {
        // From its tail to its round head. The seed says how much longer than wide it is.
        vec2 at = on / (size + 1.0);
        float far = how.w * 0.25, along = (0.5 + 0.5 * at.x) * far, part = along / far;
        vec2 off = vec2(max(along - far + 1.0, 0.0), at.y / mix(0.35, 1.0, part));
        float much = max(1.0 - dot(off, off), 0.0) * mix(part * part, 1.0, step(far, 2.1));
        gl_FragColor = vec4(tint.rgb, age) * (min(much * 1.5, 1.0) * tint.a);
    } else if (shape > 14.5) {
        gl_FragColor = ice(on, size, age) * tint.a;
    } else {
        // A small light with a core.
        float wide = min(size * 2.2, size + 1.0), core = max(1.0 - dot(on, on) / (wide * wide), 0.0);
        gl_FragColor = vec4(mix(tint.rgb, vec3(1.0), core * core * core * 0.5) * (core * core * core * tint.a), 0.0);
    }
}
)";

}  // namespace beyond
