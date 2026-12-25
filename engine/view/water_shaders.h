// The shaders of water: how far from its shore a place is, and the surface with the bed below it. water.h says what each water of the game is
// like, and fall_shaders.h has what falls over a wall.
#pragma once

namespace beyond {

// How far from the shore water is: red has its shape, green the same with soft edges, blue how many of eight rows it is below the bank in
// the north, and alpha the shape with very soft ones. The soft ones come from small pictures, which are drawn across and then down.
constexpr const char* kShoreFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Soft;
uniform sampler2D Wide;
uniform vec2 Step;
float shape(vec2 at) { return smoothstep(0.4, 0.6, texture2D(gm_BaseTexture, at).a); }
void main() {
    float soft = texture2D(Soft, place).a, below = 1.0;
    // Further from the shore there is no bank.
    if (soft > 0.01 && soft < 0.99) {
        for (int i = 7; i > 0; i--) {
            if (shape(place - Step * float(i)) < 0.5) below = (float(i) - 0.5) / 8.0;
        }
    }
    gl_FragColor = vec4(shape(place), soft, below, texture2D(Wide, place).a);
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

// What the relief has to know of a liquid.
constexpr const char* kWater = R"(
uniform sampler2D Water;
uniform vec4 OnWater;       // as OnFloor
uniform vec4 Wet;           // how bright the floor beside a liquid is where the room is dark. 0 if there is none. Polish of the floor, time, and
                            // whether the room is lit
uniform vec4 Deep;          // its colours. How much it shines by itself,
uniform vec4 Shallow;       // how clear it is,
uniform vec4 Web;           // and how much light there is on its bed. 1 more if that is a net without gaps
uniform vec4 Stream;        // so far it runs in a step to the east and to the south, how rough it is, and how much foam it has
uniform vec4 Bed;           // whether stones and plants lie on it, whether its edge is of hewn stone, and how soon one loses sight of it
uniform float Lava;         // so far beside that of this floor the shape of the lava below it lies on the canvas. 0 if there is none
// The rock around it is red for two tiles, as the game has painted it, and less so further up. The softest edge of its shape says how near it is.
vec3 from_lava(vec3 at) {
    if (Lava <= 0.0) return vec3(0.0);
    float near = texture2D(Water, OnWater.xy + vec2(Lava, 0.0) + at.xy * OnWater.zw).a;
    return vec3(2.8, 0.26, 0.09) * (smoothstep(0.0, 0.42, near) * clamp(0.72 - at.z / 64.0, 0.3, 1.0));
}
)";

// Small waves lie across the picture. A light that they mirror falls apart into short strokes, one below the other. Gives how much of one
// is there, and how the wave leans.
constexpr const char* kStrokes = R"(
vec2 strokes(vec2 on, vec2 flow, float time) {
    float ripple = on.y * 1.30 + on.x * 0.06 + flow.x * 9.0 + sin(on.x * 0.11 + time * 0.017) * 0.8;
    return vec2(sin(ripple) + 0.5 * sin(on.x * 0.31 + floor(ripple / 6.2832) * 2.39 + flow.y * 6.0 + time * 0.009), cos(ripple));
}
)";

// The surface of water, which water.h knows the shape of. Below it one sees the bed, bent by the waves: the floor of the game or stones
// and plants. It lies lower than the floor, so below the shore in the north one sees the bank. The smallest quality has only the colour of
// the stones, one line of foam, and no waves.
constexpr const char* kPour = R"(
vec2 lean = vec2(0.0);      // of the surface
float surface = 0.0;        // how much of it is there. The bank is none of it
float glint = 0.0;          // how much of the light on its waves
vec2 waves(vec2 on, float time) {
    return vec2(cos(on.x * 0.23 + on.y * 0.11 + time * 0.045) + 0.7 * cos(on.x * -0.41 + on.y * 0.37 + time * 0.061),
                cos(on.x * -0.13 + on.y * 0.31 + time * 0.052) + 0.7 * cos(on.x * 0.33 + on.y * 0.53 - time * 0.038));
}
vec3 pour(vec4 shore, vec3 below) {
    float time = Wet.z, down = shore.b * 8.0, bank = 1.0 - smoothstep(4.6, 5.4, down);
    float near = smoothstep(0.50, 0.94, shore.g), deep = near * (0.22 + 0.78 * smoothstep(0.58, 0.99, shore.a));
    // Two layers of cells move over each other. Where both have an edge there is light.
    vec2 on = world.xy - Stream.xy * time;
    vec4 one = noise(on / 104.0 + vec2(time * 0.0009, time * -0.0005));
    vec2 flow = one.rg - 0.5;
    vec4 two = noise((on - Stream.xy * (time * 0.3) + flow * 15.0) / 122.0 - vec2(time * 0.0006, time * -0.0004));
    float net = min(one.b, two.b), broad = two.r;
    vec2 small = strokes(on, flow, time);
    lean = (waves(on, time) * 0.09 + flow * 0.35 + vec2(0.0, small.y * 0.14)) * Stream.z;
    surface = 1.0 - bank;
    vec2 bent = lean * (3.0 + 7.0 * deep);
#ifdef FULL
    below = flat_at(at.xy + mix(bent, vec2(0.0, -down - 0.6), bank)).rgb;
#endif
    vec3 wall = below * mix(vec3(0.92), Shallow.rgb * 0.75, down / 6.0) * (1.0 + 0.7 * (1.0 - smoothstep(0.3, 1.1, down)));
#ifdef SMALL
    vec4 stone = vec4(0.5);
#else
    vec4 stone = pattern_at((world.xy + bent) / 72.0, 2.0);
#endif
    vec3 pebble = mix(vec3(0.40, 0.36, 0.30), vec3(0.74, 0.74, 0.68), stone.a) * ((0.22 + 0.90 * stone.b) * (1.0 - dot(stone.rg - 0.5, vec2(0.8, 1.1))));
    below = mix(below, pebble, Bed.x);
    float weed = smoothstep(0.54, 0.64, two.g + stone.b * 0.12 - 0.04) * Bed.y;
    below = mix(below, vec3(0.07, 0.24, 0.13) * (0.5 + 1.0 * stone.b), weed);
    float clear = Shallow.a * (1.0 - mix(0.62, 0.90, Bed.w) * deep) * (0.35 + 0.65 * Wet.w);
    vec3 sea = mix(mix(Shallow.rgb, Deep.rgb, deep), below * mix(vec3(1.0), Shallow.rgb * 1.6, 0.35 + 0.65 * near), clear);
    float whole = step(1.0, Web.a), web = mix(smoothstep(0.26, 0.74, net), smoothstep(0.68, 0.94, two.b) * (0.60 + 0.60 * one.b), whole);
    sea = mix(sea, Web.rgb, min(web * (Web.a - whole) * (0.45 + 0.75 * smoothstep(0.30, 0.65, broad)) * (1.0 - mix(0.45, 0.88, Bed.w) * deep), 1.0));
    // The bank keeps some light away. Before it lies a thin broken line of foam, and further out a softer one that comes and goes.
    sea *= 0.66 + 0.34 * smoothstep(0.48, 0.66, shore.g);
    float lap = shore.g + (flow.x + flow.y) * 0.12, part = smoothstep(0.40, 0.60, broad);
    float foam = smoothstep(0.49, 0.53, lap) * (1.0 - smoothstep(0.55, 0.61, lap)) * (0.30 + 0.70 * part);
#ifndef SMALL
    float wander = 0.72 + 0.07 * sin(time * 0.021 + broad * 20.0);
    foam = max(foam, (1.0 - smoothstep(0.010, 0.035, abs(lap - wander))) * part * 0.45);
#endif
    foam = max(foam, smoothstep(5.0, 5.5, down) * (1.0 - smoothstep(5.8, 6.6, down)) * (0.40 + 0.45 * part)) * Stream.w;
    sea = mix(sea, vec3(0.90, 0.98, 1.0), foam);
    glint = smoothstep(1.32, 1.52, small.x + 2.6 * (min(broad, 0.74) - 0.67)) * near * surface * min(Stream.z * 1.2, 1.0);
    return mix(sea, wall, bank);
}
// How much of it one sees in a dark room: as much as of the floor around that place. A single pixel would show its drawing on the water.
float seen_there() {
    vec3 near = flat_at(at.xy + vec2(5.0, 2.0)).rgb + flat_at(at.xy - vec2(5.0, 2.0)).rgb + flat_at(at.xy + vec2(-2.0, 5.0)).rgb + flat_at(at.xy + vec2(2.0, -5.0)).rgb;
    return mix(min(max(near.r, max(near.g, near.b)) * Wet.x, 1.1), 1.0, Wet.w);
}
// The ground beside water is damp. That of a basin is a row of hewn stones, with a gap after every second tile. Gives how much light of its
// own the water throws there.
float lay_edge(vec4 shore, float level, inout vec3 colour, inout float gloss) {
    float beside = level * smoothstep(0.20, 0.50, shore.g) * (1.0 - Bed.z), curb = level * smoothstep(0.17, 0.21, shore.g) * Bed.z;
    colour *= 1.0 - 0.34 * beside;
    gloss += 0.20 * beside + 0.15 * curb;
    vec2 gap = abs(fract(world.xy / 16.0) - 0.5) * 16.0;
    float worn = 1.34 - 0.55 * (1.0 - smoothstep(0.18, 0.27, shore.g)) - 0.42 * smoothstep(0.38, 0.47, shore.g);
    worn *= 1.0 - 0.40 * (1.0 - smoothstep(0.3, 0.9, min(gap.x, gap.y)));
    colour = mix(colour, mix(colour, vec3(dot(colour, vec3(0.33))), 0.45) * worn, curb);
    return level * smoothstep(0.0, 0.5, shore.a) * smoothstep(0.15, 0.30, Deep.a);
}
)";

}  // namespace beyond
