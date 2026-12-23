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
uniform vec4 Web;           // and how much light there is on its bed
uniform vec4 Stream;        // so far it runs in a step to the east and to the south, how rough it is, and how much foam it has
uniform vec4 Bed;           // whether stones and plants lie on it, and whether its edge is of hewn stone
)";

// The surface of water, which water.h knows the shape of. Below it one sees the bed, bent by the waves: the floor of the game or stones
// and plants. It lies lower than the floor, so below the shore in the north one sees the bank.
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
    lean = (waves(on, time) * 0.09 + flow * 0.35) * Stream.z;
    surface = 1.0 - bank;
    vec2 bent = lean * (3.0 + 7.0 * deep);
#ifdef FULL
    below = flat_at(at.xy + mix(bent, vec2(0.0, -down - 0.6), bank)).rgb;
#endif
    vec3 wall = below * mix(vec3(0.92), Shallow.rgb * 0.75, down / 6.0) * (1.0 + 0.7 * (1.0 - smoothstep(0.3, 1.1, down)));
    vec4 stone = pattern_at((world.xy + bent) / 72.0, 2.0);
    vec3 pebble = mix(vec3(0.40, 0.36, 0.30), vec3(0.74, 0.74, 0.68), stone.a) * ((0.22 + 0.90 * stone.b) * (1.0 - dot(stone.rg - 0.5, vec2(0.8, 1.1))));
    below = mix(below, pebble, Bed.x);
    float weed = smoothstep(0.54, 0.64, two.g + stone.b * 0.12 - 0.04) * Bed.y;
    below = mix(below, vec3(0.07, 0.24, 0.13) * (0.5 + 1.0 * stone.b), weed);
    float clear = Shallow.a * (1.0 - 0.62 * deep) * (0.35 + 0.65 * Wet.w);
    vec3 sea = mix(mix(Shallow.rgb, Deep.rgb, deep), below * mix(vec3(1.0), Shallow.rgb * 1.6, 0.35 + 0.65 * near), clear);
    float web = smoothstep(0.26, 0.74, net);
    sea = mix(sea, Web.rgb, web * Web.a * (0.45 + 0.75 * smoothstep(0.30, 0.65, broad)) * (1.0 - 0.45 * deep));
    // The bank keeps some light away. Before it lies a thin broken line of foam, and further out a softer one that comes and goes.
    sea *= 0.66 + 0.34 * smoothstep(0.48, 0.66, shore.g);
    float lap = shore.g + (flow.x + flow.y) * 0.12, wander = 0.72 + 0.07 * sin(time * 0.021 + broad * 20.0), part = smoothstep(0.40, 0.60, broad);
    float foam = smoothstep(0.49, 0.53, lap) * (1.0 - smoothstep(0.55, 0.61, lap)) * (0.30 + 0.70 * part);
    foam = max(foam, (1.0 - smoothstep(0.010, 0.035, abs(lap - wander))) * part * 0.45);
    foam = max(foam, smoothstep(5.0, 5.5, down) * (1.0 - smoothstep(5.8, 6.6, down)) * (0.40 + 0.45 * part)) * Stream.w;
    sea = mix(sea, vec3(0.90, 0.98, 1.0), foam);
    glint = smoothstep(0.72, 0.84, net) * smoothstep(0.55, 0.70, broad) * near * surface * min(Stream.z * 1.2, 1.0);
    return mix(sea, wall, bank);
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

// A stream that runs over the edge of a wall and falls in strands, faster and faster, with gaps between them further down. And the foam
// around its foot, some of which the water takes along.
constexpr const char* kFallVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Size;      // width, length, time, and whether the room is lit
varying vec2 on;        // from its left edge and from that of the wall. Of the foam from the middle of the foot
varying vec4 made;      // where it is on the floor, whether it is foam (1) or nothing yet (0.5), and how high it is over its foot
varying vec3 light;
varying vec2 turned;    // to the side and down
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    on = in_TextureCoord;
    made = vec4(in_Position.xy, in_Colour.a, Size.y - in_TextureCoord.y);
    turned = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    vec3 sum = dull_light(in_Position, normalize(vec3(turned, 0.45)), 1.0, 0.85, 0.5);
    sum = (mix(sum, vec3(dot(sum, vec3(0.33))), 0.7) * 0.92 + 0.18 * dot(Ambient, vec3(0.33))) * mix(0.50, 1.0, Size.w);
    light = limited(sum);
}
)";
constexpr const char* kFallFragment = R"(
varying vec2 on;
varying vec4 made;
varying vec3 light;
varying vec2 turned;
uniform vec4 Size;
uniform vec4 Deep;
uniform vec4 Shallow;
uniform vec4 Web;
uniform sampler2D Water;
uniform vec4 OnWater;
#ifdef SMALL
float wavy(vec2 at) { return 0.5 + 0.18 * sin(at.x * 21.0 + 2.0 * sin(at.y * 9.0)) + 0.14 * sin(at.x * 47.0 + at.y * 13.0); }
vec4 noise(vec2 at) { return vec4(wavy(at), wavy(at * 1.7 + 0.3), 0.5 + 0.5 * sin(at.x * 50.0) * sin(at.y * 50.0), 0.5); }
#else
uniform sampler2D Noise;
vec4 noise(vec2 at) { return texture2D(Noise, at); }
#endif
void main() {
    float time = Size.z, much;
    vec3 colour, white = mix(Web.rgb, vec3(0.95, 1.0, 1.0), 0.70);
    if (made.z > 0.75) {
        // It boils where the water dives in, and further on it is torn to pieces.
        vec4 shore = texture2D(Water, OnWater.xy + made.xy * OnWater.zw);
        float aside = max(abs(on.x) - Size.x * 0.5 + 4.0, 0.0), far = length(vec2(aside, on.y * (on.y < 0.0 ? 1.7 : 1.0)));
        float boil = 1.0 - smoothstep(2.0, 13.0, far), trail = smoothstep(Size.x * 0.5 + 3.0, Size.x * 0.5 - 9.0, abs(on.x)) * smoothstep(0.0, 9.0, on.y);
        trail *= 1.0 - smoothstep(14.0, 66.0, on.y);
        // Two layers of puffs that rise and go. The light comes from the upper left and makes each of them round.
        vec2 one = made.xy / 58.0 + vec2(sin(time * 0.013) * 0.02, time * -0.0021), two = made.xy / 34.0 + vec2(time * 0.0009, time * -0.0046);
        float slow = 1.0 - noise(one).b, fast = 1.0 - noise(two).b;
        float lit = (slow - 1.0 + noise(one - vec2(0.030)).b) * 0.55 + (fast - 1.0 + noise(two - vec2(0.045)).b) * 0.45;
        float foam = slow * 0.36 + fast * 0.30 + boil * 0.72 + trail * 0.26 - 0.74;
        much = smoothstep(0.0, 0.06, foam) * smoothstep(0.35, 0.65, shore.r);
        colour = mix(mix(Shallow.rgb, Web.rgb, 0.55), white, clamp(0.30 + foam * 1.3 + lit * 1.5, 0.0, 1.0));
    } else {
        float fallen = max(on.y, 0.0), way = min(on.y, 0.0) + 16.0 * (sqrt(1.0 + fallen / 8.0) - 1.0) - time * 0.55;
        float falls = smoothstep(-2.0, 5.0, on.y), foot = made.w;
        vec4 wide = noise(vec2(made.x / 83.0, way / 210.0));
        // The picture's place in the room and the wide strands keep the thin ones from looking alike.
        vec2 at = vec2(made.x / 23.0 + wide.g * 0.20, way / 150.0 + floor(made.x / 23.0) * 0.37);
        vec4 thin = noise(at);
        float next = noise(at + vec2(0.04, 0.0)).g, streak = wide.r * 0.45 + thin.g * 0.55, rough = (thin.g - 0.5) * 2.0;
        // The light comes from the upper left, and every strand is round.
        float bright = 0.95 + clamp((thin.g - next) * -4.0, -0.26, 0.26) * (0.30 + 0.70 * falls) - turned.x * 0.20;
        colour = mix(Deep.rgb * 1.12, Shallow.rgb, smoothstep(0.32, 0.60, streak + 0.10 * falls)) * bright;
        float side = min(on.x, Size.x - on.x) + rough * 2.4 * (0.4 + 0.6 * falls);
        // Where it bends, where strands break, and close to its foot it is white.
        float crest = 0.55 * exp((on.y - 1.5) * (on.y - 1.5) * -0.08) * (0.7 + 0.6 * rough);
        float torn = smoothstep(0.52, 0.72, streak + min(fallen, 40.0) * 0.0020) * falls * (0.50 + 0.9 * thin.r * thin.r);
        float ends = smoothstep(0.15, 1.0, 1.0 - foot / 11.0 + rough * 0.8);
        colour = mix(colour, white, clamp(max(max(crest, torn), ends * 0.9), 0.0, 0.92));
        // Thin places far down let the rock through.
        much = smoothstep(0.1, 1.2, side) * smoothstep(0.0, 3.0, foot + (wide.r - 0.5) * 10.0 - 0.5) * (1.0 - made.z * 2.0);
        much *= 1.0 - 0.75 * smoothstep(0.47, 0.35, streak) * smoothstep(5.0, 24.0, fallen);
        colour *= 0.80 + 0.20 * smoothstep(0.0, 5.0, side);
        // The brook above it has a bank: wet earth, shallow water, and a few lines that show which way it runs.
        float brook = 1.0 - smoothstep(-7.0, -1.0, on.y), bank = min(on.x, Size.x - on.x) - 1.0 - 5.0 * noise(vec2(on.x > Size.x * 0.5 ? 0.7 : 0.2, on.y / 90.0)).r;
        vec3 calm = mix(Shallow.rgb * 0.95, Deep.rgb * 1.1, smoothstep(0.0, 9.0, bank)) * (0.86 + 0.30 * wide.g);
        calm = mix(calm, white, 0.55 * smoothstep(0.64, 0.80, thin.g) + 0.35 * smoothstep(1.6, 0.2, abs(bank - 0.6)));
        calm = mix(vec3(0.25, 0.20, 0.12), calm, smoothstep(-0.4, 0.4, bank));
        colour = mix(colour, calm, brook);
        much = mix(much, smoothstep(-2.6, -1.6, bank) * (1.0 - made.z * 2.0), brook);
    }
    gl_FragColor = shown(shoulder(colour * light), much);
}
)";

}  // namespace beyond
