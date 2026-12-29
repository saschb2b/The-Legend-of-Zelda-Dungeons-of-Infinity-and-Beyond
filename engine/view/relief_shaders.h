// The shaders of floors, walls and water. relief.h says what the corners of a relief carry.
//
// In the best quality a pixel of the screen gets its own light, with everything that its surface does to it. In the lighter ones what is
// level has it from a canvas (light_map.h), and for all the rest it is worked out at the corners.
#pragma once

namespace beyond {

constexpr const char* kReliefCorner = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Flat;      // the part of the room that the flat pictures show begins here, and there on their canvas, in its pixels
uniform vec4 OnFloor;   // a place in the room times the last two plus the first two is its place on a canvas of both floors, from 0 to 1
uniform vec4 Passage;   // the way out to the room beside this one, where that begins, and how much light is left there
uniform vec3 Along;     // where the passage lies beside that way, half its width, and its length
uniform vec2 Roof;      // where the stones of this room's walls begin on the canvas. Below 0: it is under the open sky, on rock below -1, and the turf there grows, 0, is still, 1, or lies under snow, 2, and turns in autumn, 3, or gets green in spring, 4, as far as the rest says
varying vec3 world;
varying vec3 face;      // the way it faces
varying vec4 drawn;     // where in the room its picture is, 1 if it shows the stones of walls. The last: 1 if it goes down into a pit, and 2
                        // more if it is a stone of a wall, which has only the colour of that pixel (wall_courses.h). At the edge of a way that
                        // people have trodden the third is below -1, and says how far it is from that, and the last one where grass is (Relief::kTrodden)
varying vec4 at;        // its picture on the canvas in pixels, and its own place on that of both floors
varying vec3 shade;     // how much light from above there is, how much of all light, and how much of it a passage to another room leaves (way_light.h)
float number = 0.0;     // of what it is made of
void read_corner() {
    float kind = floor((in_TextureCoord.x + 16384.0) / 32768.0);
    number = floor((in_TextureCoord.y + 1024.0) / 8192.0);
    drawn = vec4(in_TextureCoord - vec2(kind * 32768.0, number * 8192.0), mod(kind, 2.0), floor(kind * 0.5));
    world = in_Position;
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    face = vec3(aside, sqrt(max(1.0 - dot(aside, aside), 0.0)));
    shade = vec3(in_Colour.ba, 1.0);
    if (abs(dot(in_Position.xy, abs(Passage.yx)) - Along.x) < Along.y) shade.z = mix(Passage.w, 1.0, clamp((Passage.z - dot(in_Position.xy, Passage.xy)) / Along.z, 0.0, 1.0));
    if (kind > 7.5) {
        drawn.zw = vec2(-1.0 - shade.y, 0.25 - 2.0 * (kind - 8.0));
        shade.y = 1.0;
    }
    at = vec4(drawn.xy + (drawn.z > 0.5 ? Roof : Flat.zw - Flat.xy), OnFloor.xy + in_Position.xy * OnFloor.zw);
}
)";
// The ledge of a wall that goes on over its top has the light of the one before it. By this number one knows its colour (WallStones::kOfLedges).
constexpr const char* kLedgeOnTop = "bool is_ledge() { return drawn.z > 0.5 && drawn.w > 1.5 && floor(drawn.x) == 7.0; }\n";
// The top of a wall. All light comes in below it, so it is darker than anything beside the floor, but for its edge. South of a lower floor it
// lies deep. There its one colour tells it from the stones of a pit. Those around that floor are as high as the upper one, and have its light.
constexpr const char* kTop = R"(
// Its pale edge catches more light, so that a line runs around the whole room (WallCourses::kOnEdge).
bool is_edge() { return abs(shade.y - 0.46) < 0.05; }
// The upper faces of rocks and the broad stones beside solid stone shine like it, but only the edge itself is pale (WallStones::kOfEdges).
float is_pale() { return floor(drawn.x) == 2.0 ? 1.0 : 0.0; }
bool has_edge() { return Roof.x >= 0.0 && drawn.w > 1.5 && is_edge(); }
// Nor is the timber on a wall of a house as dark as other tops (wall_beams.h). One knows it by its picture, which lies in the place of the ledges.
bool is_beam() { return drawn.z > 0.5 && drawn.w < 0.5 && drawn.y > 127.5; }
// The stones between a lower floor and the wall behind it lie in the room, some a little higher and some deeper than its upper floor (WallStones::kOfRows).
bool is_row() { return drawn.z > 0.5 && drawn.w > 1.5 && (abs(floor(drawn.x) - 5.0) < 1.5 || drawn.x > 8.0); }
// The boulders around lava lie there, too, and have colours of their own (WallStones::kOfBurnt, lava_banks.h). The highest have less of its glow.
float rock_of_pit() { return drawn.z > 0.5 && drawn.w > 1.5 && drawn.x > 8.0 ? 1.0 - 0.35 * smoothstep(-24.0, -19.5, world.z) : 0.0; }
// (A whole number of a corner gets to a pixel as a hair less on some chips, so nobody asks for one but halfway to the next.)
bool is_top() { return drawn.z > 0.5 && mod(drawn.w + 0.5, 2.0) < 1.0 && (world.z > 2.0 || (drawn.w > 1.5 && world.z < -2.0)) && !is_edge() && !is_ledge() && !is_beam() && !is_row(); }
// Little light gets into a deep hollow of a wall, also from a lamp right before it. Nothing else makes one dark: it is of the same stone.
float into_the_deep(float open) { return 0.28 + 0.72 * smoothstep(0.06, 0.40, open); }
float left_there(float open) { return is_ledge() ? 0.75 : is_edge() ? 1.55 * open : 0.42 + 0.50 * open; }
// The second number of a corner is how light it is, but of that edge only its sign.
float own_light(float there) { return has_edge() ? 1.0 : mix(shade.y, 1.0, 0.25 * there); }
// The game draws the top of a wall three tiles behind its foot, where the small light of an open door does not arrive. Here it stands right above
// that, but such a ledge lies where the game has it.
float further_away() { return is_ledge() ? 0.0 : 24.0 * smoothstep(12.0, 30.0, world.z); }
// In a dark room the stones of a pit are as light as the floor at its edge.
vec3 seen_from(vec3 normal) { return mod(drawn.w + 0.5, 2.0) > 1.0 ? vec3(0.0, 0.0, 1.0) : normal; }
)";
constexpr const char* kReliefVertex = R"(
#ifdef FULL
uniform vec4 Surfaces[2 * MATTERS];  // two of every matter (matter.h)
varying vec4 matter;
varying vec4 weave;         // how much there is of every fine structure
uniform float Housed;       // 1 in a house of the village: only there a wall has courses of wood and of plaster. The castle's stones have that matter, too.
#else
#ifndef RELIEF_FLOOR_DRY
varying vec4 light;         // on what is not level, and how much of that of windows gets there (behind_windows). In the rain a level floor has other numbers here:
                            // how much one looks along it, whether the eye is close to the ground, and in alpha how far the crowns let the sky through
#ifndef RELIEF_WALL
uniform float Level;        // whether this is, and has its light from a canvas. Above 1: Relief::goes_on
#endif
uniform float Floor;        // the height of the floor that it belongs to
#endif
#endif
#ifdef AROUND
#if defined(FULL) || defined(RELIEF_FLOOR_DRY)
uniform float Floor;
#endif
uniform vec4 Viewer;        // where the eye is that goes around the player. The last is 0: there is none
uniform vec4 Nearby;        // of ground with a body (near_ground.h): where he is, how far away from him it begins to sink, and 1 / how much further it is gone. 0: it is something else
#endif
void main() {
    read_corner();
    find_family(number);
    vec3 stands = in_Position;
#ifdef AROUND
    // The blades of a floor turn to that eye like figures, or nobody would see them from the side. One that is high over them would see only their edge: for it
    // they lie back, just so far that they are as long as for the game's own eye (TiltedCamera::kTowardsY). Their light stays as it is.
    if (family.x < 0.0 && Viewer.w > 0.5) {
        float up = shade.y * BLADE_QUAD;
        vec3 way = vec3(drawn.x, stands.y, stands.z - up) - Viewer.xyz;
        float level = max(length(way.xy), 0.01);
        vec2 ahead = way.xy / level;
        stands.xy = vec2(drawn.x, stands.y) + (stands.x - drawn.x) * vec2(-ahead.y, ahead.x) + ahead * (up * max(0.559 * length(way) - level, 0.0) / max(-way.z, 1.0));
    }
#endif
#ifdef AROUND
    // A side loses its shadow and its glint before the top goes under. Its picture slides back onto the joint below.
    if (Nearby.w > 0.0) {
        float settled = smoothstep(0.0, 1.0, (distance(in_Position.xy, Nearby.xy) - Nearby.z) * Nearby.w);
        stands.z -= clamp(stands.z - Floor + 0.12, 0.0, 3.4) * settled;
        world.z = stands.z;
        face = mix(face, vec3(0.0, 0.0, 1.0), settled);
        shade.xy = mix(shade.xy, vec2(1.0), settled);
        at.xy += (in_Position.xy - drawn.xy) * settled;
    }
#endif
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
#ifdef FULL
    int first = int(number + 0.5) * 2;
    matter = Surfaces[first];
    weave = max(Surfaces[first + 1], 0.0);  // below 0 is what only bodies show
    // A course of a wall has none of the structures of a drawing. In a house it says here whether it is of wood or of plaster (WallCourse::matter).
    if (drawn.w > 1.5) weave = vec4(0.0, abs(number - TIMBER) < 0.5 ? Housed : 0.0, 0.0, abs(number - PLASTERED) < 0.5 ? Housed : 0.0);
#else
#ifndef RELIEF_FLOOR_DRY
    light = vec4(0.0);
#ifndef RELIEF_WALL
    if (Level > 0.5 && family.x >= 0.0) {  // below 0 it is steel, which never asks the canvas
        // Where the ground goes on in large pieces nobody knows of the gaps between their corners. There the moon is the same everywhere.
        if (Night.z > 0.0) {
            float sky = mix(smoothstep(0.1, 0.8, gap(world.xy)), 0.3, Level > 1.5 ? smoothstep(Level - 24.0, Level - 4.0, world.y) : 0.0);
            light = vec4(smoothstep(0.42, 0.74, 1.0 - normalize(EyeAt - world).z), 1.0 - smoothstep(80.0, 260.0, EyeAt.z), 0.0, sky);
        }
        return;
    }
#endif
    // Tops of walls are lighter along their edges.
    vec3 tone = vec3(1.0);
    float upright = 1.0 - smoothstep(0.85, 0.97, face.z), open = shade.x, broad = moonlight(world.xy), key = mix(shade.x, 1.0, 0.5);
    bool stones = Roof.x >= 0.0, top = stones && is_top();
    if (stones && drawn.z > 0.5) tone = (1.0 + 0.45 * upright * smoothstep(0.3, 0.6, face.z)) * left_there(shade.x) * shown_further(world.xy, further_away(), seen_from(face));
    // What closes a wall between two floors lies over its pale edges (wall_ridges.h). The other qualities find less of the sky in the middle of a wall, and all of it on that
    // pale bar itself.
    if (stones && is_edge()) tone *= 1.0 - 0.48 * smoothstep(1.0, 2.6, world.z - Floor - 34.0);
#ifdef AROUND
    if (stones && drawn.z < 0.5 && drawn.w > 1.5) tone *= left_above(world);
#endif
    if (is_beam()) tone *= 0.8;
    key *= stones && face.z < 0.5 ? mix(1.0, broad, 0.55) : broad;
    if (top) {
        open *= 0.45;
        key *= 0.25 + 0.30 * upright;
        tone *= 0.70 + 0.30 * Strength.z;  // Lamps hardly light it.
    }
    if (drawn.w > 1.5) tone *= in_its_shade(face) * (drawn.z > 0.5 ? 1.0 : into_the_deep(shade.x));
    // A corner lies between two sides, so the place is one just before it. Tops of walls have some light of every lamp, and a little of what a wall has more
    // than a floor.
    float high = top ? 60.0 : max(world.z - Floor, 0.0);
    vec2 ahead = face.xy * (upright / max(length(face.xy), 0.1));
    open *= see_walls(world.xy + ahead * 2.0, world.xy + ahead * (7.0 + 0.32 * high), high);
    raised = mix(1.0, raised, top ? max(upright, 0.2) : upright);
    leveled = 1.0 - upright;
    find_whole(face);
    light = vec4(limited(with_returned(dull_light(world, face, open, key, 0.2), open)) * (tone * own_light(1.0)), behind_windows(world));
#endif
#endif
}
)";

// The picture of a place of the relief
constexpr const char* kDrawn = R"(
varying vec3 world;
varying vec3 face;
varying vec4 drawn;
varying vec4 at;
varying vec3 shade;
uniform sampler2D gm_BaseTexture;
uniform vec4 Flat;
uniform vec2 FlatSize;      // of this picture on the canvas, less half a pixel
uniform vec2 Roof;
uniform float Gone;         // how far it has given way to what lies below it
uniform vec4 OnFloor;       // a place in the room times the last two plus the first two is its place on a canvas of both floors, from 0 to 1
#ifdef AROUND
// An eye that goes around the player sees further than the flat pictures and the light on them go (Atlas::around). From there on a floor has their last
// pixels once more, there and back. Else each of the outermost would be a stripe as far as the horizon.
vec4 shown_at = vec4(0.0);
void find_shown() {
    const float kStrip = 64.0;
    vec2 on = at.xy - Flat.zw, past = on - clamp(on, vec2(0.5), FlatSize);
    shown_at = at;
    if (drawn.z < 0.5 && drawn.w < 1.5 && past != vec2(0.0)) {
        vec2 back = sign(past) * (abs(mod(abs(past), 2.0 * kStrip) - kStrip) - kStrip) - past;
        shown_at += vec4(back, back * OnFloor.zw);
    }
}
#undef at  // a test has given it another name already (shader_sums.h)
#define at shown_at
#endif
// A little of the swell on the crown. The wall below takes it away by the first row of the floor.
uniform vec4 Reflected, ReflectedOther;
float bounced(vec4 source) {
    vec3 away = (world - source.xyz) / vec3(32.0, 38.0, 49.0);
    float near = max(1.0 - dot(away, away), 0.0);
    return source.w * near * near;
}
vec3 from_above_wall(vec3 stone) {
    if (Reflected.w <= 0.0 && ReflectedOther.w <= 0.0) return stone;
    float light = (Reflected.w > 0.0 ? bounced(Reflected) : 0.0) + (ReflectedOther.w > 0.0 ? bounced(ReflectedOther) : 0.0);
    return stone + vec3(0.25, 0.083, 0.026) * (light * (0.76 + min(1.6 * stone.r, 0.42)));
}
// The light of the room falls on the upper stones of a pit. Further down it gets less, and at last there is none (Walls::kShaft).
float out_of_pit() { return mod(drawn.w + 0.5, 2.0) > 1.0 ? clamp(1.8 + world.z / 24.0, 0.0, 1.0) : 1.0; }
// It ends in the same place as the others beside it on the canvas.
vec2 flat_place(vec2 from) { return clamp(from, Flat.zw + 0.5, Flat.zw + FlatSize); }
vec4 flat_at(vec2 from) { return texture2D(gm_BaseTexture, flat_place(from) * Canvas.xy); }
vec2 its_pixel() { return floor(drawn.xy) + 0.5 + at.xy - drawn.xy; }
#ifndef RELIEF_WALL
// Nobody has laid the way through a forest, so it does not end where its tiles do (woodland.h). So many pixels it is from here to its edge, and on
// the way below 0.
uniform float HasTrodden;     // 1 if this piece carries Relief::kTrodden, 0 otherwise
bool is_trodden() { return HasTrodden > 0.0 && drawn.z < -0.5; }
float from_way() {
    // It wanders.
    return (-1.5 - drawn.z) * 25.5 + (noise(world.xy / 23.0).g - 0.5) * 4.5;
}
// The surface of what lies here. Mud goes on below all of it (Woodland::lay_way), and grass is that of some whole tiles beside this place, where the
// game shows nothing else (GroundForm::Land). It has one colour everywhere, that in the `middle` of such a tile: at its ends there may be some of the
// next one.
vec2 trodden(float off, out vec2 middle) {
    float beside = floor(0.625 - 0.5 * drawn.w), row = floor((beside + 0.5) / 17.0);  // GroundForm::Land::Edge::number
    vec2 lawn = 8.0 * (vec2(beside - 17.0 * row, row) - 8.0);
    middle = floor(drawn.xy / 8.0) * 8.0 + 4.0 + lawn + Flat.zw - Flat.xy;  // the land beyond a room lies elsewhere than its picture
    return at.xy + (off > 0.0 ? lawn : vec2(0.0));
}
// Closer to the edge than this one goes over into the other, so that it has no teeth.
#ifdef FULL
const float kSoftEdge = 1.2;
#else
const float kSoftEdge = 0.7;
#endif
// It is a little darker below the blades that hang over the mud, and between those that stand there. In the lighter qualities these have no shade of
// their own, and on a small display with little light that is what one finds the way by.
float edge_shade(float off) {
#ifdef FULL
    return 1.0 - 0.32 * exp(-off * off * (off > 0.0 ? 0.40 : 0.14));
#else
    return 1.0 - 0.40 * exp(-off * off * (off > 0.0 ? 0.20 : 0.14));
#endif
}
#endif
#ifndef RELIEF_FLOOR
// The five tones of the game's cliffs, from the dark of their joints to the light (wall_colour): the boulders on their tops have no picture that
// is drawn that late. One lies there with the tone that it says (crests.h), or grows out of the wall.
vec3 rock() {
    float tone = drawn.y < 1.0 ? drawn.x : 3.5;
    return tone < 1.0 ? vec3(0.125) : tone < 2.0 ? vec3(0.188, 0.220, 0.188) : tone < 3.0 ? vec3(0.376, 0.314, 0.188) : tone < 4.0 ? vec3(0.565, 0.471, 0.314) : vec3(0.753, 0.690, 0.533);
}
bool is_rock(bool roof) { return roof && Roof.x < -1.5 && drawn.w > 1.5; }
#ifdef AROUND
// An eye that goes around the player sees further than the flat pictures go (Atlas::around). The stones of a wall out there have nearly one colour: this.
uniform vec3 Afar;
bool is_afar(vec2 from) {
    vec2 on = from - Flat.zw;
    return min(on.x, on.y) < 0.0 || any(greaterThan(on, FlatSize + 0.5));
}
#endif
#endif
// Indoors the second number of Roof is a place on the canvas.
bool in_snow() { return Roof.x < 0.0 && Roof.y > 1.5 && Roof.y < 2.5; }
vec4 picture(bool roof, vec2 from) {
#ifndef RELIEF_FLOOR
#ifdef AROUND
    if (!roof && drawn.w > 1.5 && is_afar(from)) return vec4(Afar * (0.70 + 0.65 * fract(dot(floor(drawn.xy), vec2(0.37, 0.61)))), 1.0);
#endif
    if (is_rock(roof)) return vec4(rock(), 1.0);
#endif
    // Cliffs are of earth, with grass on them. In snow they are as dark as the shade of it, so that one sees where the room ends.
    if (roof && Roof.x < 0.0) {
        vec3 turf = in_snow() ? vec3(0.49, 0.54, 0.64) : mix(vec3(0.29, 0.61, 0.28), vec3(0.15, 0.25, 0.16), min(Roof.y, 1.0));
        if (Roof.y > 2.5) turf = mix(turf, Roof.y > 3.99 ? vec3(0.19, 0.37, 0.17) : vec3(0.245, 0.270, 0.110), fract(Roof.y));
        return vec4(mix(vec3(0.30, 0.22, 0.16), turf, smoothstep(0.2, 0.4, face.z)), 1.0);
    }
    return texture2D(gm_BaseTexture, (roof ? from : flat_place(from)) * Canvas.xy);
}
#ifndef RELIEF_FLOOR
// How much of it lies on a stone: where that faces up, and on those of walls also where they lean back.
float snow_on(bool roof, float uneven) {
    float level = roof ? 0.70 : 0.56;
    return in_snow() ? smoothstep(level, level + 0.06, face.z + uneven) : 0.0;
}
const vec3 kSnowOnStone = vec3(0.68, 0.72, 0.80);
#endif
)";

// What rain does to the ground: puddles, and rings where drops fall on them. rings.h works out the same.
constexpr const char* kRings = R"(
uniform vec4 Burst;         // the light of fireworks, which water shows as it shows the sky, and how strong it is: never 0 while there are sparks
// How much water has collected at a place, from 0 to 1.
float puddle_at(vec2 at) { return 0.55 * noise(at / vec2(230.0, 150.0)).r + 0.45 * noise(at / vec2(96.0, 64.0)).g; }
// What has more light than it hides of what is behind it is no thing but shines by itself: the sparks over the castle (far_castle.cpp).
float shines_there(vec4 mirrored) { return clamp(1.0 - mirrored.a / max(max(mirrored.r, max(mirrored.g, mirrored.b)), 0.004), 0.0, 1.0) * step(0.001, Burst.a); }
// The slope of a wave that runs out from where a drop has fallen, and of a smaller one behind it.
vec2 ring(vec2 on, float time, float pace) {
    vec2 cell = floor(on / 13.0);
    float chance = noise((cell + 0.5) / 256.0).a, turn = time * pace / 36.0 + chance * 7.0, age = fract(turn), count = floor(turn);
    vec2 drop = (cell + 0.3 + 0.4 * vec2(fract(chance * 91.7 + count * 0.37), fract(chance * 37.3 + count * 0.61))) * 13.0, way = on - drop;
    float far = length(way), off = far - age * 5.6;
    if (off > 1.0 || off < -3.2) return vec2(0.0);
    float wave = sin(clamp(off, -1.0, 1.0) * 3.1416) + 0.6 * sin(clamp(off + 2.1, -1.0, 1.0) * 3.1416) * step(2.1, age * 5.6);
    float much = step(fract(chance * 53.3 + count * 0.73), downpour(pace < 1.0 ? drop.yx - 31.0 : drop, time - age * 36.0 / pace));
    return way * (wave * (1.0 - age) * (1.0 - age) * much / max(far, 0.3));
}
vec2 rings(vec2 at, float time) {
#ifdef FULL
    vec2 sum = vec2(0.0);
    for (int k = 0; k < 2; k++) {
        vec2 r = ring(k == 0 ? at : at.yx + 31.0, time, k == 0 ? 1.0 : 0.83);
        sum += k == 0 ? r : r.yx;
    }
    return sum;
#else
    return ring(at, time, 1.0) + ring(at.yx + 31.0, time, 0.83).yx;
#endif
}
)";
// The puddles of the lighter qualities, where only the sky is seen in them, and the castle far behind the forest. The full one has its own
// among everything else. In the smallest quality it would have hard edges between the few drops, and look like holes in the way, so there is none.
// `light` is what falls on them, and in alpha what shines white. `off` is how far it is to the edge of the way, as from_way(). `eye` is what the corners say
// (kReliefVertex).
constexpr const char* kPuddles = R"(
#ifndef SMALL
uniform sampler2D Mirror;     // the castle, upside down
uniform vec4 Screen;          // 1 / the size of the target
uniform float Castle;         // whether it is there
#endif
void lay_puddles(float bare, float off, vec4 eye, float time, inout vec3 colour, inout vec4 light, inout vec3 shines) {
    // Two reads say how much water there is, as in puddle_at(), and also where the earth is wetter than elsewhere.
    vec4 wide = noise(world.xy / vec2(230.0, 150.0)), close = noise(world.xy / vec2(96.0, 64.0));
    // Up to that edge there is mud. There are too few blades to hide it, so water that ends there would be a plate that somebody has laid into the grass.
    float rim = off < 90.0 ? smoothstep(-7.0, -1.0, off) : 0.0, deep = 0.55 * wide.r + 0.45 * close.g - 0.055 * rim, pool = smoothstep(0.565, 0.585, deep) * bare, flash = clamp(Night.x - 4.0, 0.0, 1.0);
    vec2 drops = vec2(0.0);
    // Whoever looks along the ground sees the sky far away in it, where it is bright, and a little of that on all wet earth.
    float grazing = eye.r, shows = max(pool, 0.60 * bare * grazing);
    // Soaked it is no lighter than the grass beside it, and darkest below its blades.
    colour *= mix(1.0, (0.50 + 0.26 * smoothstep(0.36, 0.62, close.r)) * (1.0 - 0.42 * smoothstep(0.42, 0.58, deep)) * (1.0 - 0.34 * rim), bare);
#ifdef SMALL
    // There is no dark castle in it, so the earth itself is browner and duller there.
    colour.gb *= mix(vec2(1.0), vec2(0.90, 0.76), bare);
#endif
    if (shows > 0.0) {
        float cloud = mix(smoothstep(0.30, 0.72, noise(world.xy / vec2(150.0, 80.0) + vec2(time * 0.0004, 0.0)).g), 1.0, 0.85 * grazing), bright = cloud * cloud;
        vec3 sky = vec3(0.34, 0.48, 0.56);
        // One only sees it between the crowns.
        float between = max(eye.a, grazing);
#ifdef SMALL
        // The water is as dark as the sky between its clouds, or a pale way looks like ice. It has light only along its edge.
        cloud -= 0.22 * grazing;
        bright = (0.05 + 0.62 * cloud * cloud) * (0.30 + 0.70 * between) + 0.12 * pool * (1.0 - smoothstep(0.585, 0.635, deep));
#else
        if (pool > 0.0) drops = rings(world.xy, time);
        bright = bright * (0.40 + 0.60 * between) - dot(drops, vec2(0.45, 0.90));
#endif
        colour = mix(colour, colour * 0.55 + mix(vec3(0.05, 0.09, 0.12), sky, clamp(bright, 0.0, 1.4)), shows * 0.85) * (1.0 - 0.5 * Burst.a * pool);
        // The sky is as bright in the shade of a tree, and no brighter beside a lamp.
        light.rgb = mix(light.rgb, min(light.rgb, vec3(1.05)), pool);
        light.rgb = max(light.rgb, vec3(0.80, 0.92, 1.05) * (shows * max(min(Night.y * (1.0 + 2.4 * grazing), 1.0), Night.y))) + Burst.rgb * (0.5 * shows);
    }
    // A lamp lies in it as a glimmer and not as a plate.
#ifdef SMALL
    // The light here knows of no earth (moon_on). Where there is much of it, that would be paler than the grass beside it.
    light.rgb *= 1.0 - 0.45 * bare * (1.0 - pool) * smoothstep(0.5, 1.1, dot(light.rgb, vec3(0.30, 0.59, 0.11)));
    light.a = mix(light.a, min(light.a, 0.10), pool);
#else
    light.a = mix(light.a, min(light.a, 0.30), pool);
#endif
    // In lightning all wet earth shines like water, also in the shade.
    light.a = max(light.a, 0.30 * bare * flash);
#ifndef SMALL
    float still = Castle * max(pool * (0.55 + 0.20 * Night.y), 0.30 * bare * max(flash, Burst.a));
    if (still > 0.0) {
        // Small waves break it, and it is never sharp: with the pixels of its canvas it would look like a hole in the way.
        vec2 on = gl_FragCoord.xy * Screen.xy + drops * 0.01, soft = vec2(0.0036, 0.0044);
        on.x += 0.0021 * sin(world.y * 0.9 + time * 0.05) + 0.0013 * sin(world.y * 2.1 - time * 0.08 + world.x * 0.15);
        vec4 castle = 0.5 * (texture2D(Mirror, on - soft) + texture2D(Mirror, on + soft));
        float own = shines_there(castle);
        shines = castle.rgb * (still * own);
        colour = colour * (1.0 - castle.a * still) + castle.rgb * still * (1.0 - own);
        light.a *= 1.0 - max(castle.a - castle.b, 0.0) * (0.5 + 0.5 * pool);  // it is black before the sky
    }
#endif
    // A thin light line where its surface bends up to the ground
    colour += vec3(0.13, 0.18, 0.21) * (smoothstep(0.558, 0.572, deep) * (1.0 - smoothstep(0.578, 0.596, deep)) * bare);
    // For an eye close to the ground the sky and the torches would make one white band of a whole path.
    light.rgb *= 1.0 - bare * eye.g * (1.0 - min(0.78 / max(max(light.r, light.g), max(light.b, 0.01)), 1.0));
    light.a = min(light.a, mix(4.0, 0.14 + 0.20 * pool, eye.g));
}
)";

// Light that something stands in the way of, or that has been in water.
constexpr const char* kWays = R"(
uniform vec3 Ways;          // clouds before the main light, wind, puddles, or below 0: how deep feet sink into sand or dust, and -2 in snow
#ifdef FULL
uniform float Nets;         // how much of the light on walls comes back from water. That draws the same bright lines on them as on its own bed
float net_at(vec2 at) {
    vec4 one = noise(at / 104.0), other = noise((at + (one.rg - 0.5) * 15.0) / 122.0 + 0.37);
    return smoothstep(0.30, 0.72, min(one.b, other.b)) * (0.35 + 0.65 * smoothstep(0.38, 0.62, other.r));
}
#endif
// How much of the main light the clouds let through.
float let_through(float key, vec2 from, float time) {
    if (Ways.x > 0.0) key *= 1.0 - Ways.x * smoothstep(0.45, 0.70, noise(from / 720.0 + vec2(time * 0.00031, time * 0.00012)).g);
    return key;
}
)";

// `Shadow` is dark where something touches the floor, and has the shadows of two lamps and that of the main light (shadows.h).
constexpr const char* kReliefFull = R"(
varying vec4 matter;
varying vec4 weave;
varying vec4 family;
uniform float Moved;          // how far floors that move have gone, in pixels
uniform vec4 Swimming;        // middle of the shadow in the temple, how much is left of it, and half its length
uniform vec4 Plates;          // where those lie in the room that light up below a dancer: from the left and top ones to the right and low ones
// The shadows of who stands before a wall climb it. The line from a lamp through a place there meets the floor behind the wall, and that is where
// the canvas has it. Two lamps share a channel, and the closer one counts.
vec4 climbing(vec4 lamp, vec4 other) {
    float up = max(world.z - Screen.w, 0.0), left = 1.0;
#ifdef AROUND
    // Far up on the walls of a closed room it would find places far behind them. No shadow gets there.
    if (Vault.w > 0.0) {
        left = 1.0 - smoothstep(26.0, 54.0, up);
        up = min(up, 34.0);
    }
#endif
    vec2 way = world.xy - lamp.xy, there = world.xy - other.xy;
    if (dot(there, there) * other.w * other.w < dot(way, way) * lamp.w * lamp.w) {
        way = there;
        lamp = other;
    }
    float far = max(length(way), 1.0), fall = clamp(far / max(lamp.z - Screen.w, 8.0) * 0.55, 0.3, 1.5) / 1.65;
    return left * texture2D(Shadow, at.zw + way / far * (fall * up) * OnFloor.zw);
}
#ifdef AROUND
// Where something is gone for an eye behind the player its shade gets faint (Thinning::Faint): the middle of it and 1 / half of its size, and how much of each.
uniform vec4 FaintAt[4];
uniform vec4 Faint;
float faint_there(vec2 place) {
    float much = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 on = abs((place - FaintAt[i].xy) * FaintAt[i].zw);
        much = max(much, Faint[i] * (1.0 - smoothstep(0.9, 1.3, max(on.x, on.y))));
    }
    return much;
}
#endif
// The prints of feet (mud_shaders.h) lie on that canvas, too: from this row on, and in so many.
uniform vec2 OnPrints;
#ifdef AROUND
// An eye behind the player has only those around it, but finer.
uniform vec4 Printed;
vec4 print_at(vec2 on) {
    on = clamp(on * Printed.zw + Printed.xy, 0.001, 0.999);
    return texture2D(Shadow, vec2(on.x, OnPrints.x + on.y * OnPrints.y));
}
#else
vec4 print_at(vec2 on) { return texture2D(Shadow, vec2(on.x, OnPrints.x + clamp(on.y, 0.001, 0.999) * OnPrints.y)); }
#endif
uniform float Parapet;
// Diffuse lighting for a steel blade (kept = 0, open = 1, key = 1, no specular/shadow/sunlit): matches light_up(world, face, 1.0, 1.0, vec2(0.0), 0.5, 0.35)
// without duplicating light_up(). Keeping is_steel() as an early return (rather than wrapping main() in an if) avoids ~90 extra register spills on Intel Arc.
void add_blade_lamp(vec4 lamp, vec4 of_lamp, float beside, float hides, vec3 p_at, vec3 p_normal, inout vec3 b_lamps, inout vec3 b_all, inout vec3 b_fill, inout float b_fires, inout float b_aside, inout float b_back) {
    vec3 way = lamp.xyz - p_at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0), wide = far * max(lamp.w * 0.5, 0.0066667);
    wide = max(1.0 - wide * wide, 0.0);
    wide *= wide * dot(of_lamp.rgb, vec3(0.30, 0.59, 0.11)) * step(1.5, of_lamp.a);
    way /= far;
    b_fires += wide;
    float counts = wide * clamp(1.4 - 2.0 * hides, 0.0, 1.0);
    float faces = dot(p_normal.xy, way.xy), level = max(p_normal.z, 0.0), below = level * step(p_at.z, lamp.z);
    b_aside += wide * clamp((0.8 * level - 1.6) * faces, -0.5 * level, 0.8);
    b_back += counts * below * beside;
    vec3 col = of_lamp.rgb * (part * part);
    b_all += col;
    vec3 falls = col * (max((dot(p_normal, way) + 0.35) / 1.35, 0.0) * 0.8 + 0.2);
    b_fill += falls * step(of_lamp.a, 0.9);
    b_lamps += falls;
}
vec3 blade_dull(vec3 p_at, vec3 p_normal) {
    vec3 b_lamps = vec3(0.0), b_all = vec3(0.0), b_fill = vec3(0.0);
    float b_fires = 0.0, b_aside = 0.0, b_back = 0.0;
    for (int i = 0; i < 4; i++) {
        if (LampColour[i].a <= 0.0) continue;
        add_blade_lamp(LampAt[i], LampColour[i], Beside[0][i], Hides[0][i], p_at, p_normal, b_lamps, b_all, b_fill, b_fires, b_aside, b_back);
    }
    for (int i = 0; i < 4; i++) {
        if (LampColour[i + 4].a <= 0.0) break;
        add_blade_lamp(LampAt[i + 4], LampColour[i + 4], Beside[1][i], Hides[1][i], p_at, p_normal, b_lamps, b_all, b_fill, b_fires, b_aside, b_back);
    }
    vec2 much = key_on(p_normal);
    vec3 air = around(1.0), whole = key_there() * (much.x + much.y);
    vec2 share = FromFires / (b_fires + kNoSide);
    vec2 gives = 1.0 - share * b_aside + share * b_back;
    b_lamps -= b_fill * (1.0 - gives.x);
    return with_lamps(air * gives.x + whole * gives.y, b_lamps, b_all);
}
// Light through a gap (RoomWindow::kGap) onto blades, without duplicating sun_at().
vec3 gap_sun(vec3 win_at) {
    vec3 all = vec3(0.0);
    vec2 on = win_at.xy + SunFall.xy * win_at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 way = on - PaneAt[i].xy, place = vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw));
        float fallen = PaneAt[i].z + place.y * PaneAt[i].w - win_at.z, grown = 1.0 + SunFall.z * max(fallen, 0.0);
        if (fallen < 0.5) continue;
        all += vec3(through_gap(place / grown, Pane.yz, fallen, win_at.z));
    }
    if (all.r + all.b > 0.0) all *= past_walls(win_at, SunFall.xy);
    return all * Sun;
}
// Unifies water reflections (mode 0, formerly panes_in) and polished-floor reflections (mode 1, formerly windows_in_floor) around one pane_lit() loop.
// Called after light_up() so neither water_panes nor floor_panes stays live across light_up(): holding extra values across light_up() pushes register pressure
// over 256 GRFs on Intel Arc and costs ~2-3% at run time. Keep sun_at() before light_up() and reflections/light_lines after it.
vec3 reflected_panes(int mode, vec3 win_at, vec2 win_slope, float win_film) {
    vec3 all = vec3(0.0);
    float up = EyeAt.z - win_at.z;
    if (mode == 0) win_slope *= 1.0 + 1.5 * lies;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        asked = float(i);
        vec2 p_place = vec2(0.0);
        float p_soft = 0.0;
        vec3 weight = vec3(1.0);
        bool eval_pane = false;
        if (mode == 0) {
            vec2 window = PaneAt[i].xy - SunFall.xy * PaneAt[i].z, eye = EyeAt.xy - window, along = normalize(eye);
            float high = PaneAt[i].z - win_at.z, sum = high + up;
            vec2 way = win_at.xy - window - eye * (high / sum);
            float down = dot(way, along) * sum * sum / (length(eye) * up), aside = dot(way, vec2(along.y, -along.x)) * sum / up;
            vec2 place = vec2(aside + win_slope.x * 12.0, (win_slope.y * 20.0 - down) * 0.62);
            vec3 seen = mix(SeenTop, SeenFoot, clamp(0.5 + 0.5 * place.y / Pane.z, 0.0, 1.0));
            if (Others.a > 0.0) {
                all += seen * (mix(vec3(1.0), Others.rgb, Others.a) * (0.5 * gleam_in(place, win_at.xy)));
                continue;
            }
            p_place = place; p_soft = 0.7 + 0.9 * lies; weight = seen; eval_pane = true;
        } else {
            vec3 hit = thrown_back(PaneAt[i], PaneTurn[i], win_at);
            float soft = mix(1.5, 0.7, win_film) + mix(0.045, 0.020, win_film) * hit.z;
            vec2 place = hit.xy + win_slope * (2.0 * hit.z), over = abs(place) - vec2(furthest(), Pane.z);
            if (hit.z > 0.0 && max(over.x, over.y) < soft) {
                p_place = place; p_soft = soft; eval_pane = true;
            }
        }
        if (eval_pane) all += weight * pane_lit(p_place, p_soft, -1.0, mode == 0);
    }
    if (mode == 1) {
        vec3 sky = Sun / max(max(Sun.r, max(Sun.g, Sun.b)), 0.001);
        return all * mix(sky, vec3(1.0), 0.40) * 0.78;  // of the panes, which are paler than what falls through them
    }
    return all;
}
void main() {
    if (Parapet > 0.0 && world.y > Parapet) discard;
#ifdef AROUND
    find_shown();
#endif
    float fades = out_of_pit();
    if (fades <= 0.0) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    if (is_steel(family)) {
        gl_FragColor = blade(blade_dull(world, face));
        if (Pane.x == 14.0 && Pane.w > 0.0) gl_FragColor.rgb += gap_sun(world) * (0.12 * gl_FragColor.a * shade.y);
        return;
    }
    // The stones of walls have one colour each.
    bool roof = drawn.z > 0.5, plain = drawn.w > 1.5;
    vec4 made = matter, woven = weave;
    float off = 99.0;
    float soil = 0.0;
    if (is_trodden()) {
        // Its edge is frayed as far as blades reach. On its other side there is soil between them.
        float blades = turf_at(world.xy / 72.0).b - 0.60;
        off = from_way();
        off += blades * 7.0 * smoothstep(6.0, 1.0, abs(off));
        soil = off > 0.0 ? 0.75 * smoothstep(9.0, 0.5, off) * smoothstep(0.08, -0.16, blades) : 0.0;
        if (off > 0.0) {
            made = vec4(0.06, 0.24, 0.0, 0.90);  // grass (matter.h)
            woven = vec4(0.0, 0.0, 0.08, 0.0);
        }
    }
    // The skin of the ground says how much it shines instead of where the picture is read, and what has light of its own (GroundPainter::take_skin).
    float ground = step(9.0, made.w);
    vec3 normal = normalize(face);
    float level = smoothstep(0.85, 0.97, normal.z);
    float own_form = 0.0;  // whether it is a body that lies in the ground (ground_bodies.h)
#ifdef AROUND
    own_form = step(0.5, CloseBy.w);
    level = max(level, own_form);
    // Far away the side of such a stone is as small as a pixel, and would only sparkle while somebody walks.
    normal = normalize(mix(normal, vec3(0.0, 0.0, 1.0), own_form * 0.75 * smoothstep(140.0, 380.0, distance(EyeAt, world))));
#endif
    // Whoever looks into water sees what lies below it, somewhere else than on a dry floor. The steps of a wall stand in it and are none.
    vec4 shore = Wet.x > 0.0 && !plain ? texture2D(Water, OnWater.xy + world.xy * OnWater.zw) : vec4(0.0);
    float water = shore.r * level;
    vec2 middle = vec2(0.0), from = HasTrodden > 0.0 && off < 90.0 ? trodden(off, middle) : at.xy, where = from;
    if (Wet.x > 0.0 && !plain && shore.b < 0.03 && Ground.a <= 0.0) {
        lies = 1.0;
        hollow = shore.r * 5.0 - 1.0;
        thin = clamp(length(EyeAt - world) / 370.0, 0.10, 1.0);
        water = smoothstep(0.0, 0.10 * thin, hollow) * level;
    }
    if (water > 0.01) from += look_into(shore) * (lies > 0.5 ? level : water);
    if (water > 0.01 && Soaked.y > 0.0) {
        vec2 drops = rings(world.xy, Wet.z) * Soaked.y;
        ringed += drops * 0.7;
        lean += drops * 0.35;
    }
#ifdef AROUND
    float near = close_there(EyeAt, world);
    vec4 fine = near > 0.0 ? close_at(vec3(world.xy, world.z - Screen.w), normal) : kNothingClose;
    from += fine.rg * (CloseHue.a * near * smoothstep(0.965, 0.995, shade.x));
#endif
    where = plain ? its_pixel() : mix(read_skin(from), from, ground);
    if (HasTrodden > 0.0 && off > 0.0 && off < 90.0) where = middle;
    float moves = ground * step(skin.r, 0.42), ember = ground * clamp((0.47 - skin.g) * 2.4, 0.0, 1.0), loose = ground * (1.0 - moves) * clamp((0.6 - skin.r) * 7.1, 0.0, 1.0);
    if (moves > 0.5) {
        // A floor that moves: 0 up, 1 down, 2 to the left, 3 to the right. What it shows comes again after eight pixels.
        float way = floor(skin.r * 10.0), on = way < 1.5 ? drawn.y : drawn.x;
        float gone = mod(on + (mod(way, 2.0) < 0.5 ? Moved : -Moved), 8.0) - mod(on, 8.0);
        read_skin(at.xy + (way < 1.5 ? vec2(0.0, gone) : vec2(gone, 0.0)));
    }
    vec4 pixel = picture(roof, where);
    if (HasTrodden > 0.0 && soil > 0.0) pixel.rgb = mix(pixel.rgb, flat_at(at.xy).rgb, soil) * (1.0 - 3.0 * soil * (0.75 - soil));  // dark where one ends and the other begins
    if (HasTrodden > 0.0 && abs(off) < kSoftEdge) pixel.rgb = mix(flat_at(off > 0.0 ? at.xy : middle).rgb, pixel.rgb, 0.5 + 0.5 * smoothstep(0.0, kSoftEdge, abs(off)));
    float there = smoothstep(0.0, 0.35, shade.y) * pixel.a * (1.0 - Gone);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    // Cliffs have no picture of their own.
    bool cliff = roof && Roof.x < 0.0;
    // Above its drawing a wall of a closed room shows the last row of that everywhere (closed_walls.h). So it has one colour, and no skin but that of its plaster.
    bool more = false;
#ifdef AROUND
    more = Vault.w > 0.0 && !roof && !plain && shade.x > 0.995 && level < 0.5;
#endif
    bool skinned = !cliff && !plain && !more;
    float sunk = !skinned ? 0.0 : depth_there() * (1.0 - ground);
    vec2 own = clamp((skin.rg - 0.6) * 2.5, 0.0, 1.0);
    own.x = mix(own.x, 0.5, moves);
    vec3 colour = pixel.rgb * (skinned ? skin.a * 2.0 : 1.0) * (HasTrodden > 0.0 && off < 90.0 ? edge_shade(off) : 1.0);
#ifdef AROUND
    if (plain && !roof) colour *= left_above(world);
#endif
    float time = Wet.z, moon = moonlight(world.xy);
    // What stands still keeps from this place, and what moves. That lies on the floor, which may rise and fall as sand does. Only what is steep and the tops of
    // walls have what their light would go on to.
    float high = max(world.z - Screen.w, 0.0), over = roof ? high : high * (1.0 - smoothstep(0.3, 0.6, normal.z));
    // Where the long shadow of a low sun ends, light comes back so close above the ground that every wave of sand and every flat stone would stick out of it.
    float own_height = (roof ? 1.5 : -min(high, 3.0) * smoothstep(0.5, 0.8, normal.z)) * LowSun.x;
#ifdef AROUND
    // What has a body there lies higher still on such a wave. That is ground as well, and as dark as the floor below at every hour.
    own_height = mix(own_height, -high, own_form);
#endif
    vec2 reach = still_over(world.xy, high, own_height);
    bool above = roof && high > 2.0;
#ifdef AROUND
    if (Faint.x > 0.0) reach = mix(reach, vec2(1.0), faint_there(world.xy));
    // The cornice of a closed room lies far over what touches the floor below it.
    above = above || (plain && Vault.w > 0.0 && high > 14.0);
#endif
    vec4 dark = texture2D(Shadow, at.zw + Fall * over * OnFloor.zw) * vec4(vec3(above ? 0.0 : smoothstep(0.0, 0.3, normal.z)), 1.0);
    if (!roof && normal.z < 0.5) {
        if (Night.z > 0.0) dark.gb = vec2(climbing(LampAt[0], LampAt[2]).g, climbing(LampAt[1], LampAt[3]).b);
        // What is steep has as much light as the floor before it, about.
        if (Between.x > 0.0) moon = mix(1.0, moonlight(world.xy + face.xy * 9.0), 0.55);
    }
    float storms = step(0.001, Night.z);  // storm_shade.h
    if (storms < 0.5 && (roof ? high > 2.0 : dark.a > 0.0 && over > 1.0)) {
        // Whoever throws it stands between this place and its light. Then the floor right below is dark as well, and nobody has a shadow on what is over him.
        vec4 below = texture2D(Shadow, at.zw);
        dark.a = min(dark.a, below.a);
        if (roof) dark.r = mark_on_top(below.r) * smoothstep(0.3, 0.6, normal.z);
    }
    sunned = 1.0 - SunFall.w * (1.0 - reach.x * (1.0 - dark.a));
    // The fish cuts off light from the glass roof as well. Use its soft outline on the shadow map. Lamps still reach the carpet.
    if (Swimming.z > 0.0 && dark.a > 0.0) {
        float near = 1.0 - smoothstep(0.7, 1.1, distance(world.xy, Swimming.xy) / Swimming.w);
        sunned *= 1.0 - 0.67 * Swimming.z * near * dark.a;
    }
    find_sky(normal.z, reach.y);
    dark.r *= 1.0 - 0.35 * dark.a * (1.0 - storms);  // where somebody stands both are one shadow
    float open = shade.x * reach.y * (1.0 - 0.25 * storms * dark.r), key = mix(open, 1.0, 0.5);
    // Black does not shine: a hole, or the lines around things.
    float gloss = made.x * smoothstep(0.02, 0.14, max(pixel.r, max(pixel.g, pixel.b))), sharpness = made.y, metal = max(made.z, 0.0);
    gloss = mix(gloss, own.x, ground);
    sharpness = mix(sharpness, 0.12 + 0.72 * own.x, ground);
    metal = mix(metal, own.y, ground);
    ridge = ground * step(0.49, skin.g) * clamp((0.6 - skin.g) * 10.0, 0.0, 1.0);
    vec2 slope = more ? vec2(0.0) : slope_there * (made.w - 10.0 * ground), print = vec2(0.0);
#ifdef AROUND
    // It has the form that is painted, too, and needs only half of that.
    slope = slope * (1.0 - 0.5 * own_form) + fine.rg * (CloseBy.y * near);
    colour *= close_on(fine, near) * max(CloseBy.w, 1.0);
    gloss *= 1.0 - own_form * (1.0 - 0.7 * smoothstep(0.55, 0.95, normal.z));  // Weather has made it dull, and most of all its rim.
#endif
    // Turf is higher than mud, and bends down to it.
    vec2 bends = off < 4.0 && off > -0.5 ? face.xy * (0.55 * smoothstep(-0.5, 0.8, off) * smoothstep(4.0, 1.0, off) / max(length(face.xy), 0.02)) : vec2(0.0);
    if (roof) {
        // Tops of walls are of worn stone, lighter along their edges. Wood shines less.
        slope = cliff ? vec2(0.0) : slope_there * 0.8;
        gloss = is_beam() ? 0.03 : is_edge() ? 0.42 : 0.16;
        sharpness = is_edge() ? 0.50 : 0.35;
        metal = 0.0;
        woven = vec4(0.40, 0.0, 0.0, 0.0);
        if (!is_rock(roof)) colour *= (1.0 + 0.45 * (1.0 - level) * smoothstep(0.3, 0.6, normal.z)) * (cliff ? 1.0 : left_there(open));
    }
    // A wall that turns away ends as a line. Its picture would only flicker there.
    if (!plain) colour = min(colour, 0.10 + own_form + step(0.6, normal.z) + smoothstep(0.02, 0.09, dot(normal, normalize(EyeAt - world))));
    float grain = 0.0;
    if (plain) {
        vec2 up = is_edge() ? vec2(is_pale()) : vec2(normal.z, comes_there(high, shade.x));  // before a chip in it looks up as well
        slope = work_stone(roof && !is_ledge(), made.w, weave.yw, colour, normal, open);
        up.y *= 1.0 - 0.6 * weave.y;  // paint does not get as pale as stone
        if (!roof) colour *= into_the_deep(shade.x);
        if (Roof.x >= 0.0 && !is_top()) colour = from_above(colour, up.x, up.y * whole * (1.0 - Swept));
        gloss = mix(gloss * stands, 0.55 + 0.15 * Rough, rubbed);
        sharpness = mix(sharpness + 0.18 * Rough, 0.50 + 0.10 * Rough, rubbed);
        if (in_snow()) {
            float lies = snow_on(roof, 0.45 * (noise(world.xy / 80.0).g - 0.5));
            colour = mix(colour, kSnowOnStone, lies);
            slope *= 1.0 - 0.8 * lies;
        }
    } else if (more) {
        vec2 on = on_face(world, normal);
        vec3 strokes = trowelled(on, length(world - EyeAt));
        slope = slope_on(normal, strokes.xy);
        grain = 0.35 * dot(grain_at(on / 64.0) - 0.5, woven) + strokes.z;
    } else if (ground < 0.5) grain = 0.35 * dot(grain_at(vec2(drawn.x, -drawn.y) / 64.0) - 0.5, woven);
#ifdef AROUND
    float near_wall = skinned && level < 0.5 && ground < 0.5 ? close_by(length(world - EyeAt)) : 0.0;
    if (near_wall > 0.0) {
        // What the drawing has on a wall is soft there as well.
        vec2 spot = on_face(world, normal);
        if (max(woven.x - 0.2, woven.z - 0.45) > 0.0) {
            vec4 finer = worked_stone(spot * 2.6 + 17.0) * near_wall;
            slope += slope_on(normal, finer.xy) * (0.5 * matter.w);
            colour *= 1.0 + 0.55 * finer.z;
        } else {
            grain += 0.35 * near_wall * dot(grain_at(spot / 15.0) - 0.5, woven);
        }
    }
#endif
    key = let_through(key, world.xy, time) * moon;
    bool top = !cliff && is_top();
    // What one sees of a window on something thick is its gleam (panes_in). With its panes its light would lie there as a second window beside that, so it is a faint soft field.
    float thick = lies > 0.5 && Ground.a < 0.0 ? water : 0.0;
    if (top) key *= 0.55 - 0.30 * level;
    else {
        // A cleft has no glass to mirror. Its light scatters through the moving water before it reaches the bed.
        bool scatters = water > 0.0 && Pane.x == CLEFT_STYLE;
        float strong = max(max(Sun.r, max(Sun.g, Sun.b)) * 1.25, 1.0), taken = lies * water * body;
        vec2 shift = scatters ? bent + lean * 14.0 : calm * water;
        float soft = scatters ? 9.0 : mix(sharp_on(normal), 4.5, thick) + taken * min(strong - 1.0, 1.0);
        sunny = sun_at(world + vec3(shift, 0.0), soft);
        if (scatters) sunny *= 0.085;
        else {
            // Light through an opening is twice as strong as the day in a window. Deep water takes most of that in.
            sunny = on_warm(sunny, colour) * (1.0 - 0.92 * Settled * (1.0 - reach.x * (1.0 - dark.a))) * mix(open, 1.0, 0.6) * (1.0 - 0.84 * thick) * mix(1.0, pow(strong, -0.9), taken);
            daylight = by_windows;
            if (sunny.r + sunny.g > 0.004 || daylight.x > 0.2 * Sun.g) {
                // Whatever stands in the light of a window takes its piece out of that. As above, who moves there only does so where the floor right below lacks it as well.
                float moving = over > 1.0 ? min(texture2D(Shadow, at.zw).g, texture2D(Shadow, at.zw + SunFall.xy * over * OnFloor.zw).g) : dark.g;
                float comes = comes_in(world.xy + face.xy * 1.5, high + min(high, 1.5)) * (1.0 - moving * (1.0 - storms));
                sunny *= comes;
                daylight.x *= comes;
            }
        }
    }
    if (Pane.x == 14.0 && Pane.w > 0.0) {
        // A foot sinks less into the weave than the sand (GroundStyle::keeps). The whole nap takes the sun, but only the crests of the sand do.
        if (loose > 0.1) sunny *= loose < 0.5 ? vec3(0.38, 0.26, 0.22) : vec3(smoothstep(0.475, 0.65, skin.b));
        float wine = max(1.0 - open, max(dark.r, dark.a));
        colour = in_wine(colour, smoothstep(0.15, 0.85, wine));
    }
    dark.gb *= storms;  // From here on these are the lamps of a storm.
    float net = 0.0;
    // It would lie over the lines of a floor that moves.
    if (Nets > 0.0 && !top && moves < 0.5) {
        net = net_at(level > 0.5 ? world.xy : vec2(abs(normal.y) > abs(normal.x) ? world.x : world.y, world.z) * 0.72);
        float bare = level * Nets * (1.0 - 0.8 * loose) * (0.25 + 0.75 * reach.x * (1.0 - dark.a));  // cloth swallows it, and it is a part of the main light
        key *= 1.0 + (1.5 * net - 0.35) * bare;
        sunny *= 1.0 + (1.2 * net - 0.30) * bare;
        net *= (1.0 - level) * Nets * 0.55;
    }

    // Short grass, blade over blade. Wind combs it: blades that lean show their light side.
    float other = max(colour.r, colour.b), grass = level * smoothstep(0.05, 0.16, colour.g - other) * smoothstep(1.15, 1.35, colour.g / (other + 0.03));
    // A green plate on the stage is lit glass. It has no blades, however green it gets.
    vec2 on_plates = step(Plates.xy, world.xy) * step(world.xy, Plates.zw);
    grass *= 1.0 - on_plates.x * on_plates.y;
    // Green stones are none, nor is the moss on them. On a cliff all is grass, however dark.
    grass = cliff ? (plain || in_snow() ? 0.0 : level) : grass * step(woven.x, 0.2) * (1.0 - ground);
    float tips = 0.0;
    if (cliff && !plain && in_snow()) {
        // There nobody has walked on the snow, and the wind has made long waves of it.
        vec4 broad = noise(world.xy / 210.0), narrow = noise(world.xy / 58.0);
        slope = level * (vec2(0.08, 0.14) * ((0.2 + broad.g) * sin(world.x * 0.09 + world.y * 0.17 + 7.0 * broad.r)) + (narrow.rg - 0.5) * 0.22);
        colour *= 1.0 + level * 0.10 * (narrow.a - 0.5);
    }
    if (grass > 0.0) {
        float blow = gust(world.xy, time) * Ways.y, broad = noise(world.xy / 300.0).r - 0.5;
        vec4 blade = turf_at((world.xy + vec2(blow * 1.1 * sin(time * 0.11 + world.y * 0.25), 0.0)) / 72.0);
        slope = mix(slope, (blade.rg * 2.0 - 1.0) * (0.50 - 0.20 * Night.z) + kDownwind * (0.33 * blow), grass) + bends;
        colour *= 1.0 + grass * ((blade.b - 0.60) * 0.42 + (blade.a - 0.5) * 0.10 + 0.16 * blow);
        colour *= 1.0 + grass * broad * vec3(0.50, 0.18, -0.25);
        tips = grass * (blade.b - 0.60) * 1.6;
        // A little darker than the blades that stand on it here and there (meadow_builder.h)
        colour *= 1.0 - 0.14 * grass;
    }
    // Gold in the floor stays half as golden as it is, like all gold (tones.h), and what glows has its own colour. A floor that moves is the same steel
    // in every area.
    colour = mix(toned(colour, family.xyz), colour, max(max(ember, moves), 0.5 * own.y * ground));
    // This view has painted the tops of walls and the stones around a lower floor and down in a pit.
    if (roof && !cliff) {
        vec3 seen = shown_further(world.xy, further_away(), seen_from(normal));
        colour *= seen;
        gloss *= max(seen.r, max(seen.g, seen.b));
    }

    // Rain runs off what is steep, and little of it gets through the crowns.
    float soaked = Night.z + Soaked.x;
    if (soaked > 0.0) soak(soaked * (0.40 + 0.60 * level) * (0.50 + 0.50 * open) * (1.0 - 0.45 * grass), colour, gloss, sharpness);
    gloss *= 1.0 - 0.70 * grass * soaked;

    float hidden = 0.0;  // how much of the sky something hides in water
    float pool = 0.0, damp = 0.0, seen = 1.0, glow = 0.0, glitter = 0.0, grazing = 0.0, shows = 0.0, strikes = 0.0, flash = clamp(Night.x - 4.0, 0.0, 1.0);
    if (lies > 0.5 || water > 0.01) {
        float free_uneven = 0.0, free_thick = 0.0;
        vec3 pour_below = lies > 0.5 ? lay_free_before(level, sunk, water, colour, slope, gloss, sharpness, free_uneven, free_thick) : colour;
        if (water > 0.01) {
            vec3 sea = pour(lies > 0.5 ? vec4(0.0) : shore, pour_below);
            if (Wet.w < 1.0) {
                float raw_seen = seen_there();
                // Floors are darker than it in the game's picture, and a film is as light as the floor below it.
                seen = lies > 0.5 ? min(raw_seen * mix(2.4, 1.0, body), 1.1) : raw_seen;
            }
            if (lies > 0.5) {
                lay_free_after(sea, water, free_uneven, free_thick, seen, colour, slope, gloss, sharpness);
            } else {
                colour = mix(colour, sea * mix(1.0, seen, surface), water);
                water *= surface;
                slope = mix(slope * surface, lean, water);
                gloss *= 1.0 - water;
                sharpness = mix(sharpness, 0.80, water);
            }
        }
        if (lies > 0.5 && Ground.a < 0.0) sunk *= 1.0 - water;
        metal *= 1.0 - water;
        grain *= 1.0 - water;
    } else if (Wet.x > 0.0) {
        glow = lay_edge(shore, level, colour, gloss);
    }

    // Rain collects on bare ground, not on grass. Around it the ground is dark and shines a little. In it one sees the sky.
    if (Ways.z > 0.0) {
        float deep = puddle_at(world.xy);
        float bare = level * Ways.z * (1.0 - grass) * (1.0 - smoothstep(0.02, 0.07, colour.g - max(colour.r, colour.b))) * (1.0 - water);
        if (bare > 0.0) lay_mud(deep, bare, colour, slope, gloss, sharpness);
        // The prints of feet fill with it. They lie where they are, whatever picture the ground has there.
        vec4 foot = print_at((world.xy - Flat.xy) / (FlatSize + 0.5));
        print = (foot.rg * 2.0 - 1.0) * (level * (1.0 - grass));
        slope += print * (made.w - 10.0 * ground);
        deep = max(deep, 0.40 + 0.22 * (1.0 - foot.a));
        damp = smoothstep(0.42, 0.58, deep) * bare;
        pool = smoothstep(0.565, 0.585, deep) * bare;
        vec2 drops = max(pool, water) > 0.0 ? rings(world.xy, time) : vec2(0.0);
        float cloud = smoothstep(0.30, 0.72, noise((world.xy + slope * 2.0) / vec2(150.0, 80.0) + vec2(time * 0.0004, 0.0)).g);
        drops *= mix(1.0, 0.75 + 0.75 * cloud, pool);
        // Whoever looks along the ground sees the sky far away in it, where it is bright, and a little of that on all wet earth.
        float along = 1.0 - normalize(EyeAt - world).z;
        grazing = smoothstep(0.42, 0.74, along);
        // Lightning is in all of it, but not in what the game's own camera sees.
        strikes = flash * smoothstep(0.35, 0.50, along);
        shows = max(pool, 0.60 * bare * max(grazing, strikes));
        cloud = mix(cloud, 1.0, 0.85 * grazing);
        if (water > 0.0) {
            // It boils, and shows the sky as well.
            drops += rings(world.xy * 1.7 + 47.0, time) * 1.2;
            colour = mix(colour, mix(vec3(0.03, 0.06, 0.09), vec3(0.30, 0.42, 0.50), cloud * cloud), water * 0.6);
        }
        colour *= 1.0 - 0.42 * damp;
        colour = mix(colour, colour * 0.55 + mix(vec3(0.05, 0.09, 0.12), vec3(0.34, 0.48, 0.56), clamp(cloud * cloud - dot(drops, vec2(0.45, 0.90)), 0.0, 1.4)), shows * 0.85) * (1.0 - 0.5 * Burst.a * pool);
        // A thin light line where its surface bends up to the ground
        float bend = deep;
#ifdef AROUND
        // An eye behind the player is close to it, and there it would be as wide as a finger.
        bend = 0.576 + (deep - 0.576) / clamp(length(EyeAt - world) / 370.0, 0.10, 1.0);
#endif
        colour += vec3(0.20, 0.27, 0.31) * (smoothstep(0.558, 0.572, bend) * (1.0 - smoothstep(0.578, 0.596, bend)) * bare);
        slope = mix(slope, waves(world.xy, time) * 0.05 + drops * 0.6, pool);
        slope += drops * (0.6 * water);
        float bright = -dot(drops, vec2(0.45, 0.90));  // the side of a ring that shows the sky
        colour = colour * (1.0 + min(bright, 0.0) * 0.6 * water) + vec3(0.34, 0.48, 0.58) * (max(bright, 0.0) * water);
        gloss = mix((gloss + 0.30 * damp) * (1.0 - 0.75 * smoothstep(3.0, 0.3, abs(off))), 0.90, pool);  // the rim of a way is drier
        sharpness = mix(max(sharpness, 0.35 + 0.25 * damp), 0.85, pool);
        grain *= 1.0 - pool;
        damp = max(damp, bare * flash);
    } else if (Ways.z < 0.0 && ground > 0.5) {
        // Feet sink into sand, dust and carpets, but not into a stone that looks out of them.
        vec4 foot = print_at((at.xy - Flat.zw) / (FlatSize + 0.5));
        loose *= level * (1.0 - water);
        print = (foot.rg * 2.0 - 1.0) * (1.7 * loose);
        slope += print;
        // As in all sand the side away from the light is darker by itself (ground_looks.cpp).
        colour *= 1.0 - 0.14 * (1.0 - foot.a) * loose + 0.17 * dot(print, vec2(-0.93, 0.37));
        if (Ways.z < -1.5) {
            // Down there snow is as blue as all of its shade, and some crystals throw the sun at us. Which ones they are depends on where one stands.
            colour *= mix(vec3(1.0), vec3(0.60, 0.70, 0.90), smoothstep(0.28, 0.60, 1.0 - foot.a) * loose);
            vec4 crystals = noise(world.xy / 110.0);
            glitter = loose * smoothstep(0.91, 0.98, crystals.a) * smoothstep(0.17, 0.03, abs(fract(crystals.r * 6.0 + dot(EyeAt.xy, vec2(0.013, 0.021))) - 0.5));
        }
    }

    if (Soaked.x > 0.0 && lies < 0.5) {
        pool = rained(cliff ? 0.0 : level * (1.0 - grass) * (1.0 - water), sunk, time, colour, slope, gloss, sharpness);
        sunk *= 1.0 - pool;
        grain *= 1.0 - pool;
    }

    // What stands on it is seen in water, in puddles, a little in wet earth, and in polished floors. In lightning all wet earth shines like
    // water, and what stands before the sky is black in it.
    float stirred = max(water, pool), still = max(max(pool * (0.55 + 0.20 * Night.y), damp * (0.14 + 0.40 * max(flash, Burst.a))), Wet.y * level * smoothstep(0.55, 0.85, gloss) * (1.0 - sunk));
    // How smooth a polished floor is here, and whether rain lies on it
    float even = ground * level * (1.0 - stirred) * smoothstep(0.40, 0.90, own.x) * step(0.001, Polish.x + Polish.y), film = Polish.w * even * smoothstep(0.93, 0.99, own.x), behind = 0.0;
    vec2 stirs = film > 0.0 ? rings_of_drips(world.xy, time) * (0.35 * film) : vec2(0.0);  // all stones of such a floor lie level, but not that
    slope += stirs;
    // A joint only dims the glow of a flame a little, and whoever stands before that is seen in it too, or his picture would have bright lines.
    float glows = ground * level * (1.0 - stirred) * smoothstep(0.05, 0.55, own.x) * step(0.001, Polish.y);
    still = max(still, Polish.x * max(even, 0.6 * glows) * (1.0 + 0.5 * film));
    float before = 0.0;  // how much of the sky it hides there
    vec3 shines = vec3(0.0);
    vec4 walls = vec4(0.0);
    if (still > 0.0) {
        vec2 on = gl_FragCoord.xy * Screen.xy + slope * (0.004 + 0.012 * stirred);
        vec4 mirrored = mirror_at(on);
        // Seen along the ground trees would hide all of the sky in it, and the way be lost.
        float hides = 1.0 - min(1.5 * grazing, 0.85);
        still = max(still * hides, damp * 0.42 * mirrored.b) * (1.0 - 0.6 * dark.r * (1.0 - storms));  // where it touches the floor one sees its dark lower side
        before = mirrored.a * (1.0 - mirrored.b) * (pool * hides);
        hidden = behind = mirrored.a;
        if (even > 0.0) walls = walls_at(on) * (Polish.x * even * (1.0 - mirrored.a));
        float own = shines_there(mirrored);
        shines = mirrored.rgb * (still * own);
#ifdef HDR
        shines = min(shines, 0.6);  // The sparks themselves are brighter.
#endif
#ifdef AROUND
        // The dark walls of a closed room are in all of its floor. That would be black with them, so only what is bright hides it.
        if (Vault.w > 0.0) mirrored.a *= smoothstep(0.02, 0.40, max(mirrored.r, max(mirrored.g, mirrored.b)));
#endif
        colour = colour * (1.0 - mirrored.a * still) + mirrored.rgb * mix(vec3(1.0), vec3(0.70, 0.90, 1.05), stirred) * still * (1.0 - own);
    }

    find_whole(normal);
    normal = tilted(normal, slope);
    gloss *= (1.0 - sunk) * (1.0 + grain * 2.0);
    float steep = 1.0 - level;
    // A wall has what the floor before its foot throws back, and what stands between that and a lamp keeps its light from here, too. Its own ledges do not, or their edges would
    // go in and out of the light with every beat of a flame. Tops of walls have some light of every lamp, and a little of what a wall has more than a floor.
    vec2 out_there = face.xy * OnFloor.zw, ahead = out_there * (steep / max(length(face.xy), 0.1));
    see_walls(at.zw + out_there * ((2.0 + 0.16 * high) / max(length(face.xy), 0.25)), at.zw + ahead * (7.0 + 0.32 * high), top ? 60.0 : high + (roof ? level * clamp(6.0 * high - 12.0, 0.0, 24.0) : 0.0));
    raised = mix(1.0, raised, top ? max(steep, 0.2) : steep);
    vec3 glow_there = from_lava(world, rock_of_pit()) * (0.35 + 0.65 * open), hot = vec3(0.0), red = vec3(1.0);
    if (Taken.a > 0.0) {
        // What stands upright has it from the side to which it looks. The walls of a pit have the glow of its lava, most at their foot, and see less of all else. Rock that falls
        // away to it below the floor (lava_banks.h) has it from all sides, also on its level places, and is as red there as the game has painted it.
        bool stands = steep > 0.5;
        upright = steep;
        // The highest of those stones lie a little over that floor, and are of the same rock.
        float sunken = 1.0 - (is_row() ? smoothstep(-19.5, -17.5, world.z) : smoothstep(-24.0, -22.5, world.z)), gets = max(steep, 0.7 * sunken);
        float burnt = min(glow_there.r * 0.6, 1.0), pit = burnt * gets * Taken.a;
        float side = stands ? side_of(face.xy) : 0.0;
        vec3 back = returned_on(stands ? at.zw + ahead * (7.0 + 0.32 * high) : at.zw, side) * (stands ? returned_up(high) * (side == 2.0 ? 0.80 : 1.0) : returned_level(high));
        back *= (1.0 - 0.9 * smoothstep(0.1, 0.4, -face.y)) * mix(vec3(1.0), vec3(1.0, 0.5, 0.5), sunken * burnt);
        lacks = max(steep, 1.0 - returned_level(high)) * lacking(back);
        if (plain) most_tint = mix(most_tint, 0.01, weave.w);  // Pale plaster would be pink beside a red cloth, and nobody has painted it so.
        if (stands) comes_back = back, paint = colour;
        else thrown.rgb += back;
        // Only close to it the rock glows as well.
        float low = low_in_pit(world.z);
        hot = kRedAir * (pit * (0.40 + 1.05 * low));
        red = mix(vec3(1.0), burnt_rock(glow_there, world.z), max(steep, sunken));
        thrown.a *= 1.0 - 0.75 * pit;
        // Then rock is only red where lava lights it: on its edge, as the game has painted it, and hardly any more where it looks away from it.
        glow_there *= mix(0.10 * burnt, 0.33, gets) * Taken.a + 1.0 - Taken.a;
    }
    // What stands close by keeps much of it from a corner. Lamps are about as high as the tops of walls, so these get little of their light, and their edges some more.
    cornered = mix(1.0, reach.y, 0.55) * (top ? 0.65 - 0.30 * level : 1.0);
    vec3 sun = Key * (key * sunned);
    light_up(world, normal, open * (1.0 - 0.30 * storms * dark.a) * (1.0 - 0.22 * sunk), key * (roof ? 1.0 : mix(1.0, moon_on(max(grass, pool)), level)), dark.gb, sharpness, 0.2);
    if (Night.z > 0.0 && !roof) dull = dappled(dull, Key * (max(dot(normal, KeyFrom), 0.0) * mix(open, 1.0, 0.5)), world.xy, sunned, through_crowns(world.xy, tips) * level * (1.0 - pool) * spot_on(grass));
    bool is_puddle = lies > 0.5 && Ground.a >= 0.0;  // and nothing thick
    // The net on a bed is a part of the light that falls straight on it: of the sun, a lamp or a window.
    if (water > 0.0) {
        float straight = dot(with_lamps(vec3(0.0), by_lamps, all_lamps) + sun * 0.8 + sunlit, vec3(1.0));
        if (lies > 0.5) lines *= smoothstep(0.2, 1.6, straight);
        colour *= 1.0 + lines * water * clamp(straight / max(dot(dull, vec3(1.0)), 0.01), 0.0, 1.0);
    }
    // It is brightest close to the water.
    dull += Key * (net * (1.0 - 0.6 * smoothstep(6.0, 40.0, world.z - Screen.w)));
    dull *= 1.0 + grain * 1.5;
    dull += glow_there;
    float from_far = 0.0;
    if (Night.z > 0.0) {
        // A puddle shows the sky, which is as bright in the shade of a tree, and all of it is in lightning.
        from_far = smoothstep(80.0, 260.0, EyeAt.z);
        dull = max(dull, vec3(0.80, 0.92, 1.05) * (shows * (1.0 + (0.35 + 0.40 * from_far) * grazing + 0.8 * strikes) * max(min(Night.y * (1.0 + 2.4 * grazing), 1.0), Night.y))) + Burst.rgb * shows;
    }
    // Share one light_lines() call site across storm rain, wet stone, and indoor puddles.
    vec3 puddle_lines = vec3(0.0);
    bool ll0 = Night.z > 0.0, ll1 = Soaked.x * Soaked.z > 0.0, ll2 = water > 0.0 && is_puddle;
    for (int ll = 0; ll < 3; ll++) {
        if (ll == 0 && !ll0) continue;
        if (ll == 1 && !ll1) continue;
        if (ll == 2 && !ll2) break;
        vec2 sl = ll == 0 ? slope + (slope_there + print) * 0.4 : ll == 1 ? slope + slope_there * 0.4 : lean * 5.0;
        vec3 ln = light_lines(world, sl);
        if (ll == 0) {
            // Seen from far away wet grass shines nearly as much as a path, so the light of the torches leads to them.
            shine += ln * (Night.z * level * (0.42 - 0.30 * grass * (1.0 - 0.8 * grazing)) * (1.0 + 0.6 * grazing));
            // It keeps its colour, however bright it is. For a low eye lightning would make one white band of a whole path, and close to the ground so do
            // the torches: there puddles are still told from the mud around them.
            float most = 1.5 - max(0.75 * strikes, (1.0 - from_far) * (1.28 - 0.28 * pool));
            shine *= (1.0 - 0.85 * before) * most / max(max(shine.r, max(shine.g, shine.b)) * gloss * Strength.y, most);
        } else if (ll == 1) {
            // Wet stone draws the light of a window out into a line.
            shine += ln * (Soaked.x * Soaked.z * level * (0.34 - 0.24 * grass));
        } else {
            puddle_lines = ln;
        }
    }
    // In a dark room one only sees what a lamp has found.
    ember *= mix(smoothstep(0.02, 0.25, max(dull.r, max(dull.g, dull.b))), 1.0, Wet.w);
    dull = max(dull, vec3(max(max(Deep.a * water * body * (1.0 + 1.2 * depth), ember), burns(pixel.rgb) * step(0.75, dull.r) * (1.0 - water) * (1.0 - ground)) * 1.7)) + Shallow.rgb * glow;
    // Water stays blue beside a flame, and steel grey. The gold of that lies on its waves. Close to a lamp it does not get as pale as stone.
    float white = dot(dull, vec3(0.30, 0.59, 0.11));
    dull = mix(dull, vec3(white), max((Roof.x < 0.0 ? 0.65 : 0.85 + 0.10 * lies) * water * body, 0.70 * moves));
    if (Roof.x >= 0.0) dull /= 1.0 + (is_puddle ? 1.3 * max(white - 0.58, 0.0) : 0.45 * max(white - 0.70, 0.0)) * water * body;
    // Below somebody it is as dark under the strongest lamp, so this comes after all light has been limited. The place keeps the colour of the shade.
    vec3 below = 1.0 - (0.90 - 0.20 * Ambient / max(max(Ambient.r, max(Ambient.g, Ambient.b)), 0.01)) * (dark.r * (1.0 - Deep.a * water));
    if (dusted > 0.0 || has_edge()) colour *= beside_lamps(pixel.rgb * seen_light(), (1.0 + dusted) * (has_edge() ? max(left_there(shade.x), 0.01) : 1.0));
    if (plain) {
        // Stone shows a flame in the colour that its light has there, as in the lighter qualities. In that of the flame itself a worn edge would glow.
        vec3 hue = 0.3 + 0.7 * dull / max(brightest(dull), 0.01);
        shine = hue * (brightness(shine) / brightness(hue));
    }
    vec3 lit = with_glints(finished(warmed(colour, underfoot(family, colour, dull, level * max(ground, lies * smoothstep(-1.0, -0.5, hollow))) * (1.0 - water * body), dull), normal, gloss, metal), colour, gloss, metal);
    lit = (brighter(lit * red, 1.15, ember) + hot) * below * own_light(there);
#ifdef HDR
    lit = brighter(lit, 1.8, on_plates.x * on_plates.y * smoothstep(0.6, 1.0, max(pixel.r, max(pixel.g, pixel.b))));
#endif
    vec3 water_panes = vec3(0.0), floor_panes = vec3(0.0);
    bool want_wp = water > 0.0 && Roof.x >= 0.0 && Pane.w > 0.0 && Pane.x != CLEFT_STYLE;
    bool want_fp = max(even, glows) > 0.0 && Polish.z > 0.0 && Pane.w > 0.0;
    for (int rp = 0; rp < 2; rp++) {
        if (rp == 0 && !want_wp) continue;
        if (rp == 1 && !want_fp) break;
        vec3 r = reflected_panes(rp, world, rp == 0 ? lean : stirs, rp == 1 ? film : 0.0);
        if (rp == 0) { water_panes = r; if (!want_fp) break; }
        else floor_panes = r;
    }
    if (water > 0.0) {
        lit = on_water(lit, water, seen, sun, water_panes, shines);
        // On what lies free there is a long soft line below the strokes of a lamp.
        if (is_puddle) lit += puddle_lines * (0.13 * water * seen);
    }
    if (pool * Soaked.x > 0.0) {
        vec3 view = normalize(world - EyeAt);
        float cloud = smoothstep(0.30, 0.72, noise((world.xy + slope * 2.0) / vec2(150.0, 80.0) + vec2(time * 0.0004, 0.0)).g);
        lit += (sky_in_pool(reflect(view, normal)) * (InPools * (0.70 + 0.60 * cloud)) + stars_in(vec3(view.xy, -view.z), slope * 2.0, time) * (0.8 * Zenith.a)) * (pool * (1.0 - 0.85 * hidden) * (0.4 + 0.6 * open));
        // A thin line of light where its surface bends up to the stones
        lit += Horizon.rgb * (InPools * 0.7 * pool * (1.0 - pool) * (0.4 + 0.6 * open));
    }
    // They have their light already.
    lit = lit * (1.0 - 0.8 * walls.a) + walls.rgb;
    if (max(even, glows) > 0.0) lit += (1.0 - 0.5 * min(lit, 1.0)) * lies_in_floor(world, stirs, film, vec2(glows, even), floor_panes) * ((1.0 - behind) * (1.0 - 0.7 * dark.r));
    lit += (0.4 + 0.5 * Key) * (glitter * sunned);
    gl_FragColor = shown((from_above_wall(lit) + shines * 2.0) * (fades * shade.z), there);
#ifdef AROUND
    // The walls of a closed room lose themselves in the dark above the lamps.
    if (Vault.a > 0.0) gl_FragColor.rgb = mix(gl_FragColor.rgb, dark_at(gl_FragCoord.xy * Screen.xy) * there, lost_at(world));
#endif
}
)";

constexpr const char* kReliefPlain = R"(
#ifndef RELIEF_WALL
// Here only the drawing tells the red and ochre threads from the paler sand.
vec3 on_dunes(vec3 colour, float tone) {
    return mix(vec3(smoothstep(0.98, 1.13, tone)), vec3(0.38, 0.26, 0.22), smoothstep(0.0, 0.04, colour.r - 1.20 * colour.g));
}
#endif
#ifndef RELIEF_FLOOR_DRY
varying vec4 light;
#endif
varying vec4 family;
#ifndef RELIEF_WALL
uniform sampler2D Light;      // that on what is level: half of it, and in alpha how much shines white
#endif
#ifdef RELIEF_BOTH
uniform float Level;          // whether this is
#endif
uniform float Floor;          // the height of what is
uniform vec3 SunWay;
#ifdef RELIEF_WET_FLOOR
uniform vec3 Ways;            // the last: whether it rains
#endif
#ifdef AROUND
uniform vec3 KeyFrom;
#ifdef RELIEF_DRY
uniform vec3 EyeAt;
#endif
#ifdef SMALL
uniform vec4 Screen;          // the last: the height of the floor that it belongs to (kPuddles has it, too)
#endif
#endif
uniform float Darker;         // so much darker is a floor without the main light,
uniform vec3 ShadeHue;        // and what is left has this colour
uniform float Parapet;
void main() {
    if (Parapet > 0.0 && world.y > Parapet) discard;
#ifdef AROUND
    find_shown();
#endif
#ifdef RELIEF_WET_FLOOR
    if (is_steel(family)) {
        gl_FragColor = blade(light.rgb);
        if (Pane.x == 14.0 && Pane.w > 0.0) gl_FragColor.rgb += sun_of(texture2D(Shadow, at.zw + SunFall.xy * (world.z - Floor) * OnFloor.zw)) * (0.12 * gl_FragColor.a * shade.y);
        return;
    }
#endif
#ifdef RELIEF_FLOOR
    bool roof = drawn.z > 0.5;
#else
    bool roof = drawn.z > 0.5, plain = drawn.w > 1.5;
#endif
#ifndef RELIEF_DRY
    // Whoever looks into water sees what lies below it, somewhere else than on a dry floor. The steps of a wall stand in it and are none.
#ifdef RELIEF_FLOOR
    vec4 shore = Wet.x > 0.0 && face.z > 0.93 ? texture2D(Water, OnWater.xy + world.xy * OnWater.zw) : vec4(0.0);
#else
    vec4 shore = Wet.x > 0.0 && face.z > 0.93 && !plain ? texture2D(Water, OnWater.xy + world.xy * OnWater.zw) : vec4(0.0);
#endif
#endif
#ifndef RELIEF_WALL
    float off = 99.0;
    // Only the ground of the forest says so (Relief::kTrodden), and nothing is read for it anywhere else. Its rooms have a `Roof` like those of a dungeon:
    // below 0 is the turf around the village.
    if (is_trodden()) off = from_way();
    vec2 middle = vec2(0.0), from = HasTrodden > 0.0 && off < 90.0 ? trodden(off, middle) : at.xy;
#ifdef SMALL
    from = at.xy;  // In its skin lies the shade of what stands still, too (structure.h), and that of another place is another one.
#endif
#else
    vec2 from = at.xy;
#endif
#ifndef RELIEF_DRY
    float water = shore.r;
    if (water > 0.0 && shore.b < 0.03 && Ground.a <= 0.0) {
        lies = 1.0;
        hollow = water * 5.0 - 1.0;
        thin = clamp(length(EyeAt - world) / 370.0, 0.10, 1.0);
        water = smoothstep(0.0, 0.10 * thin, hollow);
    }
    if (water > 0.01) from += look_into(shore) * (lies > 0.5 ? 1.0 : water);
#endif
#ifdef AROUND
    float near = close_there(EyeAt, world);
    vec4 fine = near > 0.0 ? close_at(vec3(world.xy, world.z - Floor), face) : kNothingClose;
    from += fine.rg * (CloseHue.a * near * smoothstep(0.965, 0.995, shade.x));
#endif
#ifdef RELIEF_FLOOR
    vec2 where = read_skin(from);
    vec4 pixel = picture(roof, HasTrodden > 0.0 && off > 0.0 && off < 90.0 ? middle : where);
    // There are no blades and no soil between them as in the full quality. One lies over the other a little, or that edge would have steps.
    if (HasTrodden > 0.0 && abs(off) < kSoftEdge) pixel = mix(flat_at(off > 0.0 ? at.xy : middle), pixel, 0.5 + 0.5 / kSoftEdge * abs(off));
#else
#ifdef RELIEF_WALL
    vec2 where = plain ? its_pixel() : read_skin(from);
    vec4 pixel = picture(roof, where);
#else
    vec2 where = plain ? its_pixel() : read_skin(from);
    vec4 pixel = picture(roof, HasTrodden > 0.0 && off > 0.0 && off < 90.0 ? middle : where);
    // There are no blades and no soil between them as in the full quality. One lies over the other a little, or that edge would have steps.
    if (HasTrodden > 0.0 && abs(off) < kSoftEdge) pixel = mix(flat_at(off > 0.0 ? at.xy : middle), pixel, 0.5 + 0.5 / kSoftEdge * abs(off));
#endif
#endif
    float there = smoothstep(0.0, 0.35, shade.y) * pixel.a * (1.0 - Gone);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
#ifdef RELIEF_FLOOR
    vec3 colour = pixel.rgb * vec3(roof && Roof.x < 0.0 ? 1.0 : skin_tone) * (HasTrodden > 0.0 && off < 90.0 ? edge_shade(off) : 1.0);
#else
#ifdef RELIEF_WALL
    vec3 colour = pixel.rgb * (plain ? hue_of_stone() * worked_stone(roof && !is_ledge()) : vec3(roof && Roof.x < 0.0 ? 1.0 : skin_tone));
#else
    vec3 colour = pixel.rgb * (plain ? hue_of_stone() * worked_stone(roof && !is_ledge()) : vec3(roof && Roof.x < 0.0 ? 1.0 : skin_tone)) * (HasTrodden > 0.0 && off < 90.0 ? edge_shade(off) : 1.0);
#endif
    // The better qualities also find more of the sky over the uppermost ledge of a wall. Here that of smooth stone has all of the light from above instead, though something stands
    // behind it: by that line one sees where a wall goes on further up. The pale edge of a rough one shows them no lamps for it, and here it never does. With all of that light
    // it would be a line of chalk around the whole room.
    bool is_rough = Rough >= 0.5;
    float uncovered = !is_rough && world.z - Floor > 33.0 ? 1.0 : shade.x;
    if (plain && Roof.x >= 0.0 && !is_top()) colour = is_edge() ? from_above(colour, 1.0, is_pale() * (is_rough ? 0.3 : 1.0)) : from_above(colour, face.z, comes_there(world.z - Floor, uncovered) * (1.0 - Swept));
    if (plain) colour = mix(colour, kSnowOnStone, snow_on(roof, 0.0));
#endif
    // A little darker than the blades that stand on it here and there (meadow_builder.h)
    bool is_level = face.z >= 0.93;
#ifdef SMALL
#ifndef RELIEF_FLOOR
    // Indoors a wall cap has neither the grass nor the dyes of a floor.
    // Keep the colour of the upright face of its stone.
    is_level = is_level && (!plain || Roof.x < 0.0);
#endif
#endif
#ifdef AROUND
    is_level = is_level || CloseBy.w > 0.5;
#endif
    float other = max(colour.r, colour.b), grass = 0.0;
    if (is_level) grass = smoothstep(0.05, 0.16, colour.g - other) * smoothstep(1.15, 1.35, colour.g / (other + 0.03));
#ifdef AROUND
    grass *= step(CloseBy.w, 0.5);
    // Grain and form of the ground together say how much more or less of the main light it gets than a level floor.
    float falls = 1.0;
    if (CloseBy.w > 0.5) {
        colour *= close_on(fine, near) * CloseBy.w;
        float level_there = 0.75 * smoothstep(140.0, 380.0, distance(EyeAt, world));  // as in the full quality
        vec3 looks = normalize(vec3(face.xy * (1.0 - level_there) + fine.rg * (CloseBy.y * near), max(face.z, 0.2)));
#ifdef RELIEF_FLOOR
        falls = mix(shade.x, 1.0, 0.4) * mix(shade.y, 1.0, 0.25) * clamp(0.45 + 0.55 * dot(looks, KeyFrom) / max(KeyFrom.z, 0.25), 0.40, 1.3);
#else
        falls = mix(shade.x, 1.0, 0.4) * own_light(1.0) * clamp(0.45 + 0.55 * dot(looks, KeyFrom) / max(KeyFrom.z, 0.25), 0.40, 1.3);
#endif
    }
#endif
    colour = mix(toned(colour * (1.0 - 0.12 * grass), family.xyz), colour, skin_own);
#ifndef SMALL
    // Where nothing stands on it the turf of the forest is short grass, as in the full quality. From far away one does not tell its blades apart. The
    // lowest quality does not have their picture (ShaderSet::needs).
    float small = grass * Ways.z * (1.0 - smoothstep(560.0, 720.0, distance(EyeAt, world)));
    if (small > 0.0) {
        vec4 blade = turf_at(world.xy / 72.0);
        colour *= 1.0 + small * ((blade.b - 0.60) * 1.1 - dot(blade.rg - 0.5, vec2(0.35, 0.45)) + (blade.a - 0.5) * vec3(0.44, 0.22, -0.12));
    }
#endif
#ifdef RELIEF_FLOOR
#ifdef RELIEF_DRY
    vec4 much = texture2D(Light, at.zw) * vec4(2.0, 2.0, 2.0, polished(pixel.rgb));
#else
    vec4 much = texture2D(Light, at.zw + lean * (lies * 12.0) * OnFloor.zw) * vec4(2.0, 2.0, 2.0, mix(polished(pixel.rgb), 1.0, lies * smoothstep(0.0, 0.5, hollow)));
#endif
    vec3 glass_light = vec3(0.0);
#ifdef AROUND
    much.rgb *= falls;
#endif
    if (Pane.x == 14.0 && Pane.w > 0.0) much.rgb += 0.66 * sun_of(texture2D(Shadow, at.zw)) * on_dunes(pixel.rgb, skin_tone);
    if (Polish.y > 0.0) much.rgb += light_in_floor(much);
    much.rgb *= mix(ShadeHue, vec3(1.0), smoothstep(0.60, 0.90, skin_tone));
#ifndef RELIEF_DRY
    if (Ways.z > 0.0) much.rgb *= mix(vec3(0.74, 0.90, 1.02), vec3(1.9, 1.75, 1.45), light.a);
#endif
    much *= mix(vec4(0.50, 0.50, 0.50, 0.25 - 0.25 * grass), vec4(1.0, 1.0, 1.0, 1.0 - 0.75 * grass), shade.x) * vec4(1.0, 1.0, 1.0, smoothstep(0.02, 0.14, max(colour.g, other)));
    {
        bool top = roof && abs(world.z) > 2.0;
        float storms = step(0.001, Night.z);  // storm_shade.h
        vec4 dark = texture2D(Shadow, at.zw);
        dark = top ? vec4(mark_on_top(dark.r) * (1.0 - storms) * smoothstep(0.3, 0.6, face.z), 0.0, 0.0, 0.0) : dark * smoothstep(0.0, 0.3, face.z);
        much.rgb *= (1.0 - mix(0.80 - 0.28 * dark.a, 0.62, storms) * dark.r) * (1.0 - Darker * dark.a) * mix(vec3(1.0), ShadeHue, max(dark.a, dark.r));
        if (Pane.w > 0.0 && !top) {
            vec3 arrives = sun_of(dark);
            if (below_lake(dark)) {
                glass_light = arrives * max(dot(face, SunWay) / SunWay.z, 0.0) * vec3(0.125, 0.54, 0.58);
            } else {
                vec3 crest = Pane.x == 14.0 ? on_dunes(pixel.rgb, skin_tone) : vec3(1.0);
                much.rgb += crest * 0.6 * on_warm(arrives, pixel.rgb) * max(dot(face, SunWay) / SunWay.z, 0.0);
            }
        }
    }
#else
#ifdef RELIEF_WALL
    vec4 much = vec4(light.rgb, 0.0);
    {
        bool top = roof && abs(world.z) > 2.0 && !is_row();
        float storms = step(0.001, Night.z);  // storm_shade.h
        vec4 dark = texture2D(Shadow, at.zw);
        dark = top ? vec4(mark_on_top(dark.r) * (1.0 - storms) * smoothstep(0.3, 0.6, face.z), 0.0, 0.0, 0.0) : dark * smoothstep(0.0, 0.3, face.z);
        much.rgb *= (1.0 - mix(0.80 - 0.28 * dark.a, 0.62, storms) * dark.r) * (1.0 - Darker * dark.a) * mix(vec3(1.0), ShadeHue, max(dark.a, dark.r));
        if (Pane.w > 0.0 && !top) {
            vec3 arrives = sun_past(at.zw + SunFall.xy * (world.z - Floor) * OnFloor.zw, world.z - Floor) * light.a;
            much.rgb += 0.6 * on_warm(arrives, pixel.rgb) * max(dot(face, SunWay) / SunWay.z, 0.0);
        }
    }
#else
    vec4 much = vec4(light.rgb, 0.0);
    vec3 glass_light = vec3(0.0);
    // What lies free breaks the light of a lamp a little. Below what stands on a floor its stones have no part in the shine, but for the shallows at the edge.
    if (Level > 0.5) much = texture2D(Light, at.zw + lean * (lies * 12.0) * OnFloor.zw) * vec4(2.0, 2.0, 2.0, mix(polished(pixel.rgb), 1.0, lies * smoothstep(0.0, 0.5, hollow)));
#ifdef AROUND
    if (Level > 0.5) much.rgb *= falls;
#endif
#ifdef SMALL
    // It is coarse, so what is close by does not count there, nor what lies on the floor. Black does not shine.
    // The shade of what stands still is in the skin's brightness (structure.h).
    // Take the height of the ripple from its fine skin, after the coarser canvas of the lamps.
    if (Level > 0.5 && Pane.x == 14.0 && Pane.w > 0.0) much.rgb += 0.66 * sun_of(texture2D(Shadow, at.zw)) * on_dunes(pixel.rgb, skin_tone);
    if (Level > 0.5 && Polish.y > 0.0) much.rgb += light_in_floor(much);
    if (Level > 0.5) much.rgb *= mix(ShadeHue, vec3(1.0), smoothstep(0.60, 0.90, skin_tone));
    if (Level > 0.5 && Ways.z > 0.0) much.rgb *= mix(vec3(0.74, 0.90, 1.02), vec3(1.9, 1.75, 1.45), light.a);
    if (Level > 0.5) much *= mix(vec4(0.50, 0.50, 0.50, 0.25 - 0.25 * grass), vec4(1.0, 1.0, 1.0, 1.0 - 0.75 * grass), shade.x) * vec4(1.0, 1.0, 1.0, smoothstep(0.02, 0.14, max(colour.g, other)));
#else
    else
#endif
    {
        bool top = roof && abs(world.z) > 2.0 && !is_row();
        float storms = step(0.001, Night.z);  // storm_shade.h
        vec4 dark = texture2D(Shadow, at.zw);
        dark = top ? vec4(mark_on_top(dark.r) * (1.0 - storms) * smoothstep(0.3, 0.6, face.z), 0.0, 0.0, 0.0) : dark * smoothstep(0.0, 0.3, face.z);
#ifndef SMALL
        // Here that canvas also has what stands still, as it lies on the floor (Shadows::draw_still). Below a wall it is all dark, by that wall itself, so only the foot
        // of one has it.
        if (Roof.x >= 0.0) dark *= 1.0 - smoothstep(2.0, 12.0, world.z - Floor);
#endif
        much.rgb *= (1.0 - mix(0.80 - 0.28 * dark.a, 0.62, storms) * dark.r) * (1.0 - Darker * dark.a) * mix(vec3(1.0), ShadeHue, max(dark.a, dark.r));
        if (Pane.w > 0.0 && !top) {
            // The light from a window climbs walls: this place has as much of it as the one of the floor behind it on its way.
            vec3 arrives = Level < 0.5 ? sun_past(at.zw + SunFall.xy * (world.z - Floor) * OnFloor.zw, world.z - Floor) * light.a : sun_of(dark);
            // Keep the four colours of the glass apart from the light already on the cloth.
            if (Level > 0.5 && below_lake(dark)) {
                glass_light = arrives * max(dot(face, SunWay) / SunWay.z, 0.0) * vec3(0.125, 0.54, 0.58);
            } else {
                vec3 crest = Pane.x == 14.0 && Level > 0.5 ? on_dunes(pixel.rgb, skin_tone) : vec3(1.0);
                much.rgb += crest * 0.6 * on_warm(arrives, pixel.rgb) * max(dot(face, SunWay) / SunWay.z, 0.0);
            }
        }
    }
#endif
#endif
    if (Pane.x == 14.0 && Pane.w > 0.0) colour = in_wine(colour, 1.0 - smoothstep(0.34, 0.88, shade.x));
#ifndef RELIEF_DRY
    if (lies > 0.5) much.a *= 1.0 + 0.2 * lay_damp(1.0, 0.0, colour);
#endif
#ifndef RELIEF_FLOOR
    // The edge of a rough stone shows what falls on it, as far as it has not chipped and looks up: the lower rim of one that hangs over does not. Where the game shows nothing of
    // a dark room it shines no more than the floor there.
    if (plain && Rough > 0.0) much.a += 0.30 * rubbed * smoothstep(0.35, 0.70, face.z) * clamp(max(much.r, max(much.g, much.b)) - 0.5, 0.0, 1.0) * smoothstep(0.02, 0.14, max(pixel.r, max(pixel.g, pixel.b)));
#endif
#ifndef RELIEF_DRY
    if (water > 0.01) {
        vec3 sea = pour(shore, colour);
        float seen = 1.0, covers = water, thick = step(Ground.a, -0.5);
        if (Wet.w < 1.0) {
            seen = seen_there();
            // A film is as light as the floor below it.
            if (lies > 0.5) seen = min(seen * mix(2.4, 1.0, body), 1.1);
        }
        water *= surface;
        if (lies > 0.5) {
            // The net is there where much light falls on it, and its edge shines there. Elsewhere that is a faint line.
            float falls = dot(much.rgb, vec3(0.30, 0.59, 0.11));
            lines *= smoothstep(0.35, 1.10, falls);
            rim *= 0.35 + 0.65 * smoothstep(0.40, 0.95, falls);
        }
        sea = sea * (1.0 + (lies > 0.5 ? 0.9 : Roof.x < 0.0 ? 0.65 : 0.8) * lines * surface) + vec3(0.20, 0.27, 0.31) * rim;
        if (Roof.x < 0.0) {
#ifdef SMALL
            sea *= 1.0 + 1.2 * fold * surface;
#else
            // Some of the sky lies on it, so between the lines of its net it is not black.
            sea = sea * (1.0 + 0.3 * fold * surface) + vec3(0.022, 0.032, 0.050) * surface;
#endif
            sea = mix(sea, vec3(0.86, 0.90, 0.88), foam * surface);
        }
        // The scales that the game draws on blood
        sea *= 1.0 + 0.24 * thick * smoothstep(0.30, 0.95, broad.b);
        colour = mix(colour, sea * mix(1.0, seen, surface), covers);
        much = mix(much, vec4(max(much.rgb, vec3(Deep.a * body * (1.7 + 2.0 * depth))), much.a * lies), water);
        water *= body;
    } else if (lies < 0.5 && shore.g > 0.01) {
        float gloss = 0.0;
        much.rgb += Shallow.rgb * lay_edge(shore, 1.0, colour, gloss);
        much.a *= 1.0 + 2.0 * gloss;
    }
    vec3 shines = vec3(0.0);
    if (water > 0.0 && Roof.x < 0.0) shines = sky_on_water(lean, fold, Wet.z) * (0.5 * water * (1.0 - foam));
    if (water > 0.0 && Pane.w > 0.0 && Pane.x == CLEFT_STYLE) {
        float shaft = texture2D(Shadow, at.zw + lean * 8.0 * OnFloor.zw).g;
        shines += vec3(0.25, 0.32, 0.38) * (shaft * water * smoothstep(0.08, 0.55, lines + fold * 1.8));
    }
#ifndef RELIEF_WALL
#ifdef RELIEF_FLOOR
    if (Ways.z > 0.0) {
        float bare = (1.0 - water) * (1.0 - smoothstep(0.02, 0.07, colour.g - max(colour.r, colour.b)));
        if (bare > 0.0) lay_puddles(bare * Ways.z, off, light, Wet.z, colour, much, shines);
    }
    if (Soaked.x > 0.0) rained((1.0 - water) * (1.0 - grass) * step(0.0, Roof.x + 2.0 * step(drawn.z, 0.5)), colour, much, shines);
#else
    if (Ways.z > 0.0 && Level > 0.5) {
        float bare = (1.0 - water) * (1.0 - smoothstep(0.02, 0.07, colour.g - max(colour.r, colour.b)));
        if (bare > 0.0) lay_puddles(bare * Ways.z, off, light, Wet.z, colour, much, shines);
    }
    if (Soaked.x > 0.0 && Level > 0.5) rained((1.0 - water) * (1.0 - grass) * step(0.0, Roof.x + 2.0 * step(drawn.z, 0.5)), colour, much, shines);
#endif
#endif
    // Water stays blue beside a flame, and steel grey. Close to a lamp it does not get as pale as stone.
    float white = dot(much.rgb, vec3(0.30, 0.59, 0.11));
    much.rgb = mix(much.rgb, vec3(white), max((Roof.x < 0.0 ? 0.65 : 0.85) * water, 0.70 * skin_own));
    if (Roof.x >= 0.0) much.rgb /= 1.0 + 0.90 * max(white - 0.62, 0.0) * water;
#ifdef RELIEF_FLOOR
    vec3 glow_there = from_lava(world, 0.0);
    much.rgb += glow_there * (0.26 + 0.49 * shade.x);
    if (lies < 0.5) much.rgb *= burnt_rock(glow_there, world.z);
#else
    float of_pit = plain ? rock_of_pit() : 0.0;
    vec3 glow_there = from_lava(world, of_pit);
    much.rgb += glow_there * mix(0.26 + 0.49 * shade.x, 0.16 + 0.83 * shade.x, of_pit);
    // Here its rock has no bumps with a shade of their own, so what lies higher is darker as a whole, and so is what looks up and away from the lava. Right over that it glows.
    float fallen = low_in_pit(world.z);
    if (lies < 0.5) much.rgb *= burnt_rock(glow_there, world.z) * mix(1.0, (0.90 + 0.86 * fallen) * (1.30 - 0.50 * smoothstep(0.55, 0.95, face.z)), of_pit);
    much.g += 0.62 * of_pit * fallen * fallen;
#endif
#else
    float white = dot(much.rgb, vec3(0.30, 0.59, 0.11));
    much.rgb = mix(much.rgb, vec3(white), 0.70 * skin_own);
#endif
    vec4 theirs = family;
    if (is_level) theirs = underfoot(family, colour, much.rgb, 1.0);
#ifndef RELIEF_FLOOR
    if (plain && (dusted > 0.0 || has_edge())) {
        float edge = has_edge() ? max(left_there(shade.x), 0.01) : 1.0;  // as the corners have it already
        colour *= beside_lamps(pixel.rgb * much.rgb / edge, (1.0 + dusted) * edge);
    }
#endif
#ifdef RELIEF_DRY
#ifdef RELIEF_WALL
    colour = shoulder(warmed(colour, theirs, much.rgb) * much.rgb);
#else
    colour = shoulder(warmed(colour, theirs, much.rgb) * much.rgb + glass_light * min(1.0, 3.0 * colour.b));
#endif
    // What shines has most of the colour of its light.
    vec3 tint = 0.3 + 0.7 * much.rgb / max(max(much.r, much.g), max(much.b, 0.01));
    gl_FragColor = shown((from_above_wall(colour) + (1.0 - colour * 0.5) * much.a * tint) * (out_of_pit() * shade.z), there);
#else
#ifdef RELIEF_WALL
    colour = shoulder(warmed(colour, theirs * (1.0 - water), much.rgb) * much.rgb);
#else
    colour = shoulder(warmed(colour, theirs * (1.0 - water), much.rgb) * much.rgb + glass_light * (1.0 - water) * min(1.0, 3.0 * colour.b));
#endif
#ifndef SMALL
    if (Roof.x < 0.0 && water > 0.0) colour += glints(much.rgb, Wet.z) * water;
#endif
    // What shines has most of the colour of its light.
    vec3 tint = 0.3 + 0.7 * much.rgb / max(max(much.r, much.g), max(much.b, 0.01));
    // On what lies free only lamps do (with_lamps_on_water), and these are of fire.
    if (lies > 0.5 && Ground.a >= 0.0) tint = mix(tint, vec3(1.0, 0.80, 0.52), water);
    gl_FragColor = shown((from_above_wall(colour) + (1.0 - colour * 0.5) * much.a * tint + shines * 2.0) * (out_of_pit() * shade.z), there);
#endif
#ifdef AROUND
    gl_FragColor.rgb = mix(gl_FragColor.rgb, Vault.rgb * there, lost_at(world));  // that dark has no light in it here
#endif
}
)";

// What lies free on a level floor (free_pools.h). Water has none of the shine of the floor. In its place it shows every lamp as a long soft line.
constexpr const char* kLampsOnWater = R"(
uniform sampler2D Water;
uniform vec4 OnWater;     // as OnFloor
uniform float Covered;    // below 0: water does. Above 0: it is so thick that it has a surface of its own
float hollow_at(vec2 on) { return texture2D(Water, OnWater.xy + on * OnWater.zw).r; }
float with_lamps_on_water(float shines, vec3 on) {
    float there = Covered < -0.5 ? smoothstep(0.21, 0.29, hollow_at(on.xy)) : 0.0;
    return there > 0.0 ? mix(shines, 0.30 - 0.30 * exp(-dot(light_lines(on, vec2(0.0)), vec3(0.24, 0.48, 0.08))), there) : shines;
}
)";

// The light on the level floors, once for each pixel of the game.
constexpr const char* kReliefLightVertex = R"(
uniform vec4 Surfaces[2 * MATTERS];
varying vec4 matter;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy, 0.0, 1.0);
    read_corner();
    matter = Surfaces[int(number + 0.5) * 2];
    matter.z = step(9.0, matter.w);
    if (matter.w > 9.0) matter.w = 1.0;
}
)";
constexpr const char* kReliefLightHead = R"(
varying vec4 matter;      // The third number says whether that ground has a skin of its own (GroundPainter::take_skin): nothing in its picture burns.
uniform sampler2D Shadow;
uniform float Time;
uniform float Low;        // whether one looks along the ground
uniform vec3 ShadeHue;    // of what is left of the light where something is in its way
// That of the main light. The moon behind clouds has no hard ones.
float shaded(float hard) {
    if (Night.z <= 0.0) return hard;
    vec2 aside = 2.6 * OnFloor.zw, other = vec2(aside.x, -aside.y);
    return 0.25 * (texture2D(Shadow, at.zw + aside).a + texture2D(Shadow, at.zw - aside).a + texture2D(Shadow, at.zw + other).a + texture2D(Shadow, at.zw - other).a);
}
)";
constexpr const char* kReliefLightMain = R"(
float bright(vec2 aside) {
    vec4 beside = flat_at(at.xy + aside);
    return dot(beside.rgb, vec3(0.3, 0.6, 0.1)) + 0.4 * (1.0 - beside.a);
}
void main() {
    vec2 middle = at.xy;
    float off = is_trodden() ? from_way() : 0.0;  // above that on grass at the edge of a way
    if (off > 0.0) trodden(off, middle);
    vec4 pixel = flat_at(middle), dark = texture2D(Shadow, at.zw);
    dark.a = shaded(dark.a);
    float here = dot(pixel.rgb, vec3(0.3, 0.6, 0.1)), w = bright(vec2(-1.0, 0.0)), e = bright(vec2(1.0, 0.0)), n = bright(vec2(0.0, -1.0)), s = bright(vec2(0.0, 1.0));
    float mean = (here * 2.0 + w + e + n + s) / 6.0, deep = clamp((mean - here) / (mean + 0.10) * 1.5, 0.0, 1.0);
    vec2 slope = clamp(vec2(w - e, n - s) * 0.80 / (mean + 0.14), -1.0, 1.0) * matter.w;
    if (off > 0.0) {
        deep = 0.0;  // it has one colour
        slope = vec2(0.0);
    }
    if (Covered > 0.5) {
        float bare = 1.0 - smoothstep(0.22, 0.35, hollow_at(world.xy));
        deep *= bare;
        slope *= bare;
    }
    float storms = step(0.001, Night.z);  // storm_shade.h
    sunned = 1.0 - SunFall.w * dark.a;
    find_sky(face.z, 1.0);
    float open = shade.x * (1.0 - 0.25 * storms * dark.r), key = let_through(mix(open, 1.0, 0.5), world.xy, Time) * moonlight(world.xy);
    float gloss = matter.x * smoothstep(0.02, 0.14, max(pixel.r, max(pixel.g, pixel.b))) * (1.0 - deep), sharpness = matter.y;
    vec3 tone = vec3(1.0);
    float wet = 0.0, soaked = Night.z + Soaked.x, grass = 0.0;
    if (soaked > 0.0) {
        soak(soaked * (0.50 + 0.50 * open), tone, gloss, sharpness);
        tone = mix(tone, vec3(1.0), 0.45);  // little shines here, so what is wet cannot be as dark
        grass = smoothstep(0.0, 0.04, pixel.g - max(pixel.r, pixel.b));
        wet = soaked * gloss * (1.0 - 0.30 * grass);
        gloss *= 1.0 - 0.75 * grass;
    }
    vec3 normal = normalize(face);
    find_whole(normal);
    normal = tilted(normal, slope);
    see_walls(world.xy, world.xy, 0.0);
    if (Pane.w > 0.0 && Pane.x != 14.0) sunny = on_warm(sun_of(dark), pixel.rgb) * mix(open, 1.0, 0.6);
    if (Pane.w > 0.0) daylight = by_pictures(world.xy);
    light_up(world, normal, open * (1.0 - 0.30 * storms * dark.a) * (1.0 - 0.22 * deep), key * moon_on(grass), vec2(0.0), sharpness, 0.2);
    if (Night.z > 0.0) dull = dappled(dull, Key * (max(dot(normal, KeyFrom), 0.0) * mix(open, 1.0, 0.5)), world.xy, sunned, through_crowns(world.xy, 0.0) * spot_on(grass));
    dull = max(dull, vec3(burns(pixel.rgb) * step(0.75, dull.r) * (1.0 - matter.z) * 1.7));
    // Then the lamps draw long lines on what is wet. A part of them is light, because only that has a colour.
    vec3 lines = Low > 0.0 ? light_lines(world, slope * 0.4) * (0.55 * Low * wet) : vec3(0.0);
    // Along the walls the stone is dull, and cloth is that everywhere.
    vec4 carried = Polish.y > 0.0 ? lies_in_floor(world) * (smooth_stone(pixel.rgb) * (1.0 - deep) * smoothstep(0.55, 0.95, shade.x) * (1.0 - 0.7 * dark.r)) : vec4(0.0);
    gl_FragColor = vec4(seen_light() * tone * mix(vec3(1.0), ShadeHue, dark.r) * (0.5 - mix(0.40 - 0.14 * dark.a, 0.36, storms) * dark.r) + lines * 0.30 + carried.rgb,
                        with_lamps_on_water(1.0 - exp(dot(shine * gloss + lines, vec3(0.3, 0.6, 0.1)) * -Strength.y - carried.a), world));
}
)";
// And in the smallest quality only here and there: what falls on a level floor of this height.
constexpr const char* kFloorLightVertex = R"(
attribute vec2 in_Position;
uniform mat4 gm_Matrices[5];
uniform float Floor;
varying vec3 world;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    world = vec3(in_Position, Floor);
}
)";
constexpr const char* kFloorLightFragment = R"(
varying vec3 world;
uniform vec4 LampAt[8], LampColour[8];
uniform vec3 Ambient, Key, KeyFrom, KeyShine, EyeAt, Dusk;
uniform vec4 Strength, LowSun;
uniform vec4 Night, Broad, Soaked;
uniform vec2 Pool;
uniform vec4 Spills[2];
uniform vec4 Pane, SunFall;
uniform vec3 Between;
uniform sampler2D Kept, Thrown, Water;
uniform vec4 OnKept, OnThrown, OnWater;
uniform vec4 Polish, PaneAt[6], PaneTurn[6];
uniform float Covered, Low;
vec3 by_lamps = vec3(0.0), all_lamps = vec3(0.0), shine = vec3(0.0);
float brightest(vec3 light) { return max(light.r, max(light.g, light.b)); }
vec3 limited(vec3 light) { return light * (Strength.x / (1.0 + 0.72 * max(brightest(light) - 1.0, 0.0))); }
float seen_of_lamps(vec3 all) {
    float much = dot(all, vec3(0.30, 0.59, 0.11));
    return mix(1.0, (0.70 + 0.50 * much) * smoothstep(0.0, 0.36, much) / max(much, 0.02), 1.0 - Strength.z);
}
vec3 with_lamps(vec3 air, vec3 lamps, vec3 all) {
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
    float dark = 1.0 - Strength.z, much = dot(all, kGrey), near = smoothstep(0.0, 0.36, much);
    lamps = mix(lamps, vec3(dot(lamps, kGrey)), (0.58 + 0.32 * dark) * (1.0 - 0.65 * Strength.w) * (1.0 - smoothstep(0.6, 2.7, much * (2.0 - dark))));
    return air * (1.0 - 0.72 * dark * near) + lamps * seen_of_lamps(all);
}
float narrow(float turned, float power) { turned = clamp(turned, 0.0, 1.0); return turned / (power - power * turned + turned); }
float moonlight(vec2 at) {
    if (Night.z <= 0.0) {
        vec2 part = (at - Broad.xy) * Broad.zw;
        float near = max(1.0 - dot(part, part), 0.0);
        return Pool.y + Pool.x * near * near * (3.0 - 2.0 * near);
    }
    float turn = Night.w * 0.000062831853;
    float cloud = sin(at.x * 0.0131 + turn * 110.0 + 1.4 * sin(at.y * 0.0087 - turn * 21.0 + 0.7)) +
                  0.70 * sin(at.y * 0.0173 - at.x * 0.0071 - turn * 102.0 + 2.0) + 0.40 * sin(at.x * 0.0290 + at.y * 0.0210 + turn * 192.0);
    return 0.20 + 0.80 * smoothstep(-0.30, 0.45, cloud + Night.x);
}
vec3 light_lines(vec3 at) {
    vec3 sum = vec3(0.0), up = EyeAt - at;
    float low = min(1.6 * up.z / length(up), 1.0), ends = 0.020 * low * low;
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a <= 0.0) continue;
        vec2 eye = EyeAt.xy - LampAt[i].xy, way = at.xy - LampAt[i].xy, along = normalize(eye);
        float high = max(LampAt[i].z - at.z, 1.0), down = dot(way, along) - length(eye) * high / (high + EyeAt.z - at.z);
        float across = dot(way, vec2(-along.y, along.x)), wide = 2.6 + 0.075 * abs(down), near = across / wide;
        down *= down < 0.0 ? 0.060 : ends;
        sum += LampColour[i].rgb * (exp(-near * near) / (1.0 + down * down * (1.0 + down * down)));
    }
    return sum;
}
void add_floor_lamp(vec4 lamp, vec4 colour, float kept, float spill, vec3 back, float power) {
    if (colour.a <= 0.0) return;
    vec3 way = lamp.xyz - world;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    vec3 lit = colour.rgb * (part * part);
    kept *= 1.0 - spill * clamp(5.0 * near - 1.0, 0.0, 1.0);
    way /= far;
    all_lamps += lit;
    lit *= 1.0 - kept;
    by_lamps += lit * (max((way.z + 0.2) / 1.2, 0.0) * 0.8 + 0.2);
    shine += lit * narrow(dot(back, way), power);
}
vec3 streak_of_flat(vec4 lamp, vec4 of_lamp, vec3 at) {
    float high = max(lamp.z - at.z, 1.0);
    vec2 eye = EyeAt.xy - lamp.xy, along = normalize(eye), way = at.xy - lamp.xy;
    float down = dot(way, along) - length(eye) * high / (high + EyeAt.z - at.z), aside = abs(dot(way, vec2(-along.y, along.x))) - (of_lamp.a > 2.5 ? 4.7 : 0.0);
    float off = aside / (4.5 + 0.14 * max(down, 0.0)), far = down > 0.0 ? down / 90.0 : down / -10.0;
    return of_lamp.rgb * (exp(-off * off) / (1.0 + far * far * (1.0 + far * far)));
}
float lies_in_floor_alpha(vec3 at, vec4 until_first, vec4 until_second) {
    vec4 first = 1.0 - clamp(until_first * 9.8 - 7.8, 0.0, 1.0), second = 1.0 - clamp(until_second * 9.8 - 7.8, 0.0, 1.0);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a <= 1.5) continue;
        float seen = i < 4 ? (i == 0 ? first.x : i == 1 ? first.y : i == 2 ? first.z : first.w)
                           : (i == 4 ? second.x : i == 5 ? second.y : i == 6 ? second.z : second.w);
        sum += streak_of_flat(LampAt[i], LampColour[i], at) * seen;
    }
    float panes = 0.0;
    if (Polish.z > 0.0) {
        for (int i = 0; i < 6; i++) {
            if (float(i) >= Pane.w) break;
            vec4 window = PaneAt[i], turn = PaneTurn[i];
            vec2 middle = window.xy - SunFall.xy * window.z, before = normalize(turn.zw), across = vec2(-before.y, before.x);
            float times = dot(at.xy - middle, before) / dot(EyeAt.xy - at.xy, before), high = (EyeAt.z - at.z) * times;
            if (times <= 0.0 || times > 2.0 || high <= 0.001) continue;
            vec2 hit = vec2(dot(at.xy + (at.xy - EyeAt.xy) * times - middle, across) * sign(dot(across, turn.xy)), window.z - at.z - high);
            vec2 inside = smoothstep(-9.0, 9.0, Pane.yz - abs(hit));
            panes += inside.x * inside.y / (1.0 + high * high / 3600.0);
        }
    }
    return dot(sum, vec3(0.30, 0.59, 0.11)) * 0.68 * Polish.y + 0.30 * panes * Polish.z;
}
void main() {
    vec4 until_first = vec4(0.0), until_second = vec4(0.0), kept_first = vec4(0.0), kept_second = vec4(0.0), thrown = vec4(0.0, 0.0, 0.0, 1.0);
    if (Between.x > 0.0) {
        until_first = texture2D(Kept, OnKept.xy + world.xy * OnKept.zw);
        kept_first = kept_there(until_first, 0.0);
        if (LampColour[4].a > 0.0) until_second = texture2D(Kept, OnKept.xy + vec2(0.5, 0.0) + world.xy * OnKept.zw), kept_second = kept_there(until_second, 0.0);
        if (Between.z > 0.0) {
            thrown = texture2D(Thrown, OnThrown.xy + world.xy * OnThrown.zw);
            thrown.rgb *= Between.z;
            thrown.a = mix(Between.y, 1.0, smoothstep(0.30, 0.92, thrown.a));
        }
    }
    // Everything shines like stone, or like wet stone.
    float wet = max(Night.z, Soaked.x), flash = clamp(Night.x - 4.0, 0.0, 1.0);
    float key = moonlight(world.xy), sharp = mix(0.40, 0.60, wet);
    vec3 back = reflect(normalize(world - EyeAt), vec3(0.0, 0.0, 1.0));
    float power = 3.0 + 110.0 * sharp * sharp * sharp;
    const vec3 kGolden = vec3(1.27, 0.935, 0.50);
    vec3 light = LowSun.y > 0.0 ? mix(Key, kGolden * dot(Key, vec3(0.30, 0.59, 0.11)), LowSun.y) : Key;
    shine = (light * (narrow(dot(back, KeyShine), power) * key) + Ambient * (0.16 * Strength.z * thrown.a * smoothstep(0.2, 1.0, back.z))) * min(8.0 - 8.0 * sharp, 1.0);
    for (int i = 0; i < 4; i++) add_floor_lamp(LampAt[i], LampColour[i], kept_first[i], Spills[0][i], back, power);
    for (int i = 0; i < 4; i++) add_floor_lamp(LampAt[i + 4], LampColour[i + 4], kept_second[i], Spills[1][i], back, power);
    vec3 air = Ambient * (thrown.a * mix(vec3(1.0), Dusk, (1.0 - thrown.a) * (1.0 - thrown.a)));
    vec3 dull = with_lamps(air + thrown.rgb + light * (max(KeyFrom.z, 0.0) * key), by_lamps, all_lamps);
    float water = Covered < -0.5 ? smoothstep(0.21, 0.29, texture2D(Water, OnWater.xy + world.xy * OnWater.zw).r) : 0.0;
    bool wet_lines = Low > 0.0 && (Night.z > 0.0 || Soaked.x > 0.0);
    vec3 raw_lines = wet_lines || water > 0.0 ? light_lines(world) : vec3(0.0);
    vec3 lines = wet_lines ? raw_lines * (0.42 * Low * wet) : vec3(0.0);
    float carried = Polish.y > 0.0 ? lies_in_floor_alpha(world, until_first, until_second) : 0.0;  // its colour comes from light_in_floor
    // No tree stands in the way of lightning here, so with all of its shine everything would be white.
    float shines = (1.0 - 0.75 * flash) * (1.0 - exp(dot(shine + lines, vec3(0.3, 0.6, 0.1)) * -mix(0.20, 0.65, wet) * Strength.y - carried));
    if (water > 0.0) shines = mix(shines, 0.30 - 0.30 * exp(-dot(raw_lines, vec3(0.24, 0.48, 0.08))), water);
    gl_FragColor = vec4(limited(dull) * (0.5 - wet * (0.19 - 0.12 * flash)) + lines * 0.20, shines);
}
)";

}  // namespace beyond
