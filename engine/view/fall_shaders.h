// The shaders of water that falls over a wall.
#pragma once

namespace beyond {

// How water falls: it leaves the edge at one speed and gets faster and faster. What has left it at the same moment stays together, so its pattern
// is a matter of when that was, and grows longer by itself on the way down.
constexpr const char* kFalling = R"(
const float kLeaves = 0.72, kPull = 0.050;  // pixels in a step, and so much more in every step
float fallen_for(float way) { return way < 0.0 ? way / kLeaves : (sqrt(kLeaves * kLeaves + 2.0 * kPull * way) - kLeaves) / kPull; }
)";

constexpr const char* kFallVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Size;      // width, length, time, and whether the room is lit
varying vec2 on;        // from its left edge and from that of the wall. Of foam and mist from the middle of the foot
varying vec4 made;      // where it is on the floor, whether it is foam (1), mist (0.75) or nothing yet (0.5), and how high it is over its foot
varying vec3 light;
varying vec3 seen;      // how much of it the game shows in a dark room
varying float when;     // so many steps ago it has left the edge
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    seen = shown_there(in_Position.xy, vec3(0.0, 0.0, 1.0));
    on = in_TextureCoord;
    when = fallen_for(on.y);
    made = vec4(in_Position.xy, in_Colour.a, Size.y - in_TextureCoord.y);
    vec3 sum = dull_light(in_Position, normalize(vec3((in_Colour.rg * 255.0 - 128.0) / 127.0, 0.45)), 1.0, 0.85, 0.5);
    sum = (mix(sum, vec3(dot(sum, vec3(0.33))), 0.4) * 0.92 + 0.18 * dot(Ambient, vec3(0.33))) * mix(0.50, 1.0, Size.w);
    light = limited(sum);
}
)";
constexpr const char* kFallFragment = R"(
varying vec2 on;
varying vec4 made;
varying vec3 light;
varying vec3 seen;
varying float when;
uniform vec4 Size;
uniform vec4 Deep;
uniform vec4 Shallow;
uniform vec4 Web;            // and how white its foam is. Where it is green it stays so in the light of a lamp
uniform vec2 Left;           // on the way into another hall: of its light, and of itself
uniform sampler2D Water;
uniform vec4 OnWater;
uniform float Dense;         // pixels of the target for one of the game
float chance(float number) { return fract(sin(number * 12.9898) * 43758.547); }
// 1 from there on, with an edge as wide as a pixel. `steep` is how much `at` changes over one of the game's.
float cut(float from, float at, float steep) { return clamp((at - from) * Dense / steep + 0.5, 0.0, 1.0); }
// How much of what lies below there is water. What has run onto a floor says there how deep it is (kShoreFragment).
float on_liquid(vec4 shore) { return shore.b < 0.03 ? smoothstep(0.20, 0.32, shore.r) : smoothstep(0.35, 0.65, shore.r); }
// The columns of the game, each with two round tongues and a notch between them: so far above their tips a wave is at this place.
float higher(float aside) { float off = aside - 0.42; return off * off * (off < 0.0 ? 11.0 : 14.0); }
// One wave after the other leaves the edge in each of them, and none keeps the time of its neighbour. How much of one has passed since its front, how
// strong it is, and how many steps it lasts.
vec3 wave(float left, float column) {
    float own = chance(column + 3.0), lasts = 7.8 + 3.4 * own, beat = left / lasts + own * 5.0;
    return vec3(fract(beat), chance(floor(beat) * 1.7 + column * 31.3) * (0.7 + 0.5 * fract(own * 7.0)), lasts);
}
#ifdef SMALL
// The same columns, waves and foam from a few sums.
vec4 falling(float time, vec3 white, float green) {
    float fast = kLeaves + kPull * max(when, 0.0), left = time - when, far = clamp(on.y / Size.y, 0.0, 1.0);
    float thread = 0.65 * sin(made.x * 2.1 + 2.5 * sin(made.x * 0.37 + left * 0.06)) + 0.45 * sin(made.x * 3.3 + left * 0.21);
    float column = floor(on.x / 16.0), across = fract(on.x / 16.0) * 2.0 - 1.0, aside = abs(across), high = higher(aside);
    vec3 last = wave(left - (high + 1.3 * thread) / fast, column), pale = Shallow.rgb * vec3(1.70, 1.50, 1.25);
    float gap = smoothstep(0.72, 1.0, aside), dense = (0.34 + 0.90 * far) * (0.45 + 0.85 * last.y) * (1.0 - gap), torn = 0.46 + 0.17 * thread + 0.62 * dense * (1.0 - last.x) * (1.0 - 0.45 * last.x);
    vec3 colour = Deep.rgb * (0.45 + 0.25 * green) + Shallow.rgb * ((0.45 - 0.25 * far) * (1.0 - last.x) + 0.10 * thread);
    colour = mix(colour, mix(pale, white, smoothstep(0.70, 1.02, torn)), smoothstep(0.58, 0.80, torn));
    // At the edge it takes the light. Before that it is a brook with a bank, and in the mines it is smooth and pale and fills what is laid out for it.
    float over = on.y - 2.6 + high * 0.85, side = min(on.x, Size.x - on.x), bank = side + (1.0 - green) * (6.0 * smoothstep(-7.0, 0.0, on.y) - 2.5 - sin(on.y * 0.21)), upper = 1.0 - smoothstep(-2.0, 1.0, over);
    vec3 calm = mix(mix(Shallow.rgb * 0.6, Deep.rgb, smoothstep(0.0, 9.0, bank)), Shallow.rgb * vec3(1.30, 1.10, 1.10), 0.75 * green) * (0.95 + 0.20 * thread);
    calm = mix(vec3(0.16, 0.13, 0.08) * (1.0 - 0.7 * green), calm, smoothstep(-0.4, 1.2, bank));
    colour = mix(colour, Shallow.rgb * (0.9 + 0.2 * thread), 0.8 * (1.0 - smoothstep(0.0, 7.0, over)));
    colour = mix(colour, mix(pale, white, smoothstep(0.0, 0.8, thread)), (0.70 + 0.30 * thread) * (1.0 - smoothstep(0.4, 1.8, abs(over - 0.4))));
    return vec4(mix(colour, calm, upper), mix(smoothstep(-0.6, 0.6, side + (1.0 + 2.0 * far) * thread), smoothstep(-2.6, -1.6, bank) * (1.0 - made.z * 2.0), upper));
}
vec4 foot(float time, vec3 white) {
    float across = fract((on.x + Size.x * 0.5) / 16.0) * 2.0 - 1.0, down = on.y, inside = Size.x * 0.5 + 1.0 - abs(on.x), bow = down + 2.6 * across * across;
    float uneven = abs(sin(made.x * 0.31 + 1.2 * sin(made.x * 0.13 + time * 0.03))) + 0.7 * abs(sin(made.x * 0.83 - time * 0.05)), ring = sin(bow * 1.05 - time * 0.21);
    float foam = 2.4 + 3.6 * uneven - down - 9.0 * (1.0 - smoothstep(-13.0, 3.0, inside));
    vec4 made_of = vec4(Shallow.rgb * 1.4, 0.5 * max(ring, 0.0) * (1.0 - smoothstep(4.0, 24.0, bow)) * smoothstep(-3.0, 3.0, inside));
    made_of = mix(made_of, vec4(mix(Shallow.rgb * 1.6, white, smoothstep(0.0, 3.0, foam)), 1.0), smoothstep(-1.0, 0.6, foam));
    return made_of * vec4(1.0, 1.0, 1.0, step(0.8, down) * on_liquid(texture2D(Water, OnWater.xy + made.xy * OnWater.zw)));
}
vec4 spray(float time, vec3 white) {
    float beside = (on.x + Size.x * 0.5) / 16.0, across = fract(beside) * 2.0 - 1.0, inside = Size.x * 0.5 + 1.0 - abs(on.x), up = on.y;
    vec3 last = wave(time - fallen_for(Size.y), floor(beside));
    float leap = 3.0 + 30.0 * last.y * (1.0 - across * across) * last.x * (1.0 - last.x) * (1.0 - last.x) + 1.4 * sin(made.x * 1.9 + time * 0.3), heap = (1.0 - smoothstep(-0.8, 0.8, up - leap)) * smoothstep(-0.5, 2.5, inside);
    return vec4(mix(Shallow.rgb * 1.4, white, 0.6 + 0.4 * heap), max(0.9 * heap, 0.32 * (1.0 - smoothstep(0.0, 26.0, up)) * smoothstep(-8.0, 6.0, inside)));
}
#else
uniform sampler2D Noise;
vec4 noise(vec2 at) { return texture2D(Noise, at); }
// Threads of water beside each other: so wide, and so many steps long.
vec4 threads(float wide, float left, float lasts) { return noise(vec2(made.x / wide, left / lasts + made.x * 0.137)); }
// Single drops in front of all, quicker than the rest and drawn out by it.
float quick(float time, float fast, float far) {
    float cell = floor(made.x / 2.1), own = chance(cell), slow = 19.0 + 17.0 * own;
    float turn = (time - when * 0.86) / slow + own * 7.0, number = floor(turn), behind = (turn - number) * slow * fast, dice = chance(number * 3.1 + cell * 0.71);
    float off = abs(fract(made.x / 2.1) - 0.2 - 0.6 * dice) * 2.1, length = (0.8 + 2.4 * dice) * fast;
    return (1.0 - cut(0.17 + 0.12 * own, off, 1.0)) * cut(0.0, behind, 1.0) * max(1.0 - behind / length, 0.0) * step(0.50 - 0.25 * far, dice) * smoothstep(6.0, 16.0, on.y);
}
// Before it falls it is a brook with a bank: wet earth, stones that one sees through shallow water, and lines that are drawn to the edge. In the mines nobody sees
// through it: it is smooth and pale, and from one side to the other it fills what is laid out for it.
vec4 brook(vec4 stones, float line, float swell, float green) {
    float side = on.x > Size.x * 0.5 ? 1.0 : 0.0, uneven = 6.0 * smoothstep(-7.0, 0.0, on.y) - 3.5 - sin(on.y * 0.21 + side * 2.0) - 0.8 * sin(on.y * 0.53 + side);
    float bank = mix(on.x, Size.x - on.x, side) + (1.0 - green) * uneven;
    float deep = smoothstep(0.0, 14.0, bank);
    vec3 bed = mix(vec3(0.10, 0.11, 0.10), vec3(0.42, 0.40, 0.33), smoothstep(0.25, 0.80, 1.0 - stones.b) * (0.45 + 0.9 * stones.g)) * mix(vec3(0.9), Shallow.rgb * 1.6, 0.35 + 0.65 * deep);
    vec3 calm = mix(mix(bed, Deep.rgb * (0.85 + 0.15 * swell), 0.25 + 0.50 * deep), Shallow.rgb * vec3(1.30, 1.10, 1.10) * (1.0 + 0.10 * swell), 0.85 * green);
    calm = mix(calm, Shallow.rgb * vec3(1.50, 1.40, 1.25), (0.25 + 0.50 * smoothstep(-30.0, 0.0, on.y)) * smoothstep(0.50, 0.82, line));
    calm = mix(vec3(0.16, 0.13, 0.08) * (1.0 - 0.7 * green), calm, smoothstep(-0.4, 1.2, bank));
    return vec4(calm, smoothstep(-2.6, -1.6, bank) * (1.0 - made.z * 2.0));
}
vec4 falling(float time, vec3 white, float green) {
    float fast = kLeaves + kPull * max(when, 0.0), left = time - when, far = clamp(on.y / Size.y, 0.0, 1.0);
    vec4 thin = threads(19.0, left, 230.0), fine = threads(7.0, left, 70.0), stones = noise(vec2(made.x / 74.0 + 0.1, on.y / 58.0));
    float fibre = 0.45 * thin.r + 0.55 * fine.r, sway = sin(left * 0.045 + made.x * 0.05), swell = sin(left * 0.031 + made.x * 0.083 + 2.0);
    float at = on.x + 1.4 * sway, column = floor(at / 16.0), across = fract(at / 16.0) * 2.0 - 1.0, swing = sin(left * 0.09 + column * 2.4);
    float aside = abs(across + 0.14 * swing * (1.0 - across * across)), high = higher(aside) * (1.0 + 0.2 * swell) + 0.9 * swing * across;
    vec3 last = wave(left - (high + 3.0 * (thin.g - 0.5) + 2.5 * far * (fine.g - 0.5)) * (1.0 + 0.5 * far) / fast, column);
    float behind = last.x, above = behind * last.z * fast, gap = smoothstep(0.72, 1.0, aside);
    vec3 pale = Shallow.rgb * vec3(1.70, 1.50, 1.25);
    // Behind it is the rock of the wall, wet and dark.
    vec3 rock = mix(vec3(0.02, 0.03, 0.05), vec3(0.21, 0.22, 0.24), smoothstep(0.15, 0.60, 1.0 - stones.b) * (stones.g * 1.5 - 0.15)) + Deep.rgb * 0.10;
    // The sheet itself is clear. It is thick in the middle of its columns, takes light at its folds, and tears on its way.
    float sheet = clamp(1.10 - 1.15 * far - 0.5 * gap + 0.12 * swell + 1.1 * (thin.r - 0.5) - 0.35 * behind + 0.45 * green, 0.0, 1.0);
    vec3 glass = mix(Deep.rgb * 0.85, Shallow.rgb * 0.85, clamp(0.20 + 0.55 * (1.0 - behind) - 0.25 * across + 0.6 * (thin.r - 0.5), 0.0, 1.0));
    vec3 colour = mix(rock, glass, 0.15 + 0.80 * sheet) + Shallow.rgb * (0.50 * sheet * smoothstep(0.56, 0.80, fibre));
    // Full of air it is white: densest at the front of a wave, and thinner and thinner behind it.
    float dense = (0.34 + 0.60 * far + 0.40 * far * far) * (0.55 + 0.75 * last.y) * (1.0 - gap), torn = fibre + 0.66 * dense * (1.0 - behind) * (1.0 - 0.45 * behind) - 0.10 * smoothstep(0.3, 1.0, behind);
    colour = mix(colour, mix(pale, white, smoothstep(0.74, 1.04, torn)) * (0.82 + 0.5 * (fine.g - 0.5) - 0.10 * across), smoothstep(0.62, 0.80, torn) * clamp(above * Dense * 0.4, 0.0, 1.0));
    // At the edge it bends over like glass. There it has the light of the sky, broken by its folds.
    float over = on.y - 2.6 + high * 0.85 - 0.5 * swell, bend = 1.0 - smoothstep(0.0, 9.0, over + 6.0 * (thin.r - 0.5)), drops = quick(time, fast, far);
    colour = mix(colour, mix(Shallow.rgb * 0.95, Deep.rgb * 0.9, clamp(over / 7.0 + 0.6 * across * across, 0.0, 1.0)) * (0.55 + 0.90 * fibre), bend * 0.9);
    colour = mix(colour, white, 0.8 * drops);
    // Its sides fray to single threads and drops. The rock beside it is wet: dark, with small lights on it.
    float side = min(on.x, Size.x - on.x), free = smoothstep(4.0, 20.0, made.w), hold = smoothstep(-0.8, 0.8, side + (2.0 + 6.0 * far) * (fibre - 0.55)), wet = 0.65 * smoothstep(-6.0, -0.5, side) * smoothstep(0.0, 6.0, on.y) * free;
    hold = max(hold, 0.8 * drops) * max(smoothstep(-0.2, 0.2, side), free);
    vec3 beside = vec3(0.01, 0.01, 0.02) + Shallow.rgb * (0.7 * smoothstep(0.84, 0.96, stones.b * (0.6 + 0.8 * fine.g)));
    vec4 water = vec4(mix(beside, colour, hold / max(hold + wet * (1.0 - hold), 0.001)), hold + wet * (1.0 - hold));
    if (over < 6.0) {
        vec4 calm = brook(stones, fibre, swell, green);
        calm.rgb *= 1.0 - 0.55 * (1.0 - smoothstep(0.0, 3.5, abs(over + 3.5))) * (1.0 - fibre);
        water = mix(calm, water, smoothstep(-3.0, 1.5, over));
        // The light of the sky lies on the bend, and every fold of the stream breaks it.
        float folds = 0.5 * fibre + 0.25 + 0.14 * sin(made.x * 0.9 + 2.0 * sin(made.x * 0.31 + time * 0.011)) + 0.08 * sin(made.x * 2.3 - time * 0.017), line = abs(over - 0.4 + 2.0 * (thin.g - 0.5));
        water.rgb = mix(water.rgb, pale, (0.15 + 0.75 * smoothstep(0.38, 0.60, folds)) * (1.0 - smoothstep(0.0, 3.4, line)));
        water.rgb = mix(water.rgb, white, smoothstep(0.50, 0.60, folds) * (1.0 - cut(0.30 + 4.0 * max(folds - 0.54, 0.0), line, 1.0)));
    }
    return water;
}
// Where it dives in: every wave throws out a ring, and foam that is thick at first, and torn to a thin net and to pieces by the stream.
vec4 foot(float time, vec3 white) {
    vec4 shore = texture2D(Water, OnWater.xy + made.xy * OnWater.zw);
    float beside = on.x + Size.x * 0.5, across = fract(beside / 16.0) * 2.0 - 1.0, down = on.y, inside = Size.x * 0.5 + 1.0 - abs(on.x), uneven = sin(made.x * 0.17 + 2.0 * sin(made.x * 0.06 + time * 0.007));
    vec4 net = noise(vec2(made.x / 58.0 + 0.02 * sin(made.y * 0.16 - time * 0.05), (made.y - time * 0.30) / 50.0)), froth = noise(vec2(made.x / 19.0, (made.y - time * 0.36) / 17.0));
    float bow = down + 2.6 * across * across - 1.5, since = bow * (1.0 + bow / 26.0) / 0.30, waves = sin((time - fallen_for(Size.y) - since) * 0.21 + 0.7 * uneven);
    float strength = (1.0 - smoothstep(3.0, 26.0, bow)) * smoothstep(0.0, 2.0, bow) * smoothstep(-3.0, 3.0, inside);
    vec4 made_of = vec4(waves > 0.0 ? Shallow.rgb * vec3(1.5, 1.35, 1.2) : Deep.rgb * 0.5, strength * (0.55 * waves * waves));
    // Its white lies before it in the water: upright strokes, which small waves break into pieces.
    vec4 small = noise(vec2(made.x / 120.0, (made.y - time * 0.12) / 34.0));
    float row = made.y * 2.0 - time * 0.13 + 9.0 * (small.r - 0.5) + 5.0 * (small.g - 0.5);
    float hangs = smoothstep(0.47, 0.60, noise(vec2((made.x + 1.6 * cos(row)) / 27.0, time * 0.0013)).r) * smoothstep(-0.2, 0.7, sin(row));
    hangs *= smoothstep(5.0, 12.0, down) * (1.0 - smoothstep(12.0, 42.0, down)) * smoothstep(-1.0, 6.0, inside);
    made_of = mix(made_of, vec4(mix(Shallow.rgb * 1.7, white, 0.45), 1.0), 0.60 * hangs);
    float away = max(down, 0.0), much = 0.92 - 0.052 * away + 0.5 * (1.0 - smoothstep(0.0, 5.0, down)) - 1.0 + smoothstep(-13.0, 3.0, inside) + 0.14 * uneven;
    float foam = (net.b * max(0.62 - 0.012 * away, 0.2) + froth.r * (0.55 + 0.016 * away) + much - 1.12) * cut(-2.4 - 11.0 * (froth.g - 0.5), down, 1.0);
    vec3 thinner = mix(Shallow.rgb * vec3(1.45, 1.40, 1.20), white, 0.22), thicker = mix(thinner, white, clamp(1.15 - 0.055 * away + 1.6 * (froth.g - 0.5), 0.0, 1.0));
    made_of = mix(made_of, vec4(thinner, 1.0), 0.55 * smoothstep(-0.05, 0.12, foam));
    made_of = mix(made_of, vec4(thicker, 1.0), 0.95 * smoothstep(0.07, 0.30, foam));
    return made_of * vec4(1.0, 1.0, 1.0, on_liquid(shore));
}
// What stands over it: water that leaps up whenever a wave arrives and falls apart to drops, and thin mist.
vec4 spray(float time, vec3 white) {
    float beside = on.x + Size.x * 0.5, column = floor(beside / 16.0), across = fract(beside / 16.0) * 2.0 - 1.0, inside = Size.x * 0.5 + 1.0 - abs(on.x), up = on.y;
    vec3 last = wave(time - fallen_for(Size.y), column);
    float leap = last.y * (1.0 - across * across) * 5.0 * last.x * exp(1.0 - 5.0 * last.x);
    vec4 jump = noise(vec2(made.x / 58.0 + 0.3, time * 0.009 - up / 150.0)), drops = noise(vec2(made.x / 17.0 + 0.02 * up, (up - time * 0.34) / 19.0));
    float heap = 0.95 + 2.6 * (jump.g - 0.5) + 1.1 * leap - up / 7.0 - 2.5 * (1.0 - smoothstep(-1.0, 4.0, inside)), there = drops.r + 0.75 * heap - 0.75;
    float torn = smoothstep(0.0, 0.12, there + (0.20 + 0.06 * up) * (drops.g - 0.60)) * smoothstep(0.0, 2.0, up);
    float mist = 0.50 * (1.0 - smoothstep(0.30, 0.95, abs(on.x) / (Size.x * 0.5 + 20.0))) * (1.0 - smoothstep(0.0, 0.85, up / 44.0 + (0.5 - jump.r) * 0.6)) * smoothstep(0.0, 12.0, up + 12.0 * smoothstep(0.0, 6.0, inside));
    vec3 pale = mix(Shallow.rgb * vec3(1.70, 1.50, 1.25), white, clamp(0.45 + there + 1.6 * (drops.g - 0.5), 0.0, 1.0));
    return vec4(mix(mix(Shallow.rgb * 1.4, white, 0.6), pale, torn), mix(mist, 0.92 - 0.03 * up, torn));
}
#endif
void main() {
    float time = Size.z, green = step(Web.a, 0.5);
    vec3 white = mix(Web.rgb, vec3(0.80, 0.94, 1.04), Web.a * 1.4);
    vec4 made_of = made.z < 0.6 ? falling(time, white, green) : made.z > 0.9 ? foot(time, white) : spray(time, white);
    // In the mines light comes down with the water: it is the brightest thing of its room at the top, and gets darker on its way. It brings that light
    // into the dark, all others are as dark there as the water below them.
    float from_above = green * (0.22 + (made.z < 0.6 ? 1.05 * (1.0 - smoothstep(-8.0, Size.y * 1.05, on.y)) : 0.0));
    vec3 grey = vec3(dot(light, vec3(0.30, 0.59, 0.11)));
    gl_FragColor = shown(shoulder(made_of.rgb * (mix(light, grey, 0.7 * green) + from_above) * mix(seen, vec3(1.0), green)) * Left.x, made_of.a * Left.y);
}
)";

}  // namespace beyond
