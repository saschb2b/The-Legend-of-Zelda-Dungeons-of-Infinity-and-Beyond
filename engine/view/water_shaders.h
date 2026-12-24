// The shaders of water: how far from its shore a place is, the surface with the bed below it, and what falls over a wall. water.h says
// what each water of the game is like.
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
    return vec2(sin(ripple) + 0.5 * sin(on.x * 0.19 + floor(ripple / 6.2832) * 2.39 + flow.y * 6.0 + time * 0.009), cos(ripple));
}
)";

// The surface of water, which water.h knows the shape of. Below it one sees the bed, bent by the waves: the floor of the game or stones
// and plants. It lies lower than the floor, so below the shore in the north one sees the bank. The smallest quality has only the colour of
// the stones, one line of foam, and no waves.
constexpr const char* kPour = R"(
vec2 lean = vec2(0.0);      // of the surface
float surface = 0.0;        // how much of it is there. The bank is none of it
float glint = 0.0;          // what is white on it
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
    glint = smoothstep(1.23, 1.43, small.x + 2.6 * (broad - 0.63)) * near * surface * min(Stream.z * 1.2, 1.0);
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

// A stream that runs over the edge of a wall and falls in strands, faster and faster, with gaps between them further down. The foam around
// its foot, some of which the water takes along, and the mist over that.
constexpr const char* kFallVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Size;      // width, length, time, and whether the room is lit
varying vec2 on;        // from its left edge and from that of the wall. Of foam and mist from the middle of the foot
varying vec4 made;      // where it is on the floor, whether it is foam (1), mist (0.75) or nothing yet (0.5), and how high it is over its foot
varying vec3 light;
varying vec2 turned;    // to the side and down
varying vec3 seen;      // how much of it the game shows in a dark room
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    seen = shown_there(in_Position.xy, vec3(0.0, 0.0, 1.0));
    on = in_TextureCoord;
    made = vec4(in_Position.xy, in_Colour.a, Size.y - in_TextureCoord.y);
    turned = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    vec3 sum = dull_light(in_Position, normalize(vec3(turned, 0.45)), 1.0, 0.85, 0.5);
    sum = (mix(sum, vec3(dot(sum, vec3(0.33))), 0.4) * 0.92 + 0.18 * dot(Ambient, vec3(0.33))) * mix(0.50, 1.0, Size.w);
    light = limited(sum);
}
)";
constexpr const char* kFallFragment = R"(
varying vec2 on;
varying vec4 made;
varying vec3 light;
varying vec2 turned;
varying vec3 seen;
uniform vec4 Size;
uniform vec4 Deep;           // and whether it hides something
uniform vec4 Shallow;
uniform vec4 Web;            // and how white its foam is. Where it is green it stays so in the light of a lamp
uniform sampler2D Water;
uniform vec4 OnWater;
#ifdef SMALL
float wavy(vec2 at) { return 0.5 + 0.18 * sin(at.x * 21.0 + 2.0 * sin(at.y * 9.0)) + 0.14 * sin(at.x * 47.0 + at.y * 13.0); }
vec4 noise(vec2 at) { return vec4(wavy(at), wavy(at * 1.7 + 0.3), 0.5, 0.5); }
#else
uniform sampler2D Noise;
vec4 noise(vec2 at) { return texture2D(Noise, at); }
#endif
vec4 rising_mist(float time, vec3 white) {
    // It is thickest where it begins, goes up slowly, and is gone before it reaches the edge of the wall.
    float aside = on.x / (Size.x * 0.5 + 20.0), high = on.y / 44.0;
    float cloud = noise(vec2(made.x / 120.0 + sin(time * 0.004) * 0.02, on.y / 90.0 - time * 0.0011)).r;
    float much = exp(aside * aside * -3.0) * (1.0 - smoothstep(0.35, 1.0, abs(aside))) * smoothstep(0.0, 0.25, high);
    return vec4(white * 0.95, much * (1.0 - smoothstep(0.20, 0.95, high + (0.5 - cloud) * 0.7)) * (1.0 - smoothstep(0.65, 1.0, high)) * (0.50 + 0.60 * cloud));
}
// It boils where the water dives in, and further on lie soft pieces of its foam. The light comes from the upper left and makes them round.
vec4 boiling_foam(float time, vec3 white) {
    vec4 shore = texture2D(Water, OnWater.xy + made.xy * OnWater.zw);
    float aside = max(abs(on.x) - Size.x * 0.5 + 4.0, 0.0), far = length(vec2(aside, on.y * (on.y < 0.0 ? 1.7 : 1.0)));
    float boil = 1.0 - smoothstep(2.0, 16.0, far), trail = smoothstep(Size.x * 0.5 + 3.0, Size.x * 0.5 - 9.0, abs(on.x)) * smoothstep(0.0, 9.0, on.y);
    trail *= 1.0 - smoothstep(14.0, 60.0, on.y);
    vec2 one = made.xy / 64.0 + vec2(sin(time * 0.013) * 0.02, time * -0.0021), two = made.xy / 37.0 + vec2(time * 0.0009, time * -0.0046);
    float slow = noise(one).r, fast = noise(two).g, lit = (slow - noise(one - vec2(0.035)).r) * 2.4;
    float foam = slow * 0.55 + fast * 0.55 + boil * 0.62 + trail * 0.16 - 0.80;
    return vec4(mix(mix(Shallow.rgb, Web.rgb, 0.45), white, clamp(0.25 + foam * 1.0 + lit, 0.0, 1.0)), 0.88 * smoothstep(0.0, 0.42, foam) * smoothstep(0.35, 0.65, shore.r));
}
void main() {
    float time = Size.z;
    vec3 white = mix(Web.rgb, vec3(0.95, 1.0, 1.0), Web.a);
    // In the mines light comes down with the water: it is the brightest thing of its room at the top, and gets darker on its way.
    float green = step(Web.a, 0.5), from_above = green * (0.22 + 1.05 * (1.0 - smoothstep(-8.0, Size.y * 1.05, on.y)));
    vec4 made_of;
    if (made.z > 0.6) {
        made_of = made.z < 0.9 ? rising_mist(time, white) : boiling_foam(time, white);
        from_above = 0.22 * green;
    } else {
        float fallen = max(on.y, 0.0), way = min(on.y, 0.0) + 16.0 * (sqrt(1.0 + fallen / 8.0) - 1.0) - time * 0.55;
        float falls = smoothstep(-2.0, 5.0, on.y), far = smoothstep(0.0, 55.0, fallen), foot = made.w;
        // Thin strands beside wide ones, each of them round. The light comes from the upper left.
        vec4 wide = noise(vec2(made.x / 97.0, way / 260.0));
        vec2 at = vec2(made.x / 41.0 + wide.g * 0.25, way / 190.0);
        vec4 thin = noise(at);
        float streak = wide.r * 0.40 + thin.g * 0.60, bulge = clamp((thin.g - noise(at + vec2(0.035, 0.0)).g) * -5.0, -0.3, 0.3) * falls - turned.x * 0.12;
        // Up there one looks through it like through glass. On its way more and more of it is torn to white water.
        vec3 glass = mix(Deep.rgb * 1.25, mix(Shallow.rgb, vec3(dot(Shallow.rgb, vec3(0.33))), 0.35 - 0.35 * green), smoothstep(0.25, 0.75, streak)) * (1.0 + 0.9 * bulge);
        // The game draws that of the mines as four strands beside each other, in waves that hang down between them.
        float strand = abs(fract(made.x / 16.0 + 0.06 * sin(way * 0.12)) * 2.0 - 1.0), wave = fract(way / 7.5 + 0.38 * strand * strand);
        glass = mix(glass, Web.rgb, green * falls * (0.30 * smoothstep(0.30, 0.85, wave) * (1.0 - smoothstep(0.82, 1.0, wave))));
        glass *= 1.0 - 0.34 * green * falls * smoothstep(0.80, 1.0, strand);
        float torn = smoothstep(0.62 - 0.27 * far, 0.92 - 0.22 * far, streak + 0.3 * bulge) * falls;
        torn = max(torn, 0.35 * exp((on.y - 1.0) * (on.y - 1.0) * -0.10) * smoothstep(0.35, 0.70, thin.r));
        vec3 colour = mix(glass, white * (0.92 + 0.6 * bulge), torn * 0.88);
        float side = min(on.x, Size.x - on.x) + (thin.g - 0.5) * (7.0 - 5.0 * Deep.a) * falls;
        // Thin places far down let the rock through, but nothing that lies behind the water. Its end is lost in the mist.
        float much = smoothstep(0.0, 2.0, side) * smoothstep(0.0, 7.0, foot) * (1.0 - made.z * 2.0);
        much *= 1.0 - (0.65 - 0.53 * green) * (1.0 - Deep.a) * (1.0 - smoothstep(0.30, 0.46, streak)) * smoothstep(4.0, 26.0, fallen);
        // The brook above it has a bank: wet earth, shallow water, and strokes of light like those of a river.
        float brook = 1.0 - smoothstep(-7.0, -1.0, on.y), bank = min(on.x, Size.x - on.x) - 1.0 - 5.0 * noise(vec2(on.x > Size.x * 0.5 ? 0.7 : 0.2, on.y / 90.0)).r;
        vec3 calm = mix(Shallow.rgb * 0.95, Deep.rgb * 1.1, smoothstep(0.0, 9.0, bank)) * (0.86 + 0.30 * wide.g);
        calm = mix(calm, white, 0.65 * smoothstep(1.16, 1.40, strokes(made.xy - vec2(0.0, time * 0.25), wide.rg - 0.5, time).x + 2.2 * (thin.r - 0.62)) * smoothstep(2.0, 6.0, bank));
        calm = mix(vec3(0.25, 0.20, 0.12), calm, smoothstep(-0.4, 0.8, bank));
        made_of = vec4(mix(colour, calm, brook), mix(much, smoothstep(-2.6, -1.6, bank) * (1.0 - made.z * 2.0), brook));
    }
    // That of the mines brings its own light into the dark, all others are as dark there as the water below them.
    vec3 grey = vec3(dot(light, vec3(0.30, 0.59, 0.11)));
    gl_FragColor = shown(shoulder(made_of.rgb * (mix(light, grey, 0.7 * green) + from_above) * mix(seen, vec3(1.0), green)), made_of.a);
}
)";

}  // namespace beyond
