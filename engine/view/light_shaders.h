// The shaders that work out the light. They draw in the space of the flat pictures (light_map.h), so one pixel of light belongs to one
// pixel of the game's drawings, and all structure that they add is as coarse as these.
#pragma once

namespace beyond {

// Four numbers from 0 to 1 that change softly from one whole place to the next. They begin anew after 64.
constexpr const char* kNoise = R"(
uniform sampler2D Noise;
vec4 noise(vec2 at) {
    vec2 cell = floor(at), part = at - cell;
    return texture2D(Noise, (cell + part * part * (3.0 - 2.0 * part) + 0.5) / 64.0);
}
vec4 random(vec2 cell) { return texture2D(Noise, (cell + 0.5) / 64.0); }
)";

// What the pixels of the flat pictures are. Alpha tells the layers apart: pools have a little less than the floor, what lies on both has
// less, and lights on a wall the least (Scene::mark). Water is seen by its colour, and so are the flames of a light.
constexpr const char* kGround = R"(
float is_water(vec4 drawn) {
    return smoothstep(1.55, 1.85, drawn.b / (drawn.r + 0.03)) * smoothstep(0.16, 0.24, drawn.b - drawn.r) * smoothstep(1.35, 1.6, drawn.b / (drawn.g + 0.03)) *
           smoothstep(0.945, 0.965, drawn.a);
}
// 1 in a pool, 0 where only the floor looks like water, and something between where a pool ends.
float is_pool(vec4 drawn) { return clamp((1.0 - drawn.a) * 50.0, 0.0, 1.0); }
float is_fire(vec4 drawn) {
    return clamp((0.935 - drawn.a) * 50.0, 0.0, 1.0) * step(0.88, drawn.a) * max(smoothstep(0.30, 0.50, drawn.r - drawn.b), smoothstep(0.75, 0.90, drawn.b));
}
)";
// Its colour here: turquoise and blue, with a net of light that swims in it.
constexpr const char* kSea = R"(
float net(vec2 at, float time) {
    vec2 bent = at + 0.9 * vec2(noise(at * 0.9 + time * 0.0060).r, noise(at * 0.9 + 9.0 - time * 0.0052).g);
    float wide = 1.0 - smoothstep(0.0, 0.17, abs(noise(bent * 1.05 + vec2(time * 0.0040, 0.0)).b - 0.5));
    float fine = 1.0 - smoothstep(0.0, 0.13, abs(noise(bent * 1.75 + 5.0 - vec2(0.0, time * 0.0050)).a - 0.5));
    return wide * wide * 0.62 + fine * fine * 0.30;
}
vec3 sea(vec3 drawn, vec2 at, float time) {
    float deep = 0.55 * smoothstep(0.50, 1.0, drawn.b) + 0.45 * noise(at / 38.0 + time * 0.0015).r;
    vec3 colour = mix(vec3(0.05, 0.25, 0.52), vec3(0.14, 0.55, 0.74), deep);
#ifdef FULL
    colour += vec3(0.30, 0.42, 0.40) * net(at / 12.0, time);
#endif
    return colour;
}
)";

// Water that the rain leaves on bare ground, the rings of its drops, and waves.
constexpr const char* kWet = R"(
float puddle(vec2 at, vec3 ground) {
    float deep = 0.7 * noise(at / vec2(30.0, 22.0)).r + 0.3 * noise(at / 9.0).g;
    return smoothstep(0.56, 0.60, deep) * (1.0 - smoothstep(0.02, 0.07, ground.g - max(ground.r, ground.b)));
}
float ring(vec2 at, float time) {
    vec2 cell = floor(at / 13.0);
    float turn = time / 36.0 + random(cell).r * 7.0, age = fract(turn);
    vec2 drop = (cell + 0.3 + 0.4 * random(cell + floor(turn)).gb) * 13.0;
    return (1.0 - smoothstep(0.0, 0.8, abs(length(at - drop) - age * 5.0))) * (1.0 - age) * (1.0 - age);
}
vec2 waves(vec2 at, float time) {
    return vec2(cos(at.x * 0.23 + at.y * 0.11 + time * 0.045) + 0.7 * cos(at.x * -0.41 + at.y * 0.37 + time * 0.061),
                cos(at.x * -0.13 + at.y * 0.31 + time * 0.052) + 0.7 * cos(at.x * 0.33 + at.y * 0.53 - time * 0.038));
}
)";

constexpr const char* kLamps = R"(
uniform vec4 LampAt[8];      // the place, and 1 / the square of the reach
uniform vec4 LampColour[8];  // and their sum, 0 if there is none
uniform vec3 Ambient, Key, KeyFrom;
uniform float Gloss;
// The light of one of them on a slope. `wrap` is how far it reaches around an edge.
vec3 lamp(vec4 from, vec3 colour, vec3 at, vec3 normal, float wrap) {
    vec3 way = from.xyz - at;
    float far = dot(way, way), part = max(1.0 - far * from.w, 0.0);
    float facing = max((dot(normal, way * inversesqrt(max(far, 1.0))) + wrap) / (1.0 + wrap), 0.0);
    return colour * (part * part * (facing * 0.8 + 0.2));
}
// Of all. The first three have shadows.
vec3 lamps(vec3 at, vec3 normal, float wrap, vec3 shadow) {
    vec3 sum = vec3(0.0);
    if (LampColour[0].a > 0.0) sum += lamp(LampAt[0], LampColour[0].rgb, at, normal, wrap) * (1.0 - shadow.r);
    if (LampColour[1].a > 0.0) sum += lamp(LampAt[1], LampColour[1].rgb, at, normal, wrap) * (1.0 - shadow.g);
    if (LampColour[2].a > 0.0) sum += lamp(LampAt[2], LampColour[2].rgb, at, normal, wrap) * (1.0 - shadow.b);
    for (int i = 3; i < 8; i++) {
        if (LampColour[i].a <= 0.0) break;
        sum += lamp(LampAt[i], LampColour[i].rgb, at, normal, wrap);
    }
    return sum;
}
// Much light at one place must not turn everything white.
vec3 limit(vec3 light) { return light / (1.0 + 0.72 * max(max(light.r, max(light.g, light.b)) - 1.0, 0.0)); }
// The sun in a polished surface.
float sheen(vec3 normal, float sharp) { return pow(max(dot(normal, normalize(KeyFrom + vec3(0.0, 0.559, 0.829))), 0.0), sharp); }
// Light goes up to 0.67 in the picture of the light. More than that is white shine.
vec4 finished(vec3 light, float gloss, float alpha) { return vec4(mix(limit(light) * 0.5, vec3(1.0), clamp(gloss, 0.0, 1.0)), alpha); }
)";

// The floors and walls. The mesh of the relief lies flat, and its heights and slopes only count for the light.
constexpr const char* kReliefLightVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Edges;
varying vec2 place;     // as in the shader that drapes the flat picture
varying vec3 world;
varying vec3 slope;
varying vec2 closed;    // how bright the side of a platform is, and how much of the sky is to be seen
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy, 0.0, 1.0);
    place = in_Position.xy - Edges.xy;
    world = in_Position;
    slope = vec3(in_TextureCoord, sqrt(max(1.0 - dot(in_TextureCoord, in_TextureCoord), 0.0)));
    closed = in_Colour.ba;
}
)";
constexpr const char* kReliefLightFragment = R"(
varying vec2 place;
varying vec3 world;
varying vec3 slope;
varying vec2 closed;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Shadow;   // red, green and blue of the first lamps, alpha of the main light
uniform vec4 Edges, Map;
uniform vec4 ShadowMap;     // where a point of the room lies on the canvas of the shadows
uniform float Shaded;       // 0 for what lies above everything that throws one
uniform vec4 Ways;          // the relief of the drawn stones, sun through leaves, clouds, light through windows
uniform vec4 Panes;         // where the windows' light begins, how much lamps darken what lies in their shadow, water
uniform float Time;
uniform float Wind, Rain;
uniform float Pools;        // how much of the water in them is some
vec4 drawn(vec2 at) {
    vec2 size = Edges.zw;
    return texture2D(gm_BaseTexture, Map.xy + clamp(size - abs(abs(at) - size), vec2(0.125), size - 0.125) * Map.zw);
}
float bright(vec2 at) { return dot(drawn(at).rgb, vec3(0.3, 0.6, 0.1)); }
float panes(vec2 on) {
    float across = fract((on.x - on.y * 0.55) / 112.0);
    float pane = smoothstep(0.30, 0.34, across) * (1.0 - smoothstep(0.62, 0.66, across)) * (1.0 - 0.8 * (1.0 - smoothstep(0.010, 0.030, abs(across - 0.48))));
    float rows = smoothstep(0.0, 6.0, on.y) * (1.0 - smoothstep(70.0, 80.0, on.y)) * (1.0 - 0.8 * (1.0 - smoothstep(1.0, 3.0, abs(on.y - 38.0))));
    return pane * rows;
}
void main() {
    vec4 pixel = drawn(place);
    vec3 normal = normalize(slope);
    vec2 stones = vec2(0.0);
#ifdef FULL
    // The drawn stones catch the light: brighter pixels stand out.
    stones = vec2(bright(place - vec2(1.0, 0.0)) - bright(place + vec2(1.0, 0.0)), bright(place - vec2(0.0, 1.0)) - bright(place + vec2(0.0, 1.0)));
    normal = normalize(normal + vec3(stones * Ways.x, 0.0));
#endif
    vec4 shadow = texture2D(Shadow, ShadowMap.xy + world.xy * ShadowMap.zw) * Shaded;
    float open = closed.y, key = max(dot(normal, KeyFrom), 0.0);
    if (Ways.y > 0.0) {
        float leaves = noise(world.xy / 15.0 + vec2(sin(Time * 0.017), cos(Time * 0.013)) * 0.25).r;
        leaves = leaves * 0.65 + 0.35 * noise(world.xy / 6.0 - vec2(sin(Time * 0.021), 0.0) * 0.3).g;
        key *= mix(1.0, smoothstep(0.42, 0.58, leaves) * 1.7, Ways.y);
    }
    if (Ways.z > 0.0) key *= 1.0 - Ways.z * smoothstep(0.45, 0.7, noise(world.xy / 90.0 + vec2(Time * 0.0025, Time * 0.001)).b);
    if (Ways.w > 0.0) key += panes(world.xy - Panes.xy) * Ways.w;
    float darkened = max(shadow.r, max(shadow.g, shadow.b));
    vec3 light = Ambient * (open * (1.0 - 0.3 * shadow.a) * (1.0 - Panes.z * darkened)) + Key * (key * (1.0 - 0.85 * shadow.a) * mix(open, 1.0, 0.5));
    light += lamps(world, normal, 0.2, shadow.rgb) * mix(open, 1.0, 0.5);
#ifdef FULL
    float level = smoothstep(0.85, 0.97, normalize(slope).z);
    float green = max(pixel.r, pixel.b), grass = 0.0, water = 0.0;
    if (Wind > 0.0) grass = Wind * level * smoothstep(0.05, 0.16, pixel.g - green) * smoothstep(1.15, 1.35, pixel.g / (green + 0.03));
    if (grass > 0.0) {
        // Gusts comb the grass: blades that lean show their light side.
        float gust = smoothstep(0.42, 0.80, noise(world.xy / vec2(58.0, 26.0) - vec2(Time * 0.021, Time * -0.004)).r);
        float blade = noise(vec2(world.x * 0.95 + gust * 1.6 * sin(Time * 0.11 + world.y * 0.3), world.y * 0.30)).g;
        light *= 1.0 + grass * (0.30 * (blade - 0.5) + 0.26 * gust * (0.4 + blade) - 0.05);
    }
    if (Panes.w + Pools > 0.0) water = max(Panes.w * max(is_water(pixel), 0.12), Pools * is_pool(pixel) * is_water(pixel));
    if (Rain > 0.0) water = max(water, puddle(floor(world.xy), pixel.rgb));
    water *= level * step(world.z, 6.0);
    if (water > 0.0) {
        // Lamps and the main light mirror in the moving surface.
        vec3 ripple = normalize(vec3(waves(world.xy, Time) * 0.13 + stones * 0.5, 1.0)), eye = vec3(0.0, 0.559, 0.829), shine = vec3(0.0);
        for (int i = 0; i < 8; i++) {
            vec3 way = LampAt[i].xyz - world;
            float far = length(way), part = clamp(1.0 - far * sqrt(LampAt[i].w) / 1.7, 0.0, 1.0);
            shine += LampColour[i].rgb * (part * pow(max(dot(ripple, normalize(way / far + eye)), 0.0), 60.0) * 2.6);
        }
        shine += Key * pow(max(dot(ripple, normalize(KeyFrom + eye)), 0.0), 90.0) * 1.2;
        light = mix(light, light * 0.8 + shine, water);
    }
    float gloss = Gloss * sheen(normal, 26.0) * max(Key.r, 0.3) * key * (1.0 - shadow.a) * smoothstep(0.25, 0.7, bright(place)) * 1.4 * (1.0 - water);
#else
    float gloss = 0.0;
#endif
    float burns = is_fire(pixel);
    light = max(light, burns * 1.25);
    gl_FragColor = finished(light * mix(closed.x, 1.0, 0.25), gloss, burns);
}
)";

// Scenery, which lies unfolded in the light's picture: every face where its drawing is on the flat one.
constexpr const char* kSceneryLightVertex = R"(
uniform float Overhead; // which half of the scenery is drawn now
uniform vec4 Leaves[5]; // for each kind of ball: along its radius, and how round it looks
varying vec2 place;     // in the window, from 0 to 1
varying vec3 world;
varying vec4 crown;     // across a ball and up it, from -1 to 1, and those
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_TextureCoord, 0.0, 1.0);
    // The others go where nothing is drawn, and so do copies: their original has the light.
    if (abs(overhead() - Overhead) > 0.5 || is_copy()) gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
    place = (in_TextureCoord - Window.xy) / Window.zw;
    world = in_Position + vec3(0.0, 0.0, height());
    vec4 ball = Balls[ball_kind()];
    crown = vec4(beside() / ball.y, (height() - ball.x) / ball.z, Leaves[ball_kind()].xy);
}
)";
constexpr const char* kSceneryLightFragment = R"(
varying vec2 place;
varying vec3 world;
varying vec4 crown;
uniform sampler2D gm_BaseTexture;
uniform vec4 Map;       // of this half of the canvas
uniform vec4 Window;
vec4 drawn(vec2 at) { return texture2D(gm_BaseTexture, Map.xy + at * Map.zw); }
// Leaves that lie over each other: the slope of the one here, and how far it is under the next.
vec3 leaves(vec2 at) {
    float across = fract(at.x + 0.5 * mod(floor(at.y), 2.0)) - 0.5;
    at.y += 1.5 * across * across;
    float row = floor(at.y);
    vec2 cell = vec2(fract(at.x + 0.5 * mod(row, 2.0)) - 0.5, fract(at.y));
    vec4 chance = random(vec2(floor(at.x + 0.5 * mod(row, 2.0)), row));
    return vec3(cell.x * 1.3 + (chance.r - 0.5) * 0.9, (0.45 - cell.y) * 1.1 + (chance.g - 0.5) * 0.7, 1.0 - 0.55 * smoothstep(0.45, 1.0, cell.y));
}
void main() {
    const vec3 weight = vec3(0.3, 0.6, 0.1);
    vec4 pixel = drawn(place);
    vec2 stones = vec2(0.0);
#ifdef FULL
    vec2 step_x = vec2(1.0 / Window.z, 0.0), step_y = vec2(0.0, 1.0 / Window.w);
    stones = vec2(dot(drawn(place - step_x).rgb - drawn(place + step_x).rgb, weight), dot(drawn(place - step_y).rgb - drawn(place + step_y).rgb, weight));
#endif
#ifdef GL_OES_standard_derivatives
    vec3 face = cross(dFdx(world), dFdy(world));
    face = dot(face, face) > 0.0 ? normalize(face) : vec3(0.0, 1.0, 0.0);
    if (dot(face, vec3(0.0, 0.559, 0.829)) < 0.0) face = -face;
#else
    vec3 face = vec3(0.0, 1.0, 0.0);
#endif
    // Fronts and what stands are lit as if they leaned back a little, tops and roofs as they lie.
    float upright = smoothstep(0.6, 0.95, face.y);
    vec3 normal = normalize(mix(face, vec3(0.0, 0.55, 0.83), upright) + mix(vec3(stones, 0.0), vec3(stones.x, 0.0, -stones.y), upright) * 1.2);
    float leafy = smoothstep(1.35, 1.50, pixel.g / (max(pixel.r, pixel.b) + 0.03));
    // The top of what stands is in the light, its foot in the shade of the rest.
    float rise = clamp(world.z / 40.0, 0.0, 1.0), round = dot(crown.xy, crown.xy), shut = 1.0, lift = 1.0;
    if (crown.w > 0.0 && round < 1.2) {
        vec3 leaf = vec3(0.0, 0.0, 1.0);
#ifdef FULL
        // Around the crown they get narrower, as on a ball.
        if (crown.z > 0.0) leaf = leaves(asin(clamp(crown.xy * 0.9, -0.99, 0.99)) * vec2(crown.z, crown.z * 1.1) + 40.0);
#endif
        vec3 ball = vec3(crown.x, 0.75 * sqrt(max(1.05 - round, 0.02)), crown.y + 0.25) + vec3(leaf.x, 0.0, -leaf.y) * 0.62 + vec3(stones.x, 0.0, -stones.y) * 0.6;
        normal = normalize(mix(normal, normalize(ball), crown.w));
        shut = mix(1.0, (0.62 + 0.46 * smoothstep(-0.9, 0.5, crown.y - crown.x * 0.35)) * leaf.z, crown.w);
        lift = 1.0 + 0.32 * crown.w;
#ifdef FULL
    } else if (face.z > 0.25 && face.z < 0.93 && leafy < 0.5) {
        // Rows of tiles down the slope of a roof.
        vec2 down = normalize(face.xy), along_row = vec2(-down.y, down.x);
        float row = -world.z / max(length(face.xy), 0.2) / 4.6 + 50.0, number = floor(row), under = fract(row);
        float along = dot(world.xy, along_row) / 5.4 + 0.5 * mod(number, 2.0), side = fract(along) - 0.5;
        normal = normalize(normal + vec3(along_row * side * 1.05, 0.0) + vec3(down * (under - 0.55), 0.0) * 0.75 + (random(vec2(floor(along), number)).r - 0.5) * 0.14);
        shut = (1.0 - 0.34 * (1.0 - smoothstep(0.0, 0.22, under))) * (1.0 - 0.20 * smoothstep(0.38, 0.5, abs(side)));
        lift = 1.12;
    } else if (leafy > 0.0) {
        vec3 leaf = leaves(vec2(world.x, world.z - world.y) / vec2(4.2, 3.6) + 400.0);
        normal = normalize(normal + vec3(leaf.x, mix(leaf.y, 0.0, upright), mix(0.0, -leaf.y, upright)) * 0.55 * leafy);
        shut = mix(1.0, leaf.z * 1.1, leafy);
        lift = 1.0 + 0.18 * leafy;
#endif
    }
    vec3 light = Ambient * (0.8 + 0.2 * rise) * shut * lift + Key * (max(dot(normal, KeyFrom), 0.0) * (0.75 + 0.4 * rise) * shut * lift);
    light += lamps(world, normal, 0.35, vec3(0.0));
    float gloss = 0.0;
#ifdef FULL
    gloss = Gloss * sheen(normal, mix(30.0, 18.0, leafy)) * max(Key.r, 0.25) * mix(smoothstep(0.35, 0.8, dot(pixel.rgb, weight)), shut, leafy);
#endif
    gl_FragColor = finished(light, gloss, 1.0);
}
)";

// --- Shadows ---------------------------------------------------------------------------------------------------------

// The shape of something in one colour.
constexpr const char* kShapeFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
void main() { gl_FragColor = tint * texture2D(gm_BaseTexture, place).a; }
)";

// Scenery laid on the floor, away from a light.
constexpr const char* kSceneryShadowVertex = R"(
uniform vec4 From;      // of the main light the way of the shadow for one pixel of height. Of a lamp its place, height over the floor, 1 / the square of its reach
uniform float Floor;    // its height
uniform vec4 Map;
uniform vec4 Strength;
varying vec2 place;
varying vec2 half_of_canvas;
varying vec4 strength;
void main() {
    vec2 foot = in_Position.xy;
    float up = height() + (in_Position.z - Floor) / 1.65;
    strength = Strength;
    if (From.z > 0.0) {
        // Its picture is turned towards the lamp first.
        vec2 way = vec2(foot.x - beside(), foot.y) - From.xy;
        float far = max(length(way), 1.0), z = min(up * 0.55, From.z * 0.75);
        vec2 across = vec2(-way.y, way.x) / far;
        foot = foot - vec2(beside(), 0.0) + (across.x < 0.0 ? -across : across) * beside() + way * (z / (From.z - z));
        float part = max(1.0 - far * far * From.w, 0.0);
        strength *= min(part * part * 1.6, 1.0) * smoothstep(8.0, 14.0, far);
    } else {
        foot += From.xy * up;
    }
    gl_Position = gm_Matrices[4] * vec4(foot + vec2(sway(), 0.0), 0.0, 1.0);
    place = (in_TextureCoord - Window.xy) / Window.zw;
    half_of_canvas = vec2(overhead(), 0.0);
}
)";
constexpr const char* kSceneryShadowFragment = R"(
varying vec2 place;
varying vec2 half_of_canvas;
varying vec4 strength;
uniform sampler2D gm_BaseTexture;
uniform vec4 Map;
void main() {
    vec2 inside = step(vec2(0.0), place) * step(place, vec2(1.0));
    gl_FragColor = strength * (texture2D(gm_BaseTexture, Map.xy + (place + half_of_canvas) * Map.zw).a * inside.x * inside.y);
}
)";

}  // namespace beyond
