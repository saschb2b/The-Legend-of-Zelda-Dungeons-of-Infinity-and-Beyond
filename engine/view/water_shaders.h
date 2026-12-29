// The shaders of water: how far from its shore a place is, and the surface with the bed below it. water.h says what each water of the game is
// like, and fall_shaders.h has what falls over a wall.
#pragma once

namespace beyond {

// How far from the shore water is: red has its shape, green the same with soft edges, blue how many of eight rows it is below the bank in
// the north, and alpha the shape with very soft ones. The soft ones come from small pictures, which are drawn across and then down.
// What lies on a floor without a frame has no bank, so blue is 0 there, and red says how deep it is (free_pools.h).
constexpr const char* kShoreFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Soft;
uniform sampler2D Wide;
uniform vec2 Step;
void main() {
    float soft = texture2D(Soft, place).a, wide = texture2D(Wide, place).a, below = 1.0;
    vec4 drawn = texture2D(gm_BaseTexture, place);
    if (drawn.g > 0.5) {
        gl_FragColor = vec4(drawn.r, soft, 0.0, wide);
        return;
    }
    // Further from the shore there is no bank. Every pixel of the shape is either wet or dry, so one read between two of them, nearer to the first, tells of both.
    if (soft > 0.01 && soft < 0.99) {
        for (int i = 3; i >= 0; i--) {
            float first = float(i) * 2.0, both = texture2D(gm_BaseTexture, place - Step * min(first + 1.3333, 7.0)).a;
            if (both < 0.83) below = (first + (both < 0.5 ? 0.5 : 1.5)) / 8.0;
        }
    }
    gl_FragColor = vec4(smoothstep(0.4, 0.6, drawn.a), soft, below, wide);
}
)";
constexpr const char* kShoreSoftFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform vec2 Step;
#ifdef FIRST
float at(float far) { return smoothstep(0.4, 0.6, texture2D(gm_BaseTexture, place + Step * far).a); }
#else
float at(float far) { return texture2D(gm_BaseTexture, place + Step * far).a; }
#endif
void main() {
    gl_FragColor = vec4(at(0.0) * 0.16 + (at(1.4) + at(-1.4)) * 0.15 + (at(3.3) + at(-3.3)) * 0.12 + (at(5.3) + at(-5.3)) * 0.09 + (at(7.6) + at(-7.6)) * 0.06);
}
)";
constexpr const char* kShoreWideFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform vec2 Step;
void main() {
    float sum = texture2D(gm_BaseTexture, place).a * 7.0;
    for (float far = 1.0; far < 7.0; far += 1.0) sum += (texture2D(gm_BaseTexture, place + Step * far).a + texture2D(gm_BaseTexture, place - Step * far).a) * (7.0 - far);
    gl_FragColor = vec4(sum / 49.0);
}
)";

// The walls beside water, upside down below their feet (mirror.h). The picture before this one shows what they look like.
constexpr const char* kWallMirroredVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform float Floor;
uniform vec3 EyeAt;
uniform float Fades;    // how much of it is gone with each pixel of its height
varying vec3 shown;     // where that has it
varying float left;     // how much of it is there
varying float faces;    // above 0: that shows this side of it, and the water does, too
void main() {
    vec4 real = gm_Matrices[4] * vec4(in_Position, 1.0);
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    vec3 normal = vec3(aside, sqrt(max(1.0 - dot(aside, aside), 0.0))), below = vec3(EyeAt.xy, Floor * 2.0 - EyeAt.z);
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy, Floor * 2.0 - in_Position.z, 1.0);
    shown = vec3((real.xy + real.w) * 0.5, real.w);
    left = 1.0 - (in_Position.z - Floor) * Fades;
    faces = min(dot(normal, normalize(EyeAt - in_Position)), dot(normal, normalize(below - in_Position)));
}
)";
constexpr const char* kWallMirroredFragment = R"(
varying vec3 shown;
varying float left;
varying float faces;
uniform sampler2D gm_BaseTexture;
void main() {
    vec2 at = shown.xy / shown.z, edge = min(at, 1.0 - at);
    float there = smoothstep(0.0, 0.03, min(edge.x, edge.y)) * smoothstep(0.01, 0.04, faces) * clamp(left, 0.0, 1.0);
    gl_FragColor = vec4(texture2D(gm_BaseTexture, clamp(at, 0.01, 0.99)).rgb * 1.25, 1.0) * there;
}
)";

// What the relief has to know of a liquid.
constexpr const char* kWater = R"(
uniform sampler2D Water;
uniform vec4 OnWater;       // as OnFloor
uniform vec4 Wet;           // how bright the floor beside a liquid is where the room is dark. 0 if there is none. Polish of the floor, time, and
                            // whether the room is lit
uniform float FreeOnly;     // 1 if every liquid on this floor lies free without a built basin
uniform vec4 Deep;          // the colour of its depth, and how much it shines by itself
uniform vec4 Shallow;       // its light colour, and how much silt lies in its corners
uniform vec4 Web;           // that of light on it, and whether its edge is of hewn stone
uniform vec4 Stream;        // so far it runs in a step to the east and to the south, how rough it is, and how much foam it has
uniform float Ice;          // whether it is so cold that some lies along its shore
#ifndef FULL
uniform vec3 EyeAt;
#endif
uniform float Lava;         // so far beside that of this floor the shape of the lava below it lies on the canvas. 0 if there is none
// The rock around it is red for two tiles, as the game has painted it, and less so further up. The softest edge of its shape says how near it is.
// The rock of its pit has some of it wherever it lies lower than the floor, also at its far edge (rock_of_pit).
vec3 from_lava(vec3 at, float in_pit) {
    if (Lava <= 0.0) return vec3(0.0);
    float near = texture2D(Water, OnWater.xy + vec2(Lava, 0.0) + at.xy * OnWater.zw).a;
    return vec3(2.8, 0.26, 0.09) * (max(smoothstep(0.0, 0.32, near), 0.55 * in_pit) * clamp(0.72 - at.z / 64.0, 0.3, 1.0));
}
// So much of all its light is left on rock that has such a glow: it is deep red there as in the drawing, and darker further up. In the light of every other fire
// it would be as pale as the skin of a peach.
float low_in_pit(float z) { return clamp((-20.5 - z) / 7.0, 0.0, 1.0); }
vec3 burnt_rock(vec3 glow, float z) { return mix(vec3(1.0), mix(vec3(0.60, 0.28, 0.26), vec3(0.82, 0.36, 0.32), low_in_pit(z)), min(glow.r * 0.6, 1.0)); }
)";

// Small waves lie across the picture. A light that they mirror falls apart into short strokes, one below the other. Gives how much of one
// is there, and how the wave leans.
constexpr const char* kStrokes = R"(
vec2 strokes(vec2 on, vec2 flow, float time) {
    float ripple = on.y * 1.30 + on.x * 0.06 + flow.x * 9.0 + sin(on.x * 0.11 + time * 0.017) * 0.8;
    return vec2(sin(ripple) + 0.5 * sin(on.x * 0.31 + floor(ripple / 6.2832) * 2.39 + flow.y * 6.0 + time * 0.009), cos(ripple));
}
)";

// The surface of water, which water.h knows the shape of, and its bed below it: the floor of the room, or sand and stones. It lies lower than the floor, so below
// the shore in the north one sees the bank. The light quality has waves of one size and one net of light, and nothing of it is read twice. The smallest has no
// pictures of beds and nets, and takes its net from the cells of the noise.
constexpr const char* kNetBelow = R"(
#ifndef SMALL
// The net of light on a bed (bed_pictures.h). Of its loop each of twelve places has three pictures and the next one.
float net_below(vec2 at, float time) {
    float turn = fract(time / 288.0) * 12.0, place = floor(turn);
    at = fract(at) * 127.0 + 0.5 + 128.0 * vec2(mod(place, 2.0), floor(mod(place, 4.0) * 0.5));
    vec4 four = texture2D(Grain, vec2((at.x + 256.0 * floor(place * 0.25)) / 2048.0 + 0.625, at.y / 256.0));
    return dot(four, max(1.0 - abs((turn - place) * 3.0 - vec4(0.0, 1.0, 2.0, 3.0)), 0.0)) * 4.0;
}
#endif
)";
constexpr const char* kPour = R"(
uniform vec4 Takes[2];      // so much of red, green and blue light loses in every pixel of it, and how deep it is: at its edge, and far from there
uniform vec4 Ground;        // the colour of what lies on its bed, and which of the fine structures that is. 0: the floor of the room goes on below it
uniform vec4 Lit;           // how much the light on its bed is thrown into a net, how wide its meshes are, how bright the water itself is, and how bright the bed
vec2 lean = vec2(0.0);      // of the surface
float surface = 0.0;        // how much of it is there. The bank is none of it, and neither is ice
float depth = 0.0;          // from 0 at the shore to 1
float fold = 0.0;           // how much a wave turns towards the sky, below 0 where one looks into it
float rim = 0.0;            // where it ends
float lines = 0.0;          // how much more or less light than elsewhere the net throws on its bed
float bank = 0.0;           // how much one sees of the wall between its surface and the floor
float brim = 0.0, side = 0.0;  // of the edge of the step in it, and of its side
float foam = 0.0;
vec2 bent = vec2(0.0);      // so far from there the eye meets its bed
vec2 calm = vec2(0.0);      // and the light of a window. The waves break that less, or nobody would know its panes again.
vec4 broad = vec4(0.5);
// Liquid without a frame lies in a flat hollow of the floor (free_pools.h), and its edge is where that looks out of it. First it is a film on wet stone, and with
// its depth its colour comes, and then the net of light.
float lies = 0.0;              // whether it does
float hollow = -1.0;           // how deep it is, in pixels. Below 0 the floor is so much higher
float body = 1.0;              // how much of its colour one sees
float thin = 1.0;              // how wide the line of its edge is. The eye of the game never comes so close, but for one behind the player it has to be narrower.
// How much ice there is: a narrow rim, which is wider in corners. Its edge is torn, and does not move with the waves.
float ice_at(vec4 shore, float down) {
    if (Ice < 0.5 || shore.g > 0.99) return 0.0;
    vec4 torn = noise(world.xy / 61.0);
    float far = min((0.7 * shore.g + 0.3 * shore.a - 0.5) * 15.0, down > 7.8 ? 9.0 : (down - 5.2) * 1.6);  // pixels, about
    return 1.0 - smoothstep(0.0, 0.35, far - 3.6 - 6.0 * (torn.r - 0.45) - 0.8 * (torn.a - 0.5));
}
// Snow lies on it beside the land. Further out one sees dark water through it, and where it ends it is white.
vec3 frozen(vec4 shore, float ice) {
    vec3 thin = mix(vec3(0.80, 0.86, 0.94), vec3(0.46, 0.64, 0.77), smoothstep(0.60, 0.78, shore.g));
    return mix(thin, vec3(0.88, 0.95, 1.0), max(0.6 * smoothstep(0.80, 0.96, noise(world.xy / 47.0).b), 1.0 - smoothstep(0.35, 1.0, ice)));
}
#ifdef FULL
uniform vec2 Fall;          // so far the shadow of the main light falls for every pixel of height. At a height a place has that of the floor which its light
                            // would go on to
uniform vec4 Waves[8];      // rings that run out from legs and from what has fallen in: where the middle is, how wide they are and how high. After the last one: 0
vec2 ringed = vec2(0.0);    // how they lean here
vec2 rings_on(vec2 at) {
    vec2 all = vec2(0.0);
    for (int i = 0; i < 8; i++) {
        if (Waves[i].w <= 0.0) break;
        vec2 way = at - Waves[i].xy;
        float far = length(way), off = far - Waves[i].z;
        // A crest, and a smaller one inside of it
        all += way * (sin(off * 1.5) * exp(-0.22 * (off + 1.2) * (off + 1.2)) * smoothstep(1.0, 4.0, far) * Waves[i].w / max(far, 1.0));
    }
    return all;
}
// Those of a puddle
vec2 waves(vec2 on, float time) {
    return vec2(cos(on.x * 0.23 + on.y * 0.11 + time * 0.045) + 0.7 * cos(on.x * -0.41 + on.y * 0.37 + time * 0.061),
                cos(on.x * -0.13 + on.y * 0.31 + time * 0.052) + 0.7 * cos(on.x * 0.33 + on.y * 0.53 - time * 0.038));
}
#endif
// The waves of the surface, and where on the bed one looks through them. Below a room's own floor goes on: along the shore a hand below the surface, and
// after half a tile there is a step down. Gives how far from here to read its picture.
vec2 look_into(vec4 shore) {
    float time = Wet.z, down = shore.b * 8.0;
    vec2 on = world.xy - Stream.xy * time;
#ifdef FULL
    float still = 1.0 - smoothstep(0.0, 0.05, abs(Stream.x) + abs(Stream.y)), wide = 1.0 + 0.45 * still;
    broad = noise(world.xy / vec2(330.0, 420.0) + vec2(time * 0.0001, time * -0.0002));
    // Fine waves of two sizes, of which the small ones are the faster ones
    vec4 wave = noise(on / (vec2(190.0, 150.0) * wide) + vec2(time * 0.0004, 0.0));
    vec4 fine = noise((on - Stream.xy * (time * 0.5)) / (vec2(92.0, 64.0) * wide) - vec2(0.0007, 0.0005) * (time * still) + (wave.rg - 0.5) * 0.08);
    lean = ((wave.rg - 0.5) * 0.50 + (fine.gr - 0.5) * 0.42) * (Stream.z / 0.9);
    ringed = rings_on(world.xy);
    lean += ringed * 0.8;
#else
    broad = noise(Ground.a < 0.0 ? world.xy / vec2(190.0, 150.0) + vec2(time * 0.0002, time * 0.00013) : on / vec2(170.0, 130.0) + vec2(time * 0.0005, time * -0.0003));
    lean = (broad.rg - 0.5) * Stream.z;
#endif
    fold = lean.y;
#ifdef SMALL
    const vec2 tilt = vec2(0.0, 0.5);
#else
    vec2 tilt = (EyeAt.xy - world.xy) * (0.75 / (EyeAt.z - world.z));
#endif
    if (lies > 0.5 || FreeOnly > 0.5) {
        depth = clamp(hollow * 0.25, 0.0, 1.0);
        body = 1.0 - exp(Ground.a < 0.0 ? -2.4 * max(hollow, 0.0) : -0.60 * (max(hollow, 0.0) + 0.12 * smoothstep(0.0, 0.25, hollow)));
        surface = 1.0;
        if (Ground.a < 0.0) {
            // Thick, so it moves slowly, and one sees nothing below it. It is darker far from its edge.
            depth = smoothstep(0.62, 1.0, shore.a);
#ifdef FULL
            lean = (noise(world.xy / vec2(290.0, 230.0) + vec2(time * 0.00016, time * -0.00011)).rg - 0.5) * 0.55 + ringed * 0.6;
            fold = lean.y;
#endif
            return vec2(0.0);
        }
#ifdef FULL
        // As still as a puddle
        lean = waves(world.xy, time) * (0.020 + 0.030 * body) + ringed * 0.6;
#else
        lean *= 0.25 + 0.75 * body;
        // Where it ends its skin bends up and draws a thin line, which is faint around a lump of the floor and in the smallest puddles.
        rim = (1.0 - smoothstep(0.04 * thin, 0.24 * thin, hollow)) * smoothstep(0.10, 0.40, shore.a) * (1.0 - 0.55 * smoothstep(0.66, 0.92, shore.a)) * (0.25 + 0.75 * smoothstep(0.38, 0.62, broad.g));
#endif
        fold = lean.y;
        calm = (lean * 0.8 - tilt) * (0.9 * max(hollow, 0.0));
        return bent = (lean * 4.0 - tilt) * (0.9 * max(hollow, 0.0));
    }
    if (Ground.a > 0.0) {
        bank = 1.0 - smoothstep(4.6, 5.4, down);
        depth = smoothstep(0.57, 0.86, shore.a + (broad.g - 0.5) * 0.22);
        float deep = mix(Takes[0].a, Takes[1].a, depth);
        calm = bent = lean * (0.45 * deep) - tilt * deep;
        surface = 1.0 - bank;
        return mix(lean * 2.0, vec2(0.0, -down - 0.6), bank);
    }
    bank = 1.0 - smoothstep(0.8, 1.6, down);
    surface = 1.0 - bank;
    vec2 low = lean * (0.60 * Takes[1].a) - tilt * Takes[1].a;
    float here = smoothstep(0.86, 0.915, shore.g);
#ifdef FULL
    float there = smoothstep(0.86, 0.915, texture2D(Water, OnWater.xy + (world.xy + low) * OnWater.zw).g);
#else
    float there = smoothstep(6.4, 7.6, down);
#endif
    depth = here * there;
    side = here * (1.0 - there);
#ifndef SMALL
    brim = here * (1.0 - here) * 4.0;
#endif
    calm = bent = mix(lean * 1.2 - tilt * Takes[0].a, low, here);
    return mix(bent, vec2(0.0, -down - 0.6), bank);
}
// Through what lies free one looks at the floor, `below`.
const float kDamp = 0.55;
vec3 spread(vec3 below) {
    if (Ground.a < 0.0) {
        lines = 0.0;
#ifdef FULL
        vec3 own = mix(vec3(0.47, 0.018, 0.031), vec3(0.25, 0.005, 0.016), depth);
#else
        // No gloss lies on it, so it is not as dark in its middle, and its round edge has a light line.
        vec3 own = mix(vec3(0.44, 0.017, 0.030), vec3(0.30, 0.008, 0.019), depth);
        own += vec3(0.30, 0.09, 0.09) * (smoothstep(0.12, 0.30, hollow) * (1.0 - smoothstep(0.30, 0.62, hollow)) * (0.3 + 0.7 * smoothstep(0.35, 0.65, broad.r)));
#endif
        return mix(below * vec3(0.80, 0.26, 0.24), own, body);
    }
#ifdef SMALL
    vec3 left = max(1.0 - Takes[1].rgb * (0.49 * Takes[1].a * body), 0.0);
    left *= left;
    left *= left;
#else
    vec3 left = exp(Takes[1].rgb * (-2.25 * Takes[1].a * body));
#endif
    // The net is there in some places, and never all over it like a pattern.
    lines *= Lit.x * smoothstep(0.15, 1.6, hollow) * (lines < 0.0 ? 0.62 : 1.0) * (0.05 + 0.60 * smoothstep(0.45, 0.66, broad.r));
    vec3 sea = below * left * mix(0.78 / kDamp, 2.2, body) + Shallow.rgb * ((1.0 - left.r) * Lit.z * smoothstep(0.0, 0.9, body));
#ifndef FULL
    // Its skin shows how light it is in the room, but not where it is shallow: there it is no lighter than the floor beside it.
    sea = sea * 0.90 + vec3(0.13, 0.15, 0.20) * (0.75 * smoothstep(0.15, 0.80, body) * mix(0.3, 1.0, Wet.w));
#endif
    return sea;
}
// One looks through it at its bed, on which the light draws that net through the waves. On its way down and up again light loses first its red and then its green,
// so what lies deep is blue, and no colour has to be painted over it.
vec3 pour(vec4 shore, vec3 below) {
    float time = Wet.z, down = shore.b * 8.0;
    vec2 there = world.xy + bent, on_net = there - Stream.xy * time;
#ifdef FULL
    // It is fine and sharp where it is shallow, and wide and fainter over the deep.
    lines = mix(net_below(on_net / (vec2(80.0, 64.0) * Lit.y), time), net_below(on_net / (vec2(108.0, 84.0) * Lit.y) + 0.37, time + 61.0), Ground.a > 0.0 ? 0.25 + 0.55 * depth : 0.25) - 1.0;
#elif defined(SMALL)
    // Where two cells of the noise meet there is light, in some places more than in others. Those of a river are as small as its scales in the game.
    bool runs_by = Ground.a > 0.0 && Ground.a < 1.5;
    if (lies > 0.5 || FreeOnly > 0.5) {
        if (Ground.a < 0.0) return spread(below);
        // It is calm: small round meshes that rock a little, and no line goes all the way around one.
        vec4 mesh = noise((on_net + broad.rg * 3.0) / vec2(66.0, 50.0) + vec2(time * -0.0003, time * 0.0002));
        lines = 0.95 * mesh.b * (0.4 + 0.6 * mesh.b) * (0.2 + 0.8 * smoothstep(0.10, 0.62, abs(2.0 * fract(dot(mesh.rg, vec2(2.5, 1.5)) + time * 0.003) - 1.0))) - 0.42;
        return spread(below);
    }
    float cell = noise((on_net + (broad.rg - 0.5) * 16.0) / (runs_by ? vec2(60.0, 47.0) : vec2(112.0, 88.0) * Lit.y) + vec2(time * -0.0007, time * 0.0005)).b;
    cell *= cell;
    lines = cell * cell * (0.68 + 2.0 * broad.g) - 0.42;
#else
    lines = net_below(on_net / (vec2(92.0, 72.0) * Lit.y), time) - 1.0;
#endif
    if (lies > 0.5 || FreeOnly > 0.5) return spread(below);
    vec4 takes = mix(Takes[0], Takes[1], depth);
    vec3 wall = below * mix(vec3(0.92), Shallow.rgb * 0.75, down / 6.0) * (1.0 + 0.7 * (1.0 - smoothstep(0.3, 1.1, down)));
#ifdef SMALL
    // Nearly the same curve, for less
    vec3 left = max(1.0 - takes.rgb * (0.49 * takes.a), 0.0);
    left *= left;
    left *= left;
#else
    vec3 left = exp(takes.rgb * (-2.25 * takes.a));
#endif
    if (Ground.a > 0.0) {
#ifdef SMALL
        vec3 ground = Ground.rgb * (0.70 + 0.50 * broad.r);
#else
        vec4 stones = pattern_at((there + (broad.rg - 0.5) * 14.0) / vec2(90.0, 80.0), 4.0);
        vec3 ground = Ground.rgb * mix(vec3(1.0), mix(vec3(0.50, 0.51, 0.55), vec3(1.03, 1.09, 1.24), stones.b * stones.b), stones.g) * (stones.r * 2.0);
        ground = mix(Ground.rgb * 0.90, ground, 0.95 - 0.35 * depth);
#endif
        if (Ground.a > 1.5) lines *= lines < 0.0 ? 0.62 : 1.0 + 0.35 * lines;
#ifdef FULL
        lines *= Lit.x * (1.48 - 0.46 * depth);
#else
        lines *= Lit.x * (1.20 - 0.46 * depth);
#endif
        lines = mix(lines, lines / (1.0 + 0.35 * max(lines, 0.0)), depth);
#ifdef FULL
        // The bank towards the sun keeps it from what lies in its shade.
        lines = (lines + 1.0) * mix(0.25, 1.0, smoothstep(0.42, 0.62, texture2D(Water, OnWater.xy + (world.xy + lean * 3.0 - Fall * 14.0) * OnWater.zw).g)) - 1.0;
#endif
        // Before its banks it is dark: posts and walls stand in it upside down.
        float edge = 1.0 - smoothstep(0.52, 0.66, shore.g) * smoothstep(0.600, 0.690, shore.a + (broad.g - 0.5) * 0.05);
        vec3 sea = (ground * left * Lit.w + Shallow.rgb * mix(vec3(1.0 - left.r), 1.0 - left, depth) * Lit.z) * (1.0 - 0.62 * edge);
        float runs = length(Stream.xy);
        if (runs > 0.0) {
            // Foam lies where it runs against something, and a little of it goes along the banks. It is lace, and the current takes it along.
            float along = smoothstep(0.50, 0.54, shore.g) * (1.0 - smoothstep(0.56, 0.66, shore.g)) * smoothstep(0.50, 0.70, broad.r) * 0.6;
#ifdef FULL
            float ahead = texture2D(Water, OnWater.xy + (world.xy + Stream.xy / runs * 6.0) * OnWater.zw).g;
            float dams = smoothstep(0.02, 0.22, shore.g - ahead) * smoothstep(0.50, 0.56, shore.g) * (1.0 - smoothstep(0.70, 0.90, shore.g));
            float lace = noise((on_net + lean * 6.0) / vec2(52.0, 44.0)).b;
#ifdef AROUND
            // An eye behind him is close to it, and sees how fine it is.
            lace = mix(lace, noise((on_net + lean * 3.0) / vec2(19.0, 16.0)).b, 0.55);
#endif
            foam = min(Stream.w * 1.25 * max(dams, along) * smoothstep(0.40, 0.72, lace + 0.30 * dams), 1.0);
#else
            foam = min(Stream.w * 1.25 * along * smoothstep(-0.2, 0.8, lines), 1.0);
#endif
        }
#ifdef SMALL
        // Its lines are of the light blue that the game draws them with, and faint beside banks and foam.
        if (runs_by) {
            sea = mix(sea * (0.66 + 0.26 * depth), Shallow.rgb + vec3(0.15, 0.12, 0.36), max(lines, 0.0) * (0.24 + 0.38 * depth));
            lines = 0.0;
            fold *= 0.5;
        }
#endif
        float ice = ice_at(shore, down);
        if (ice > 0.0) {
            sea = mix(sea, frozen(shore, ice), ice * 0.92);
            surface *= 1.0 - ice;
        }
        return mix(sea, wall, bank);
    }
    lines *= Lit.x * (0.36 + 0.64 * depth) * (lines < 0.0 ? 0.62 : 1.0);
    // Silt lies in its corners, over what is painted or carved there.
    float silt = Shallow.a * depth * (1.0 - smoothstep(0.50, 0.82, shore.a + (broad.g - 0.5) * 0.35));
    below = mix(below, vec3(0.30, 0.28, 0.17) * (0.35 + 0.9 * dot(below, vec3(0.33))), silt);
    // Wet stone above the step, its lit edge, and its side in the shade
    vec3 ledge = (below * mix(vec3(0.80), Shallow.rgb, 0.35) + Shallow.rgb * 0.10) * (1.0 + 0.45 * brim), sea = below * left * Lit.w + Shallow.rgb * (1.0 - left.r) * Lit.z;
    sea *= 0.72 + 0.28 * smoothstep(0.70, 0.90, shore.a);
    sea = mix(ledge, sea, depth);
    // The side is a wall of that stone, in blocks.
#ifdef SMALL
    sea = mix(sea, ledge * 0.62, side);
#else
    sea = mix(sea, ledge * ((0.50 + 0.30 * side) * (0.45 + 0.55 * smoothstep(0.35, 0.85, abs(fract(world.x / 8.0) - 0.5) * 8.0))), side);
#endif
    rim = smoothstep(0.50, 0.525, shore.g) * (1.0 - smoothstep(0.545, 0.585, shore.g)) * (0.4 + 1.2 * smoothstep(0.35, 0.65, broad.g)) * surface;
    return mix(sea, wall, bank);
}
// The ground around it is damp, and what is thick has dried there. Gives how much of that there is, and `uneven` is what makes it fade out in some places
// sooner than in others.
float lay_damp(float level, float uneven, inout vec3 colour) {
    float damp = smoothstep(-0.95, -0.12, hollow + 0.6 * uneven) * smoothstep(-1.0, -0.75, hollow) * level;
    if (Ground.a < 0.0) {
        damp *= smoothstep(-0.60, -0.10, hollow + 0.5 * uneven);
        colour = mix(colour, colour * vec3(0.42, 0.15, 0.13) + vec3(0.035, 0.004, 0.003), damp * 0.9);
    } else {
        colour *= 1.0 - (1.0 - kDamp) * damp;
    }
    return damp;
}
// How much of it one sees in a dark room: as much as of the floor around that place. A single pixel would show its drawing on the water.
float seen_there() {
    vec2 a = vec2(5.0, 2.0), b = vec2(-2.0, 5.0), c = -a, d = -b;
    vec4 much = vec4(1.0);
    if (lies > 0.5) {
        // Below what lies free that is a floor. The middles of its tiles are as light as each other, so between four of them only the light changes.
        vec2 in_tile = fract(world.xy / 8.0 - 0.5), left = 1.0 - in_tile;
        a = in_tile * -8.0;
        b = a + vec2(8.0, 0.0);
        c = a + vec2(0.0, 8.0);
        d = a + 8.0;
        much = vec4(left.x * left.y, in_tile.x * left.y, left.x * in_tile.y, in_tile.x * in_tile.y) * 4.0;
    }
    vec3 near = flat_at(at.xy + a).rgb * much.x + flat_at(at.xy + b).rgb * much.y + flat_at(at.xy + c).rgb * much.z + flat_at(at.xy + d).rgb * much.w;
    return mix(min(max(near.r, max(near.g, near.b)) * Wet.x, 1.1), 1.0, Wet.w);
}
#ifdef FULL
// Lays it on the floor. Where its surface bends up to the stone, or down to it if it is thick, it catches the light of what stands on that side.
void lay_free(float level, float sunk, inout float water, inout float seen, inout vec3 colour, inout vec2 slope, inout float gloss, inout float sharpness) {
    float uneven = noise(world.xy / 70.0).g - 0.5, thick = step(Ground.a, -0.5), damp = lay_damp(level, uneven, colour);
    gloss += mix(0.10 - 0.15 * gloss, -0.7 * gloss, thick) * damp;
    sharpness = mix(sharpness, 0.80, damp * (1.0 - thick));
    slope *= 1.0 - 0.55 * damp;
    if (water <= 0.01) return;
    // It is deeper in joints and between scales.
    if (thick < 0.5) body = 1.0 - (1.0 - body) * exp(-0.9 * sunk * smoothstep(0.1, 0.8, hollow));
    // Below it one sees the floor by the shade of its stones: the light comes from the back.
    vec3 sea = pour(vec4(0.0), colour * (1.0 - clamp(dot(slope, vec2(0.5, 0.9)), -0.4, 0.4) * (1.0 - 0.45 * body)));
    // Floors are darker than it in the game's picture, and a film is as light as the floor below it.
    if (Wet.w < 1.0) seen = min(seen_there() * mix(2.4, 1.0, body), 1.1);
    colour = mix(colour, sea * seen, water);
    slope = mix(slope, lean, water * mix(0.35 + 0.65 * body, 1.0, thick));
    // The scales that the game draws on blood are broad here, and slow, and only a little lighter.
    float scales = thick * smoothstep(0.30, 0.95, noise((world.xy + lean * 40.0) / vec2(190.0, 150.0) + Wet.z * vec2(0.0002, 0.00013)).b);
    colour *= 1.0 + 0.20 * scales * water;
    gloss = mix(gloss, thick * (0.70 + 0.25 * scales), water);
    sharpness = mix(sharpness, mix(0.80, 0.94, thick), water);
    float band = water * (1.0 - smoothstep(0.10 * thin, mix(0.42 * thin, 0.75, thick), hollow));
    if (band <= 0.01) return;
    vec2 falls = vec2(texture2D(Water, OnWater.xy + (world.xy + vec2(0.7, 0.0)) * OnWater.zw).r, texture2D(Water, OnWater.xy + (world.xy + vec2(0.0, 0.7)) * OnWater.zw).r) -
        texture2D(Water, OnWater.xy + world.xy * OnWater.zw).r;
    falls /= max(length(falls), 0.02);
    band *= mix(smoothstep(-0.10, 0.12, uneven), 1.0, thick);
    slope += falls * (band * mix(0.40, -0.85, thick));
    rim = thick > 0.5 ? smoothstep(0.02, 0.15, hollow) * (1.0 - smoothstep(0.18, 0.40, hollow)) * smoothstep(0.1, 1.0, dot(falls, vec2(0.6, 0.8))) * 1.2 :
        water * (1.0 - smoothstep(0.10 * thin, 0.22 * thin, hollow)) * (0.35 + 0.65 * smoothstep(0.0, 0.9, dot(falls, vec2(0.6, 0.8)))) * mix(0.40, 1.0, smoothstep(-0.12, 0.10, uneven));
    gloss = mix(gloss, 0.75, band);
}
#endif
#ifndef SMALL
// The sun glitters on the finest waves, in swarms that come and go. Nothing else on water is brighter than white (brighter.h).
vec3 glints(vec3 sun, float time) {
    const vec2 kApart = vec2(2.4, 1.7);
    vec2 grid = (world.xy - Stream.xy * time) / kApart, cell = floor(grid), chance = fract(sin(vec2(dot(cell, vec2(12.99, 78.23)), dot(cell, vec2(39.35, 11.14)))) * 437.585);
    vec2 off = (fract(grid) - 0.3 - 0.4 * chance.yx) * kApart;
#ifdef FULL
    float swarm = noise(world.xy / vec2(190.0, 130.0) + vec2(time * 0.0006, time * -0.0011)).r;
#else
    float swarm = broad.r;
#endif
    swarm = smoothstep(0.50, 0.68, swarm) * smoothstep(0.02, 0.09, fold);
    float spark = smoothstep(0.75, 1.0, sin(time * (0.05 + 0.05 * chance.x) + chance.y * 47.0)) * exp(-dot(off * off, vec2(5.0, 14.0)) * (0.6 + 2.5 * chance.y));
    return brighter(sun * vec3(1.05, 0.80, 0.42) * (spark * swarm), 1.9, spark * swarm);
}
#endif
// The ground beside water is damp. That of a basin is a row of hewn stones, with a gap after every second tile. Gives how much light of its
// own the water throws there.
float lay_edge(vec4 shore, float level, inout vec3 colour, inout float gloss) {
    float beside = level * smoothstep(0.20, 0.50, shore.g) * (1.0 - Web.a), curb = level * smoothstep(0.17, 0.21, shore.g) * Web.a;
    colour *= 1.0 - 0.34 * beside;
    gloss += 0.20 * beside + 0.15 * curb;
    vec2 gap = abs(fract(world.xy / 16.0) - 0.5) * 16.0;
    float worn = 1.34 - 0.55 * (1.0 - smoothstep(0.18, 0.27, shore.g)) - 0.42 * smoothstep(0.38, 0.47, shore.g);
    worn *= 1.0 - 0.40 * (1.0 - smoothstep(0.3, 0.9, min(gap.x, gap.y)));
    colour = mix(colour, mix(colour, vec3(dot(colour, vec3(0.33))), 0.45) * worn, curb);
    return level * smoothstep(0.0, 0.5, shore.a) * smoothstep(0.15, 0.30, Deep.a);
}
)";

// What lies on the surface of water: everything that it mirrors, and what glitters.
constexpr const char* kOnWater = R"(
uniform sampler2D Mirror;     // what stands on both floors, upside down
uniform vec4 Screen;          // 1 / the size of the target, which half of the mirror belongs to this floor, and its height
// What is seen there, and that of the walls beside water. Below that floor or above it lies the other half
vec4 mirror_at(vec2 on) { return texture2D(Mirror, (clamp(on, 0.002, 0.998) + vec2(Screen.z, 0.0)) * 0.5); }
vec4 walls_at(vec2 on) { return texture2D(Mirror, (clamp(on, 0.002, 0.998) + vec2(Screen.z, 1.0)) * 0.5); }
// The flames of a room in it. Every wave shows one where it leans just far enough, so what lies in the water is a row of single strokes and no band: broad ones close
// to each other below the flame, and towards the eye smaller ones with ever more water between them. The last is how much of the water that hides.
vec4 flames_in(vec3 at) {
    vec4 sum = vec4(0.0);
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a < 1.5) continue;
        vec2 eye = EyeAt.xy - LampAt[i].xy, way = at.xy - LampAt[i].xy, along = normalize(eye);
        float burns = 1.0 + 2.5 * (fract(LampColour[i].a + 0.5) - 0.5);
        float high = max(LampAt[i].z - at.z, 1.0), down = dot(way, along) - length(eye) * high / (high + EyeAt.z - at.z), across = dot(way, vec2(-along.y, along.x));
        if (abs(across) > 20.0 || down < -20.0 || down > 110.0) continue;
        float gone = smoothstep(-4.0, 60.0, down), apart = 3.6 + max(down, 0.0) * 0.225;
        float row = (down > 0.0 ? 4.44 * log(1.0 + down / 16.0) : down / 3.6) + lean.y * 15.0 / apart;
        for (float side = -1.0; side < 2.0; side += 2.0) {
            // Two of them, side by side, or one
            if (side > 0.0 && LampColour[i].a < 2.5) break;
            float on = row + side * 0.27, piece = floor(on);
            vec4 own = fract(sin((piece + float(i) * 7.3 + side * 31.7) * vec4(12.99, 78.23, 39.35, 26.65)) * 437.585);
            float turn = Wet.z * (0.030 + 0.025 * own.y) + own.x * 6.28;
            vec2 off = vec2(across + lean.x * 26.0 + (LampColour[i].a > 2.5 ? side * 4.7 : 0.0) + (own.z - 0.5) * mix(2.0, 8.0, gone) + sin(turn * 0.7) * mix(0.4, 1.3, gone), (on - piece - 0.5 + (own.w - 0.5) * 0.36) * apart);
            off.y += off.x * off.x * 0.06 * (own.x - 0.35);
            off /= vec2(mix(4.4, 1.8, gone) * (0.40 + own.y * own.w + 0.35 * own.x), mix(1.35, 0.95, gone));
            float far = dot(off, off), much = (1.0 - smoothstep(0.0, 1.0, far)) * (0.62 + 0.38 * sin(turn)) * exp((lies > 0.5 ? -0.017 : -0.026) * max(down, 0.0)) * smoothstep(-20.0, -4.0, down);
            sum += vec4(LampColour[i].rgb / LampColour[i].r + vec3(0.0, 0.10, 0.08) * (1.0 - far), 1.0) * (0.75 * much * burns * min(LampColour[i].r / burns, 1.0) * (lies > 0.5 ? smoothstep(0.05, 0.5, hollow) : min(body, depth * 2.0)));
        }
    }
    return sum;
}
// The windows of a room in it, where still water would show them. As the net on the bed the waves break them.
uniform vec3 SeenFoot, SeenTop;  // what one sees through them, at their foot and at their top (Look::put_sunlight)
vec3 glazed(vec2 at) {
    vec3 all = stained(at);
    return all * (1.0 - 0.6 * smoothstep(1.02, 1.12, all.b));
}
// A window of small panes in two colours would lie in it as a ribbon, because nothing else of that wall is seen there. So it is one soft gleam, which the ripples make thinner in
// some places and push a little aside.
float gleam_in(vec2 place, vec2 at) {
    vec4 ripples = noise(at / vec2(210.0, 62.0) + Wet.z * vec2(0.00016, -0.00012));
    return past_edge(cut_of(vec2(place.x + (ripples.g - 0.5) * 16.0, place.y)), 5.0) * mix(0.3, 1.0, smoothstep(0.30, 0.65, ripples.r));
}
vec3 panes_in(vec3 at, vec2 slope) {
    vec3 all = vec3(0.0);
    float up = EyeAt.z - at.z;
    slope *= 1.0 + 1.5 * lies;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 window = PaneAt[i].xy - SunFall.xy * PaneAt[i].z, eye = EyeAt.xy - window, along = normalize(eye);
        float high = PaneAt[i].z - at.z, sum = high + up;
        vec2 way = at.xy - window - eye * (high / sum);
        float down = dot(way, along) * sum * sum / (length(eye) * up), aside = dot(way, vec2(along.y, -along.x)) * sum / up;
        vec2 place = vec2(aside + slope.x * 12.0, (slope.y * 20.0 - down) * 0.62);
        vec3 seen = mix(SeenTop, SeenFoot, clamp(0.5 + 0.5 * place.y / Pane.z, 0.0, 1.0));
        asked = float(i);
        all += seen * (Others.a > 0.0 ? mix(vec3(1.0), Others.rgb, Others.a) * (0.5 * gleam_in(place, at.xy)) : glazed(place) * passes(place, 0.7 + 0.9 * lies));
    }
    return all;
}
// A ring is light on the side that shows the sky or a lamp, and dark on the other.
vec3 with_rings(vec3 lit, float water) {
    float turns = -dot(ringed, vec2(0.45, 0.90)) * water;
    return lit * (1.0 + 2.2 * min(turns, 0.0)) + (0.10 + 0.90 * Web.rgb) * min(dull, 1.2) * (1.8 * max(turns, 0.0));
}
// `sun` is what of the main light falls here, and `seen` how much one sees of a place in the dark. What shines by itself in the mirror is added to `shines`.
vec3 on_water(vec3 lit, float water, float seen, vec3 sun, inout vec3 shines) {
    float time = Wet.z;
    vec2 on = gl_FragCoord.xy * Screen.xy;
    vec4 mirrored = mirror_at(on + lean * vec2(0.014, 0.022));
    if (Roof.x < 0.0) {
        // From above one looks into it. Only a little of the sky lies on it, in wide soft patches, and more where a wave leans away.
        float wide = smoothstep(0.30, 0.70, noise((world.xy + lean * 30.0) / vec2(420.0, 300.0) + vec2(time * 0.0002 + 0.37, 0.21)).g);
        lit += mix(Ambient * 0.70, Ambient * 0.35 + Key * 0.26, wide) * ((0.04 + 0.09 * wide) * clamp(1.0 + 5.0 * fold, 0.1, 2.6) * seen * water);
        float own = shines_there(mirrored);
        shines += min(mirrored.rgb * (0.40 * water * own), 0.6);  // The sparks themselves are brighter.
        // In the evening all that stands beside it is as dark in it as it is there.
        lit = lit * (1.0 - 0.40 * mirrored.a * water) + mirrored.rgb * min(Ambient + Key, 1.0) * (0.40 * water * (1.0 - own));
        lit += sky_on_water(lean, fold, time) * (water * (1.0 - 0.9 * mirrored.a) * (1.0 - foam));
        lit = mix(lit, vec3(0.86, 0.90, 0.88) * min(dull, 1.1), foam * water);
        return with_rings(lit, water) + glints(sun, time) * water;
    }
    // Under a lamp the net does not get as light as who stands in it.
    lit /= 1.0 + 0.9 * max(dot(lit, vec3(0.30, 0.59, 0.11)) - 0.62, 0.0) * water * body;
    // In a room it mirrors the walls behind it, and what is bright there most of all. What lies free is calmer than what somebody has built, so it shows more. Where no
    // wall is there, a room has only the dark above it: a light patch on the water would be of nothing, and look like mist.
    vec4 walls = vec4(0.0);
    float much = 0.14, above = 0.14, apart = 0.018;
    if (lies > 0.5) {
        much = Ground.a < 0.0 ? 0.30 : 0.42;
        above = 0.13 * Wet.w;
        apart = 0.006;
    }
    for (float i = 1.0; i < 5.0; i += 1.0) {
        if (i + lies > 4.5) break;
        vec4 part = walls_at(on + vec2(lean.x * 0.020, apart * (i - 1.0) + lean.y * 0.020 * i)) * (0.36 - 0.05 * i);
        walls += vec4(part.rgb * (1.0 + 1.5 * smoothstep(0.16, 0.30, max(part.r, max(part.g, part.b)))), part.a);
    }
    much = clamp(much + 1.6 * fold, 0.02, 0.50 + 0.10 * lies) * water;
    vec3 sky = Ambient * (above * seen * (1.0 - min(walls.a, 1.0))) + walls.rgb;
    sky = sky * (1.0 - mirrored.a) + mirrored.rgb;
    lit = lit * (1.0 - (0.35 * much + 0.40 * much * mirrored.a) * seen) + sky * much;
    vec4 fires = flames_in(world) * (water * seen);
    lit = lit * max(1.0 - fires.a * vec3(0.6, 0.9, 1.5), 0.0) + fires.rgb;
    if (Pane.w > 0.0 && Pane.x == CLEFT_STYLE) {
        float down = smoothstep(0.0, 0.105, sunny.g);
        vec4 stone = pattern_at((world.xy + bent) / vec2(64.0, 52.0), 4.0);
        float bed = 0.10 + 0.84 * smoothstep(0.24, 0.74, stone.r) + 0.26 * stone.g;
        lit += (lit * bed + vec3(0.11, 0.15, 0.16)) * (0.17 * down * water * seen);
        // Where the cold shaft touches the pool, the moving crests catch the light before it reaches the bed.
        float flecks = smoothstep(0.04, 0.45, lines + fold * 1.8) * smoothstep(0.12, 0.82, stone.g + lean.x);
        lit += vec3(0.54, 0.68, 0.80) * (down * flecks * water * seen);
    } else if (Pane.w > 0.0) lit += (panes_in(world, lean) * mix(0.30, 0.36, lies) + sunny * vec3(0.32, 0.24, 0.13)) * (max(0.85 + 0.6 * lines, 0.15) * water * seen);
    // A thin light line where its surface bends up to the ground
    return with_rings(lit, water) + mix(vec3(0.20, 0.27, 0.31), 0.32 * Web.rgb, 0.6 * lies) * min(dull, 1.2) * (rim * water * seen);
}
)";

}  // namespace beyond
