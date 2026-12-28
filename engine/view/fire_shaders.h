// What burns looks alike everywhere: candles, lamps, bowls, hearths, torches in the storm, whoever is on fire (docs/VIEW.md, *Fire*).
//
// All of them are made of the same three things. `flame` says how far inside of a flame a place is, `painted` which of its four tones that has, and
// `coals` is what it stands on. flames.h has the numbers of each kind.
#pragma once

namespace beyond {

// The tones of a fire, from its edge, at a heat of nothing, to its heart at 1: deep orange red, orange, amber, pale gold and nearly white, with soft
// borders, as if somebody had painted it with a broad brush. The heart is the brightest thing in most rooms (brighter.h).
constexpr const char* kBurning = R"(
vec3 burning(float heat, vec3 colour) {
    vec3 fire = mix(colour * vec3(0.71, 0.25, 0.22), colour * vec3(1.0, 0.65, 0.41), smoothstep(0.03, 0.13, heat));
    fire = mix(fire, colour * vec3(1.0, 0.97, 0.88), smoothstep(0.16, 0.30, heat));
    vec3 gold = mix(min(colour * vec3(1.0, 1.36, 1.52), vec3(1.0)), vec3(1.0), 0.14);
    fire = mix(fire, gold, smoothstep(0.24, 0.36, heat));
    return brighter(mix(fire, mix(gold, vec3(1.0), 0.74), smoothstep(0.54, 0.66, heat)), 1.62, smoothstep(0.40, 0.85, heat));
}
)";

// A flame that rises. It stands on its foot, which is 0, and is about 1 high.
//
// What burns streams up through it, faster and faster (`risen`), so whatever it is made of there grows longer on its way. It is a noise with two sizes.
// The large one carries the flame aside, more the higher it is. The small one eats its edge from above, until pieces of it part, shrink and are gone.
// So nothing in it swings, and nothing comes back.
//
// `shape`: half as wide as it is at its broadest place, how fine the noise is, how much it tears, and how far apart its tongues are, if it has several.
// `bent`: how far the two sizes carry it aside, and how far its tip leans to the right.
// `flow`: where in the noise the two sizes are now, each from 0 to 1.
// Gives how far inside of it a place is, 0 at its edge and 1 in the middle of its foot, the same without what tears it, for its heart, and what is a
// little cooler inside of it, in strokes that rise as well.
constexpr const char* kRisingFlame = R"(
uniform sampler2D Noise;
float risen(float up) { return log(1.0 + 2.4 * up); }
vec3 flame(vec2 at, vec4 shape, vec3 bent, vec4 flow) {
    float up = max(at.y, 0.0), way = risen(up);
    vec4 large = texture2D(Noise, vec2(at.x * 0.13 * shape.y, way * 0.15) + flow.xy);
#ifdef SMALL
    vec4 small = large.brga;
#else
    vec4 small = texture2D(Noise, vec2(at.x * 0.34 * shape.y, way * 0.30) + flow.zw);
#endif
    float aside = up * ((large.r - 0.5) * bent.x + (small.r - 0.5) * bent.y + bent.z * sqrt(up));
    float foot = clamp((at.y + 0.10) / 0.26, 0.0, 1.0), above = max(up - 0.75, 0.0);
    float calm = sqrt(foot * (2.0 - foot)) * (1.0 - 1.02 * smoothstep(0.02, 1.25, up)) - above * (0.30 + 0.40 * above) - abs(at.x - aside) / shape.x;
    float licks = shape.z * smoothstep(0.05, 0.85, up) * (small.g - 0.52) + shape.w * smoothstep(0.10, 0.60, up) * (large.g - 0.55);
    return vec3(calm + licks, calm + 0.35 * licks, smoothstep(0.08, 0.50, up) * smoothstep(0.40, 0.72, small.r));
}
// How hot it is there, for the tones: what has parted from it is cooler, and its heart is at its foot. Where a flame is only a few pixels wide more of it is gold, or it
// would be lost before a yellow wall.
float heat_in(vec3 inside, float up) {
    float cooler = 0.16 * smoothstep(0.35, 1.10, up);
#ifdef SMALL
    float body = min(1.3 * inside.x - cooler, 0.42 - 0.14 * inside.z);
#else
    float body = min(inside.x - cooler, 0.40 - 0.20 * inside.z);
#endif
    return body + max(min(inside.x, inside.y) - 0.38 - 0.55 * up - 0.10 * inside.z, 0.0);
}
float there_in(vec3 inside) { return smoothstep(0.0, 0.07, inside.x); }
// Both for a place from the foot of a flame: how hot it is, and how much of it is there. Where several run into each other, the larger numbers are those of all.
vec2 fire_at(vec2 at, vec4 shape, vec3 bent, vec4 flow) {
    vec3 inside = flame(at, shape, bent, flow);
    float there = there_in(inside) * step(-0.11, at.y);
    return vec2(heat_in(inside, max(at.y, 0.0)) * there, there);
}
)";

// What a fire stands on, at a place in pixels of the game: lumps that glow, with dark crusts and bright joints between them. The heat wanders through them, and is
// `near` 1 where the flame stands and 0 at the edge.
constexpr const char* kCoals = R"(
float wandering(vec2 at, float time) { return texture2D(Noise, at * 0.0065 + time * vec2(0.00050, -0.00070)).r - 0.5; }
vec3 coals(vec2 at, float near, float time) {
    float lumps = texture2D(Noise, at * vec2(0.026, 0.034)).b;
#ifdef SMALL
    float wanders = lumps - 0.5;
#else
    float wanders = wandering(at, time);
#endif
    float heat = 0.16 + 0.62 * near + 0.8 * wanders + 0.42 * smoothstep(0.42, 0.90, lumps);
    vec3 coal = mix(vec3(0.17, 0.055, 0.035), vec3(0.66, 0.15, 0.03), smoothstep(0.10, 0.36, heat));
    coal = mix(coal, vec3(1.0, 0.44, 0.08), smoothstep(0.38, 0.66, heat));
    return brighter(mix(coal, vec3(1.0, 0.72, 0.26), smoothstep(0.72, 0.98, heat)), 1.3, smoothstep(0.60, 1.0, heat));
}
)";

// How bright a fire is that is only a point: lamps and windows far away. It breathes, and now and then it ducks. For the corners of a picture.
constexpr const char* kFarFire = R"(
float far_fire(float own, float time) {
    float ducks = sin(time * 0.0113 + own * 2.3) * sin(time * 0.0071 + own * 1.1);
    return 1.0 + 0.045 * sin(time * 0.131 + own) + 0.035 * sin(time * 0.083 + own * 1.7) - 0.14 * smoothstep(0.80, 0.98, ducks);
}
)";

// An upright flame on its coals (flame_drawing.h).
constexpr const char* kFlameFragment = R"(
varying vec2 place;
uniform vec4 Quad;      // its left and its upper edge from the foot of the flame, and its size, in pixels
uniform vec4 How;       // how high the flame is, how much of what it stands on burns, how bright it is, and the time
uniform vec4 Shape, Flow;
uniform vec3 Bent;
uniform vec4 Bed;       // half the size of what it stands on, how square that is, and how far over the foot of the flame it lies
uniform vec4 Level;     // what a pixel to the right and one up are on that
uniform vec4 Lumps;     // where in the noise its coals are, and how much of the flame is there
uniform float Gone;     // and how much of all that has dissolved (Thinning)
void main() {
    vec2 at = vec2(Quad.x + place.x * Quad.z, Quad.y - place.y * Quad.w);
    vec4 made = vec4(0.0);
    if (Bed.x > 0.0) {
        vec2 there = at.x * Level.xy + (at.y - Bed.w) * Level.zw, part = there / Bed.xy;
        part *= part;
        float far = sqrt(mix(part.x + part.y, sqrt(part.x * part.x + part.y * part.y), Bed.z));
        // Coals that go out get red and then dark, from their edge to the middle.
        float near = (1.0 - far) * (0.4 + 0.6 * How.y) - 0.7 * (1.0 - How.y);
        made = vec4(coals(there + Lumps.xy, near, How.w) * (0.5 + 0.5 * How.y), 1.0) * ((1.0 - smoothstep(0.90, 1.0, far)) * min(How.y * 3.0, 1.0));
    }
    vec2 fire = fire_at(at / How.x, Shape, Bent, Flow) * Lumps.z;
    gl_FragColor = vec4(mix(made.rgb, burning(fire.x, vec3(1.0, 0.55, 0.14)), fire.y), made.a + (1.0 - made.a) * fire.y) * vec4(vec3(How.z), 1.0) * (1.0 - Gone);
}
)";

}  // namespace beyond
