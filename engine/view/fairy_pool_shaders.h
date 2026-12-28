// The shaders of the pool of the fairies (fairy_pool.h): a flat piece over the floor through which one looks into a box of stone with water in it.
//
// The picture from above (fairy_pool_picture.h) knows how far each place is from the edge of the water. So the way of a look is followed in a few steps: down to
// the water, bent there, and on to the step along its edge, to the bed or to a wall between them. Nothing in it is painted blue: on its way through water light
// loses first its red and then its green.
#pragma once

namespace beyond {

constexpr const char* kFairyPoolVertex = R"(
attribute vec2 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec2 Middle;    // of the pool, in the room
uniform float Lies;     // how high its floor lies
uniform vec4 OnFloor;
varying vec2 place;     // from there
varying vec2 over;      // so far a look goes for every pixel down
varying vec2 on;        // its place on the canvas of the shadows or of the light
varying vec3 shows;     // how much the game shows of it, in a dark room
#ifdef AROUND
// An eye behind the player is close to some of it and far from the rest. And the front of a basin hides what is drawn on the floor below that.
uniform vec2 Stands;    // how high over the floor the piece lies that is drawn, and how much of it is left
uniform vec2 Pixel;
varying float spans;    // how wide a pixel of the target is there
#define LEVEL (Lies + Stands.x)
#else
#define LEVEL Lies
#endif
void main() {
#ifndef AROUND
    gl_Position = gm_Matrices[4] * vec4(in_Position, LEVEL, 1.0);
#else
    vec3 lies = vec3(in_Position, LEVEL);
    gl_Position = gm_Matrices[4] * vec4(lies, 1.0);
#endif
    place = in_Position - Middle;
    over = (in_Position - EyeAt.xy) / (EyeAt.z - LEVEL);
    on = OnFloor.xy + in_Position * OnFloor.zw;
    shows = shown_there(in_Position, vec3(0.0, 0.0, 1.0));
#ifdef AROUND
    spans = Pixel.x * length(vec3(in_Position, LEVEL) - EyeAt) * sqrt(sqrt(1.0 + dot(over, over)));
#endif
}
)";

constexpr const char* kFairyPoolReads = R"(
varying vec2 place;
varying vec2 over;
varying vec2 on;
varying vec3 shows;
uniform sampler2D gm_BaseTexture;  // the picture: how far from the edge of the water, the slope to the east and to the south, and how light the stone is
uniform vec4 OnPool;    // a place times the last two plus the first two is its place on that
uniform vec2 Pixel;     // how wide a pixel of the target is there, and time
uniform vec4 Depths;    // how far below the floor the water, the step and the bed lie, and how broad the step is
uniform float Rim;      // how broad the stones around it are
uniform vec4 Run;       // where the water of the right basin begins to run along its stone, and which way. That of the left one is its mirrored picture
uniform float RunsFor;  // and how far
uniform vec4 Basin;     // the middle of that basin, and half of how wide and how deep its water is
uniform vec3 Filled;    // how high that stands over the floor, where its corners are cut, and how deep it is
uniform vec4 Hers[4];   // who floats over it: where, and how bright. After the last one: 0
uniform vec4 Petals[3]; // what floats on it: where, and a way along it in the parts of its length
const vec3 kHerLight = vec3(1.0, 0.92, 0.88), kGleam = vec3(0.84, 0.95, 1.0), kSheen = vec3(0.50, 0.66, 0.88);
const vec3 kPale = vec3(0.735, 0.665, 0.505), kGold = vec3(0.600, 0.475, 0.260), kInWater = vec3(0.66, 0.80, 0.98);  // the stone of the basins, and as their water mirrors it
const vec3 kTakes = vec3(0.165, 0.074, 0.0165);  // what a pixel of water leaves out of light
const vec3 kThrown = vec3(0.24, 0.25, 0.60);     // and what comes back out of the deep
#ifdef AROUND
uniform vec2 Stands;
varying float spans;
#define ACROSS spans
#else
#define ACROSS Pixel.x
#endif
vec4 pool_at(vec2 at) { return texture2D(gm_BaseTexture, OnPool.xy + at * OnPool.zw); }
float inside(vec4 here) { return (here.r - 0.5) * 16.0; }
vec2 slope_of(vec4 here) { return (here.gb - 0.5) * 3.0; }
// Whether something is over a line, as softly as a pixel is wide
float over_edge(float far) { return clamp(far / ACROSS + 0.5, 0.0, 1.0); }
// Of her light at a place that faces that way
float hers_at(vec3 at, vec3 face) {
    float sum = 0.0;
    for (int i = 0; i < 4; i++) {
        if (Hers[i].w <= 0.0) break;
        vec3 way = Hers[i].xyz - at;
        float far = dot(way, way), fades = 1.0 / (1.0 + far * 0.0016);
        sum += Hers[i].w * (0.25 + 0.75 * max(dot(face, way) * inversesqrt(far), 0.0)) * mix(1.5 * fades * fades, fades, min(Hers[i].w, 1.0));
    }
    return 1.15 * sum / (1.0 + 0.45 * sum);  // Right below her it is still water, and not white.
}
// How much of a petal is over a place: round at one end, and with a notch in the other. `soft` in pixels. The last two are where on it that is
vec3 petal_at(vec4 petal, vec2 at, float soft) {
    vec2 way = at - petal.xy;
    way = vec2(dot(way, petal.zw), dot(way, vec2(-petal.w, petal.z)));
    float wide = (0.50 + 0.20 * way.x) * sqrt(max(1.0 - way.x * way.x * (0.86 + 0.5 * step(0.0, way.x) * max(0.3 - abs(way.y), 0.0)), 0.0));
    return vec3(clamp((wide - abs(way.y)) / (soft * length(petal.zw)) + 0.5, 0.0, 1.0) * step(abs(way.x), 1.0), way);
}
// How far a place is from the edge of the water of a basin
float in_basin(vec2 at) {
    vec2 from = abs(vec2(abs(at.x), at.y) - Basin.xy);
    return min(min(Basin.z - from.x, Basin.w - from.y), (Filled.y - from.x - from.y) * 0.7071);
}
// How deep it is so far from there
float bowl(float inside_of) { return mix(0.7, Filled.z, smoothstep(0.6, 4.8, inside_of)); }
// What is left of the light that has come so far through water, and what comes back out of it
vec3 left_after(float way) { return exp(-kTakes * way); }
vec3 back_from(float way) { return kThrown * (1.0 - exp(-0.066 * way)); }
// It stays blue under a flame, too: that gives it its light, and little of its colour.
vec3 falls_in(vec3 light, float water) { return mix(light, vec3(dot(light, vec3(0.30, 0.45, 0.25))), 0.75 * water); }
// In a basin only where that is deep: at the rim the flame lies on the stones below it.
vec3 falls_in_basin(vec3 light, float blue) { return mix(light, vec3(0.80, 0.98, 1.14) * dot(light, vec3(0.30, 0.45, 0.25)), 0.92 * blue); }
// How light a colour looks. On the water of a basin nothing is lighter than the stone of its rim is in that light, or it would be foam.
float tone_of(vec3 colour) { return dot(colour, vec3(0.30, 0.59, 0.11)); }
vec3 below_rim(vec3 lit, float rim) {
    float much = tone_of(lit) / max(rim, 0.01);
    much *= much;
    return lit * inversesqrt(sqrt(1.0 + much * much));
}
// What one sees of its surface itself: a line where it meets the stones, the slopes of its rings, and in the back a little of the wall behind it.
vec3 on_top(vec3 lit, vec3 light, float turns, float brim, float back) {
    lit = mix(lit, kSheen * 0.75 * light, 0.16 * back);
    return lit * (1.0 + 2.0 * min(turns, 0.0)) + kSheen * light * (1.9 * max(turns, 0.0) + 0.24 * brim);
}
// She lies in it as a soft light, which its waves pull apart.
float hers_in(vec2 at, vec2 lean) {
    float sum = 0.0;
    for (int i = 0; i < 4; i++) {
        if (Hers[i].w <= 0.0) break;
        float size = 0.35 + 0.65 * min(Hers[i].w, 1.0);
        vec2 way = (at - Hers[i].xy + over * (Hers[i].z + Depths.x)) / (vec2(6.5, 11.0) * size) + lean * vec2(9.0, 5.0);
        sum += Hers[i].w / (size * size) * exp(-dot(way, way));
    }
    return sum;
}
)";

// How light falls through the waves onto its bed, as on that of all other water (water_shaders.h).
constexpr const char* kFairyNet = R"(
#ifdef SMALL
const float kNet = 0.62;
float net_below(vec2 at, float time) {
    float cell = texture2D(Noise, at / 88.0 + vec2(time * -0.0006, time * 0.0004)).b;
    cell *= cell;
    return cell * cell * 2.2 - 0.45;
}
#else
const float kNet = 0.95;
float net_below(vec2 at, float time) {
    float turn = fract(time / 288.0) * 12.0, which = floor(turn);
    at = fract(at / vec2(66.0, 54.0)) * 127.0 + 0.5 + 128.0 * vec2(mod(which, 2.0), floor(mod(which, 4.0) * 0.5));
    vec4 four = texture2D(Grain, vec2((at.x + 256.0 * floor(which * 0.25)) / 2048.0 + 0.625, at.y / 256.0));
    return dot(four, max(1.0 - abs((turn - which) * 3.0 - vec4(0.0, 1.0, 2.0, 3.0)), 0.0)) * 4.0 - 1.0;
}
#endif
)";

constexpr const char* kFairyPoolFragment = R"(
#ifdef FULL
uniform vec2 Middle;
uniform float Lies;
uniform sampler2D Mirror;     // what stands on the floors, upside down
uniform vec4 Screen;          // 1 / the size of the target, and which half of that belongs to this floor
uniform vec4 Waves[8];        // rings that run out from legs and from what has fallen in, as those of all other water (water_shaders.h)
vec4 mirror_at(vec2 at) { return texture2D(Mirror, (clamp(at, 0.002, 0.998) + vec2(Screen.z, 0.0)) * 0.5); }
#ifdef AROUND
vec4 walls_at(vec2 at) { return texture2D(Mirror, (clamp(at, 0.002, 0.998) + vec2(Screen.z, 1.0)) * 0.5); }
#endif
vec2 rings_on(vec2 at) {
    vec2 all = vec2(0.0);
    for (int i = 0; i < 8; i++) {
        if (Waves[i].w <= 0.0) break;
        vec2 way = at + Middle - Waves[i].xy;
        float far = length(way), off = far - Waves[i].z;
        all += way * (sin(off * 1.5) * exp(-0.22 * (off + 1.2) * (off + 1.2)) * smoothstep(1.0, 4.0, far) * Waves[i].w / max(far, 1.0));
    }
    return all;
}
#else
uniform sampler2D Light;      // that on what is level: half of it, and in alpha how much shines white
uniform vec4 OnFloor;
#endif
void main() {
    float time = Pixel.y;
    vec4 top = pool_at(place);
    float in_top = inside(top), there = clamp((in_top + Rim) / ACROSS, 0.0, 1.0);
#ifdef AROUND
    vec2 higher = place;
    float edge = in_basin(higher), basin = step(0.1, Stands.x);
    if (basin > 0.0) {
        there = over_edge(edge + 0.4) * Stands.y;  // up to its stones
        top.a = 0.0;
    }
#endif
    if (there <= 0.0) {
        // The floor beside it lies in its shade.
        gl_FragColor = vec4(0.0, 0.0, 0.0, top.a);
        return;
    }
    float water = over_edge(in_top), side_of_it = place.x < 0.0 ? -1.0 : 1.0;
    vec4 wide = texture2D(Noise, place / 210.0 + 0.31), grit = texture2D(Noise, place / 47.0);

    // --- The stones around it ------------------------------------------------------------------------------------------
    // Old stone is not the same everywhere, moss grows in its joints, and what is close to the water is wet.
    float moss = smoothstep(0.50, 0.66, wide.g * 0.6 + grit.g * 0.4 + 0.10 * (1.0 - smoothstep(-8.0, -6.0, in_top))) * (1.0 - smoothstep(0.30, 0.62, top.a));
    float wet = smoothstep(-2.6, -0.3, in_top + 1.6 * (grit.r - 0.5));
    vec3 colour = mix(kPale, kGold, clamp(0.08 + 0.7 * (wide.r - 0.38) + 0.40 * (0.70 - top.a), 0.0, 1.0)) * (top.a * 1.32 * (0.90 + 0.20 * grit.a));
    colour = mix(colour, vec3(0.20, 0.27, 0.11) * (0.55 + 0.7 * grit.b), moss * 0.80) * (1.0 - 0.36 * wet);
    vec2 slope = slope_of(top) * (1.0 - 0.4 * moss);
    float gloss = 0.10 + 0.42 * wet, sharpness = 0.35 + 0.35 * wet;
    // What the basins have too much of runs along a groove to the pool.
    vec2 turned = vec2(side_of_it, 1.0), from = place * turned - Run.xy;
    float along = dot(from, Run.zw), aside = dot(from, vec2(-Run.w, Run.z));
    float runs = (1.0 - smoothstep(1.00, 1.60, abs(aside) + 0.8 * (grit.r - 0.5))) * smoothstep(-1.5, 0.5, along) * (1.0 - water);
    float spout = (1.0 - smoothstep(3.2, 5.0, abs(aside))) * smoothstep(-4.0, -1.0, along) * (1.0 - water);  // the stone below it
    if (runs > 0.0) {
        float streak = texture2D(Noise, vec2(along / 74.0 - time * 0.0055, aside / 21.0 + 0.4 * turned.x)).r;
        colour = mix(colour, mix(colour * vec3(0.55, 0.82, 0.96), vec3(0.36, 0.54, 0.74), 0.45) + vec3(0.26, 0.32, 0.36) * smoothstep(0.55, 0.74, streak), runs);
        gloss = mix(gloss, 0.75, runs);
        sharpness = mix(sharpness, 0.80, runs);
    }

    // --- The water -----------------------------------------------------------------------------------------------------
    vec3 glows = vec3(0.0);
    vec2 lean = vec2(0.0), at = place + over * Depths.x;
    float brim = 0.0, floats = 0.0, turns = 0.0, back = 0.0, ends_here = 0.0;  // how much of a petal is there, how far its rings turn to the light, and how much of the wall behind it shows in it
    float blue = 0.0;        // how much of a basin's own colour is there,
    float image = 0.0;      // how much of her who stands in it shows there,
    vec4 path = vec4(0.0);  // and what of a flame lies on it: its hue, and how much
    // The water of the basins stands higher than the floor. One sees it over their rim, which is a body of its own (models_fountain.cpp).
#ifndef AROUND
    vec2 higher = place - over * Filled.x;
    float edge = in_basin(higher), basin = step(-1.0, edge);
#endif
    if (basin > 0.0) {
        // From the foot of her who stands in it rings run out, slowly and one after the other.
        vec2 ways = higher * turned - Basin.xy + vec2(0.0, 1.25);
        float out_of = max(length(ways), 1.0), off = out_of - 4.0, turn = 6.2832 * (out_of * 0.23 - time * 0.0062);
        float fades = smoothstep(0.2, 1.6, off) * (1.0 - smoothstep(2.0, 8.5, off)), crest = 0.5 + 0.5 * cos(turn);
        vec2 rings = ways * turned * (sin(turn) * fades * 0.15 / out_of);
        lean = (texture2D(Noise, higher / vec2(150.0, 110.0) + vec2(time * 0.00034, time * 0.00011)).rg - 0.5) * 0.16 + rings;
        turns = -dot(rings, vec2(0.45, 0.90)) * 0.7;
        // Its stones go down to her like those of a bowl. So at the rim one sees them, and only around her the water is deep.
        vec2 goes = over * inversesqrt(1.769 + 0.769 * dot(over, over)) - lean * 0.6;
        float deep = bowl(edge);
        for (int i = 0; i < 3; i++) deep = 0.5 * (deep + bowl(in_basin(higher + goes * deep)));
        vec2 meets = higher + goes * deep;
        float long_way = deep * 2.05 + 9.0 * smoothstep(2.5, 6.0, deep), lines = net_below(meets * 1.3, time) * kNet;
        blue = 1.0 - exp(-0.12 * long_way);
        vec4 ground = pool_at(meets);
        vec3 bed = mix(kPale, kGold, 0.10 + 0.5 * wide.g) * (ground.a * 1.25), gone = back_from(long_way);
        float level = 1.0 - clamp(dot(slope_of(ground), vec2(0.35, 0.65)), -0.30, 0.30);
        colour = (bed * left_after(long_way) * (level * (1.0 + 0.28 * lines)) + gone) * mix(0.70, 1.0, smoothstep(0.0, 1.8, edge));
        glows = (bed * left_after(long_way) * (hers_at(vec3(meets, 0.0), vec3(0.0, 0.0, 1.0)) * (1.0 + 0.45 * lines)) + gone * (0.7 * hers_at(vec3(higher, Filled.x), vec3(0.0, 0.0, 1.0)))) * kHerLight;
        // It draws a bright line where it meets the rim, and her.
        brim = max(0.8 - 0.8 * smoothstep(0.05, 0.60, edge), max(0.7 - 0.7 * smoothstep(0.0, 0.7, abs(off)), 1.7 * crest * crest * crest * fades * (0.2 + 0.8 * blue)));
        // Below her foot her body is mirrored in it, and below each hand that hand, with the arm that comes down to it. What a true mirror has there is mostly her
        // wings, and they would be spots from rim to rim.
#ifdef AROUND
        // An eye that goes around her finds that by the look which the water throws back up: so high it passes her, and so high each of her arms.
        vec2 from_foot = ways * turned + 5.0 * lean;
        float up = max(-dot(from_foot, over) / max(dot(over, over), 0.01), 0.0);
        image = 1.0 - smoothstep(-0.5, 0.5, length(from_foot + over * up) - mix(4.0, 2.3, smoothstep(0.0, 5.5, up)));
        for (float hand = -1.0; hand < 2.0; hand += 2.0) {
            vec2 begins = from_foot - vec2(8.35 * hand, 0.8), goes_by = over + vec2(0.55 * hand, 0.07);
            image = max(image, 1.0 - smoothstep(0.3, 1.1, length(begins + goes_by * clamp(-dot(begins, goes_by) / max(dot(goes_by, goes_by), 0.01), 0.0, 11.0))));
        }
        image *= (0.80 + 0.20 * crest) * (1.0 - 0.60 * smoothstep(5.0, 13.0, up));
#else
        vec2 seen_at = vec2(abs(ways.x + 5.0 * lean.x), ways.y + 5.0 * lean.y);
        float down_to = seen_at.y - 2.0, waist = seen_at.y - 5.9;
        float body = (1.0 - smoothstep(-0.5, 0.5, seen_at.x - 1.74 - 0.14 * seen_at.y)) * smoothstep(3.9, 4.5, out_of) * step(0.0, ways.y) * (1.0 - 0.45 * exp(-9.0 * waist * waist));
        float arm = (1.0 - smoothstep(0.3, 1.1, abs(seen_at.x - 7.75 + (0.52 - 0.03 * down_to) * down_to))) * smoothstep(-0.4, 0.2, down_to);
        arm = max(arm, 1.0 - smoothstep(0.3, 1.0, length(vec2(max(abs(seen_at.x - 8.35) - 0.45, 0.0), down_to * 1.15))));
        image = max(body, arm) * (0.80 + 0.20 * crest) * (1.0 - 0.60 * smoothstep(2.0, 7.0, down_to));
#endif
#ifdef FULL
        // Every lamp lays a path of its light on it, from her foot towards itself, and the rings break that into pieces. So does she who floats over the pool.
        vec2 stands = Middle + (Basin.xy - vec2(0.0, 1.25)) * turned;
        for (int i = 0; i < 4; i++) {
            if (LampColour[i].a <= 0.0) continue;
            vec2 to_lamp = LampAt[i].xy - stands, from_her = ways * turned;
            float far = max(length(to_lamp), 1.0), towards = dot(from_her, to_lamp) / far, beside = dot(from_her, vec2(-to_lamp.y, to_lamp.x)) / far + 9.0 * lean.x;
            float comes_here = max(1.0 - far * LampAt[i].w, 0.0);
            vec3 flame = LampColour[i].rgb;
            path += vec4(flame / max(brightest(flame), 0.01), 1.0) * (min(1.5 * brightest(flame) * comes_here * comes_here, 1.0) * smoothstep(3.0, 4.6, towards) * exp(-beside * beside / (2.2 + 0.5 * max(towards, 0.0))) * (0.35 + 0.65 * crest * crest));
        }
#endif
        slope = lean;
        at = higher;
        water = 1.0;
        gloss = 0.45;
        sharpness = 0.88;
    } else if (water > 0.0) {
        float in_it = inside(pool_at(at)), ends = over_edge(-in_it);  // the wall between the floor and the water
#ifdef FULL
        vec4 wave = texture2D(Noise, at / vec2(170.0, 130.0) + vec2(time * 0.00034, time * 0.00011)), fine = texture2D(Noise, at / vec2(74.0, 52.0) - vec2(time * 0.0005, time * 0.0008));
        lean = (wave.rg - 0.5) * 0.17 + (fine.gr - 0.5) * 0.11;
#else
        lean = (texture2D(Noise, at / vec2(150.0, 110.0) + vec2(time * 0.00034, time * 0.00011)).rg - 0.5) * 0.24;
#endif
        // Small rings go out from where that of a basin runs in, and a wide one now and then from below her, as slowly as she breathes.
        vec2 falls = at * turned - Run.xy - Run.zw * RunsFor, ways = at - Hers[0].xy;
        float off = length(falls), out_of = max(length(ways), 1.0);
        vec2 rings = falls * turned * (sin(off * 1.35 - time * 0.11) * exp(-0.17 * off) * 0.10 / max(off, 1.0));
        rings += ways * (sin(out_of * 0.42 - time * 0.035) * exp(-0.022 * out_of) * smoothstep(1.0, 9.0, out_of) * smoothstep(0.5, 0.9, Hers[0].w) * 0.055 / out_of);
#ifdef FULL
        rings += rings_on(at) * 0.7;
#endif
        lean += rings;
        turns = -dot(rings, vec2(0.45, 0.90));
        // The deeper water is the more upright a look goes through it: 1.33 is the number of it.
        vec2 way = over * inversesqrt(1.769 + 0.769 * dot(over, over)) - lean * 0.6;
        float down = Depths.y - Depths.x, deep = Depths.z - Depths.x;
        vec4 on_step = pool_at(at + way * down), on_bed = pool_at(at + way * deep);
        float first = inside(on_step), second = inside(on_bed);
        float lies = over_edge(first - Depths.w), side = lies * over_edge(Depths.w - second), wall = over_edge(-first);
        // How far it comes until it meets something
        float far = mix(down, deep * mix(1.0, clamp((first - Depths.w) / max(first - second, 0.01) + down / deep, down / deep, 1.0), side), lies);
        far = mix(far, down * clamp(in_it / max(in_it - first, 0.01), 0.0, 1.0), wall) * (1.0 - ends);
        vec2 meets = at + way * far;
        vec4 seen = mix(on_step, on_bed, lies);
        float upright = max(max(side, wall), ends), depth = lies * (1.0 - side);
        // A wall has the joints of the stones that lie on it.
        vec3 bed = mix(kPale, kGold, 0.35 + 0.5 * wide.g - 0.2 * lies) * mix(seen.a * 1.25, (0.10 + 0.70 * seen.a) * (0.84 + 0.32 * grit.r), upright);
        vec2 lies_so = slope_of(seen) * (1.0 - upright);
        // What floats on it has its shadow on the bed.
        for (int i = 0; i < 3; i++) bed *= 1.0 - 0.34 * petal_at(Petals[i], meets - vec2(0.25, 0.45) * far, 2.4).x;

        // --- and its light ------------------------------------------------------------------------------------------------
        // It is deeper than its bed looks, all along its outline and most of all in the middle.
        vec2 out_there = (meets - vec2(0.0, -4.0)) / vec2(48.0, 27.0);
        float sinks = depth * max(0.55 * smoothstep(0.0, 3.5, second - Depths.w), smoothstep(0.0, 1.0, 1.0 - dot(out_there, out_there)));
        float lines = net_below(meets, time), long_way = far * (length(vec3(way, 1.0)) + 1.05) * (1.0 - 0.45 * depth) + 17.0 * sinks + 8.0 * side;
#ifdef FULL
        lines = mix(lines, net_below(meets * 0.72 + 31.0, time + 97.0), 0.35 + 0.25 * depth);
#endif
        lines *= (1.0 - 0.6 * upright) * (lines < 0.0 ? 0.45 : kNet) * (0.7 + 0.3 * depth);
        vec3 left = left_after(long_way), gone = back_from(long_way) * (1.0 - side * (0.78 - 0.62 * seen.a));
        float level = 1.0 - clamp(dot(lies_so, vec2(0.35, 0.65)), -0.30, 0.30);
        vec3 sea = bed * left * (level * (1.0 + 0.50 * lines)) + gone;
        // Hers comes from above and goes through the water, too.
        float hers = hers_at(vec3(meets, -far - Depths.x), normalize(vec3(-lies_so, 1.0))), around = hers_at(vec3(at, -Depths.x), vec3(0.0, 0.0, 1.0));
        glows = (bed * left * (hers * (1.0 + 0.85 * lines)) + gone * (0.9 * around)) * kHerLight;
        // Below the bank in the back it is darker, and at its edge the surface bends up and shines a little.
        float shade = mix(0.72, 1.0, smoothstep(0.0, 3.5, in_it));
        brim = (1.0 - ends) * (1.0 - smoothstep(0.20, 1.0, in_it)) * water;
        back = (1.0 - smoothstep(-34.0, 4.0, at.y + 40.0 * lean.y)) * water * (1.0 - ends);
        sea = mix(sea * shade, bed * mix(0.36, 0.62, smoothstep(0.1, 1.0, -in_it)), ends);
        glows *= shade * water;
        colour = mix(colour, sea, water);
        slope = mix(slope, lean, water);
        ends_here = ends;
        water *= 1.0 - ends;
        gloss = mix(gloss * (1.0 - 0.6 * ends), 0.45, water);
        sharpness = mix(sharpness, 0.88, water);
        // Where the thread of water falls in there is a little foam.
        colour = mix(colour, vec3(0.62, 0.72, 0.80), 0.55 * water * (1.0 - smoothstep(0.6, 2.4, off + 2.0 * (texture2D(Noise, at / 19.0 + vec2(time * 0.004, time * -0.003)).r - 0.5))));
        glows += kHerLight * (0.10 * brim * around);
        for (int i = 0; i < 3; i++) {
            vec3 petal = petal_at(Petals[i], at, ACROSS);
            vec3 hue = mix(vec3(0.93, 0.70, 0.78), vec3(0.98, 0.90, 0.88), clamp(0.5 - 0.6 * petal.y + 0.5 * abs(petal.z), 0.0, 1.0)) * (0.92 - 0.10 * (1.0 - smoothstep(0.0, 0.10, abs(petal.z))));
            colour = mix(colour, hue, petal.x * water);
            glows = mix(glows, hue * kHerLight * (0.8 * around), petal.x * water);
            slope = mix(slope, petal.yz * 0.25, petal.x * water);
            gloss *= 1.0 - 0.7 * petal.x;
            floats = max(floats, petal.x * water);
        }
    }
    colour *= shows;
    glows *= 0.3 + 0.7 * shows;

    // --- What falls on both ---------------------------------------------------------------------------------------------
#ifdef FULL
    float high = Filled.x * basin;
    vec3 world = vec3(place + Middle, Lies + high);
    vec4 dark = texture2D(Shadow, on) * (1.0 - basin);
    vec2 reach = still_at(world.xy, high * 2.0);
    // It is pale stone, and the shade at the foot of the basins is painted on it.
    reach.y = mix(1.0, reach.y, 0.40 - 0.25 * spout);
    dark.r *= 1.0 - 0.6 * spout;
    sunned = 1.0 - SunFall.w * (1.0 - reach.x * (1.0 - dark.a));
    find_sky(1.0, reach.y);
    vec3 normal = tilted(vec3(0.0, 0.0, 1.0), -slope);
    see_walls(on, on, high * 2.0);
    raised = 1.0;
    if (Taken.a > 0.0) {
        vec3 back = returned_on(on, 0.0);
        lacks = lacking(back) * (1.0 - returned_level(0.0));
        thrown.rgb += back;
    }
    cornered = mix(1.0, reach.y, 0.55);
    float storms = step(0.001, Night.z);  // storm_shade.h
    if (Pane.w > 0.0) {
        // Who stands in the light of a window takes his piece out of that, here as on any floor (relief_shaders.h).
        float comes = comes_in(world.xy, high) * (1.0 - dark.g * (1.0 - storms));
        sunny = sun_at(world, 0.25) * (comes * (1.0 - 0.92 * Settled * (1.0 - reach.x * (1.0 - dark.a))));
        daylight = by_windows * vec2(comes, 1.0);
    }
    dark.gb *= storms;
    light_up(world, normal, reach.y, moonlight(world.xy) * mix(reach.y, 1.0, 0.5), dark.gb, sharpness, 0.2);
    vec3 light = seen_light(), body = shoulder(colour * (basin > 0.0 ? falls_in_basin(light, blue) : falls_in(light, water * (1.0 - floats))) + glows * Strength.x);
    vec3 lit = body + (1.0 - body * 0.5) * (1.0 - exp(shine * (-gloss * Strength.y)));
    lit *= 1.0 - (0.90 - 0.20 * Ambient / max(brightest(Ambient), 0.01)) * (dark.r * mix(0.42, 0.22, water));
    if (water > 0.0) {
        // It shows who floats over it, and the statues.
        vec4 mirrored = mirror_at(gl_FragCoord.xy * Screen.xy + lean * vec2(0.020, 0.034));
        float much = (0.38 + 0.30 * clamp(4.0 * lean.y, -0.5, 1.0)) * water * (1.0 - floats) * (1.0 - basin);
#ifdef AROUND
        // The flatter one looks over it the more it mirrors, and then the wall behind it as well.
        float skims = smoothstep(0.45, 0.90, 1.0 - inversesqrt(1.0 + dot(over, over))) * water * (1.0 - floats) * (1.0 - basin);
        vec4 wall = walls_at(gl_FragCoord.xy * Screen.xy + lean * vec2(0.020, 0.034));
        lit = mix(lit, wall.rgb + Ambient * (0.18 * (1.0 - wall.a)), 0.55 * skims);
        much = mix(much, 0.85, skims);
#endif
        lit = lit * (1.0 - mirrored.a * much * 0.8) + mirrored.rgb * much;
        lit += kGleam * (0.08 * water * hers_in(at, lean)) * (1.0 - lit);
        float rim = tone_of(kPale * min(light + glows, 1.2));
        lit = mix(lit, path.rgb / max(path.a, 0.01) * (0.85 * rim), 0.7 * min(path.a, 1.0));
        lit = mix(lit, kInWater * falls_in_basin(min(dull + glows, 1.2), 1.0), 0.68 * image);
        lit = on_top(lit, min(dull + glows, 1.2), turns * (1.0 - ends_here), brim, back);
        if (basin > 0.0) lit = below_rim(lit, rim);
    }
#else
    // Right below a basin the floor has none. Its water has what there is beside it.
    vec4 much = texture2D(Light, on - vec2(22.0 * side_of_it, 4.0) * OnFloor.zw * basin) * vec4(2.0, 2.0, 2.0, 1.0);
    much.rgb *= 1.0 - clamp(dot(slope, vec2(0.45, 0.65)), -0.45, 0.45) * (1.0 - water);
    vec3 lit = shoulder(colour * (basin > 0.0 ? falls_in_basin(much.rgb, blue) : falls_in(much.rgb, water * (1.0 - floats))) + glows);
    lit += (1.0 - 0.5 * lit) * (much.a * gloss * (1.0 - water) * 1.6);
    if (water > 0.0) {
        lit += kGleam * (0.12 * water * hers_in(at, lean)) * (1.0 - lit);
        lit = mix(lit, kInWater * falls_in_basin(min(much.rgb + glows, 1.2), 1.0), 0.68 * image);
        lit = on_top(lit, min(much.rgb + glows, 1.2), turns * (1.0 - ends_here), brim, back);
        if (basin > 0.0) lit = below_rim(lit, tone_of(kPale * min(much.rgb + glows, 1.2)));
    }
#endif
    gl_FragColor = shown(lit, there);
}
)";

}  // namespace beyond
