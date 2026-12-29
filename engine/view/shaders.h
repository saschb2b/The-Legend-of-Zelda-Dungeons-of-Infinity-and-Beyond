// The pieces that many shaders of the view have in common, in the GLSL ES 1.00 that every platform's graphics accept. shader_set.cpp puts
// the shaders together. FULL is defined in those of the two best qualities, BEST in those of the best one and SMALL in those of the smallest one,
// if they ask for it. One that asks for none of them is the same in several qualities, and is translated only once.
#pragma once

namespace beyond {

constexpr const char* kPrecision = R"(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
)";

// A weak graphics processor does a straight step in a quarter of the time that a soft one takes. For the pixels of the smallest quality, in every
// shader with a smoothstep.
constexpr const char* kStraight = R"(
#ifdef SMALL
float straight_step(float from, float to, float at) { return clamp((at - from) / (to - from), 0.0, 1.0); }
vec2 straight_step(float from, float to, vec2 at) { return clamp((at - from) / (to - from), 0.0, 1.0); }
vec2 straight_step(vec2 from, vec2 to, vec2 at) { return clamp((at - from) / (to - from), 0.0, 1.0); }
#define smoothstep straight_step
#endif
)";

// Before anything else in a shader that uses them.
constexpr const char* kDerivatives = "#ifdef GL_OES_standard_derivatives\n#extension GL_OES_standard_derivatives : enable\n#endif\n";

// Reads a canvas so that its pixels stay sharp however large they are shown: between two of them there is a soft edge as wide as a
// pixel of the target. `at` counts the pixels of the canvas, and so does the result.
constexpr const char* kSharp = R"(
uniform vec4 Canvas;    // 1 / its size, and how many pixels of the target show one of it
uniform float Fine;     // 1 if it is finer than the pixels that `at` counts, so that nobody sees them
vec2 sharp_at(vec2 at, vec2 many) {
    vec2 seam = floor(at + 0.5);
    return seam + clamp((at - seam) * many, -0.5, 0.5);
}
vec2 shown_by(vec2 at) {
#ifdef FULL
#ifdef GL_OES_standard_derivatives
    // What is further away or leans back has fewer pixels.
    return 1.0 / max(fwidth(at), 0.001);
#endif
#endif
    return Canvas.zw;
}
vec2 sharp(vec2 at) { return mix(sharp_at(at, shown_by(at)), at, Fine); }
)";

// Pictures of made_pictures.h. All of them go on past their edges. The fine structures, grass, bark and what lies on the ground are
// side by side.
constexpr const char* kPatternReads = R"(
uniform sampler2D Noise;
uniform sampler2D Grain;
vec4 noise(vec2 at) { return texture2D(Noise, at); }
vec4 pattern_at(vec2 at, float which) { return texture2D(Grain, vec2((fract(at.x) * 255.0 + 0.5) / 2048.0 + which * 0.125, at.y)); }
vec4 grain_at(vec2 at) { return pattern_at(at, 0.0); }
vec4 turf_at(vec2 at) { return pattern_at(at, 1.0); }
)";

// The wind of wind.h, in the same numbers. Everything that moves in it asks at its own place, so that one sees a gust come and go.
constexpr const char* kGusts = R"(
const vec2 kDownwind = vec2(-0.96, 0.28);
float gust_wave(float turn) {
    turn = fract(turn);
    return smoothstep(0.0, 0.15, turn) * (1.0 - smoothstep(0.22, 0.55, turn));
}
// How many steps ago the front of the first kind of gust was here, more or less
float gust_passed(vec2 at, float time) { return time - dot(at, kDownwind) / 2.8 + 9.0 * sin(dot(at, vec2(0.006, 0.021)) + time * 0.00402124); }
float gust_of(float passed) {
    return min(0.58 * gust_wave(passed / 400.0) + 0.34 * gust_wave(passed / 278.55 + 0.37) + 0.22 * gust_wave(passed / 1612.9 + 0.74), 1.0);
}
float gust(vec2 at, float time) { return gust_of(gust_passed(at, time)); }
float downpour(vec2 at, float time) {
    float curtain = 0.80 + 0.20 * sin((time - dot(at, kDownwind) / 2.8) * 0.13 + 1.6 * sin(dot(at, vec2(0.011, 0.027))));
    return (0.30 + 0.70 * gust(at, time)) * curtain;
}
)";

// How bright a colour is shown. What gets close to white gets there slower. The canvas of the scene holds four fifths of that, so that
// there is some room above white for what shines.
constexpr const char* kShoulder = R"(
#ifdef SMALL
vec3 shoulder(vec3 colour) { return min(colour, 0.56 + 0.20 * colour); }
#else
vec3 shoulder(vec3 colour) { return min(colour, 0.70) + 0.16 * (1.0 - exp(max(colour - 0.70, 0.0) * -4.17)); }
#endif
vec4 shown(vec3 colour, float there) { return vec4(colour * 0.8, 1.0) * there; }
// A limit for each colour alone makes bright gold cream, and at last as white as silver. So its fullest colour has that limit and the others follow it, as they are in `all`,
// which is its light without one. Its green does so by half, or it would be orange. What is grey has no colour to keep.
vec3 gilded(vec3 lit, vec3 all, vec3 colour, float metal) {
    float most = max(colour.r, max(colour.g, colour.b)), full = 1.0 - min(colour.r, min(colour.g, colour.b)) / max(most, 0.01);
    return mix(lit, all * (min(max(lit.r, max(lit.g, lit.b)), 1.0) / max(max(all.r, max(all.g, all.b)), 0.01)), min(metal * full * 1.25, 1.0) * vec3(1.0, 0.5, 1.0));
}
)";

// All light at a point (lighting.h). The first four lamps have shadows, two in each channel of the canvas.
constexpr const char* kLight = R"(
uniform vec4 LampAt[8];      // the place, and 1 / its reach
uniform vec4 LampColour[8];  // and 1 if there is one, 2 if one sees its flame, 3 if there are two of them side by side, or 0.5 if it fills the room from nowhere (Lamp::broad)
uniform vec3 Ambient, Key, KeyFrom, KeyShine;  // the way to the main light, and to where one sees it in what shines
uniform vec3 EyeAt;
uniform vec4 Strength;       // of all light, of what shines, and of the surroundings in that: there are none in the dark. And whether lamps are golden everywhere
uniform float KeyBack;       // how much of the main light ground and sky throw back at what faces us and turns away from it
// Where what is polished shows the main light: as the game's drawings have it. And the glow over a flame that lies that way: not far from there, on its side.
// What is of crystal shows its lights whiter than all else (`mirrors`), and a whole ball of it (`globe`, kGlobe) is a mirror: it shows each lamp half way between the ways to that and
// to the eye. Where no lamp comes its light is where the ball of the crystal switch is drawn with it.
float mirrors = 0.0, globe = 0.0, jewel = 0.0;
vec3 as_drawn() { return globe > 0.0 ? vec3(-0.464, -0.182, 0.867) : normalize(KeyShine * vec3(0.3, 0.5, 1.0)); }
float of_room(float open) { return dot(Ambient, vec3(0.6)) * Strength.z * Strength.z * open; }  // so bright is the room itself. There is none in the dark
// The game has a lamp in that ball. It shines out of it and not in it: one that is so near to what lies this far below the surface is its own.
float is_outside(vec3 way, vec3 normal) { way += normal * 5.6; return globe > 0.0 ? step(112.0, dot(way, way)) : 1.0; }
// A lamp counts there as if it hung higher, or its light would lie at the rim of the ball, behind what holds that.
vec3 to_glow(vec3 way) { return globe > 0.0 ? normalize(way + vec3(0.0, 0.0, 0.8 * length(way.xy))) : jewel > 0.0 ? vec3(9.0) : normalize(mix(as_drawn(), normalize(way + vec3(0.0, 0.0, 40.0)), 0.4)); }
// A stone high on a wall (`jewel`, kJewel) looks at the room and not up. So much more than its middle it leans there to one side and up. The walls lean back themselves, and on
// those at the sides such a stone is half as round.
vec2 on_wall(vec3 normal) {
    vec2 way = abs(normal.xy);
    return (vec2(way.y > way.x ? normal.x : normal.y, normal.z) / max(max(way.x, way.y), 0.001) - vec2(0.0, 0.49)) * (way.y > way.x ? 1.0 : 1.9);
}
// All light of the room together lies in it above the middle and to the left, as it is drawn, and what came in there gathers below.
vec3 beside_its_light(vec3 normal) { return vec3((on_wall(normal) + vec2(0.20, -0.10)) * vec2(1.6, 2.5), 0.0); }
float deep_there(vec3 normal) { return 0.72 + 0.52 * smoothstep(-0.4, 0.4, dot(on_wall(normal), vec2(0.35, -0.9))); }
uniform vec2 Shady;          // where it does not come nothing comes from its side of the sky either: so much of the light from everywhere is gone there. And so much
                             // darker does a floor look
// How much of the main light and of the light from everywhere nothing keeps from this place. Who knows it sets it before asking for light.
float sunned = 1.0, skyed = 1.0;
// What is level there keeps so much of all its light (as_dark). `free` is what of the light from everywhere things close by leave.
float remains = 1.0, leveled = 0.0, crowded = 1.0;
void find_sky(float level, float free) {
    leveled = clamp(level * 1.4 - 0.4, 0.0, 1.0);  // what is steep has its light from the side
    skyed = 1.0 - Shady.x * (1.0 - sunned) * leveled;
    remains = 1.0 - Shady.y * (1.0 - sunned);
    remains *= 1.0 - 0.72 * remains * (1.0 - free);
    crowded = max(free, 0.1);
}
// A low sun only grazes what does not look at it, and so does what comes back from the ground. There the grain of a surface may move that light by a part, or
// every crest of it would be a glowing line. Who knows how the surface faces as a whole says so before asking for light.
uniform vec4 LowSun;         // how low it stands (hours.h), how much of its red light is golden on level ground: grass must not be as red as earth. How much of
                             // the sky is one cloud, and whether the light has left its place of noon
vec2 in_all = vec2(-1.0);
// Its light is strong, because level ground gets little of it. A wall that looks at it would be one bright field, so there it is as at noon.
float on_upright = 1.0;
// Below clouds most of the light comes from right above (the overcast sky of CIE S 011, Spatial distribution of daylight), and what stands upright gets less of it.
float overhead = 1.0;
void find_whole(vec3 face) {
    float stands = 1.0 - smoothstep(0.35, 0.90, face.z);
    in_all = max(vec2(dot(face, KeyFrom), face.y), 0.0);
    on_upright = 1.0 - 0.4 * LowSun.x * stands;
    overhead = 1.0 - 0.38 * LowSun.z * stands;
}
vec2 grazed(vec2 grain) {
    vec2 off = (grain - in_all) / max(in_all, 0.02);
    return mix(grain, in_all * (1.0 + off / (1.0 + mix(vec2(1.6), vec2(0.4), smoothstep(0.15, 0.60, in_all)) * abs(off))), LowSun.x);
}
// How much of it falls on what faces like that, and how much comes back to it from the ground.
vec2 key_on(vec3 normal) {
    vec2 much = max(vec2(dot(normal, KeyFrom), normal.y), 0.0);
    if (LowSun.x > 0.0 && in_all.x >= 0.0) much = grazed(much);
    return much * vec2(on_upright, KeyBack);
}
float by_key(vec3 normal) {
    vec2 much = key_on(normal);
    return much.x * sunned + much.y;
}
// What shines only does so where it gets to.
float on_whole() { return LowSun.x > 0.0 && in_all.x >= 0.0 ? 1.0 - LowSun.x * (1.0 - smoothstep(0.0, 0.30, in_all.x)) : 1.0; }
vec3 key_there() {
    const vec3 kGolden = vec3(1.27, 0.935, 0.50);  // as bright as white
    return LowSun.y > 0.0 ? mix(Key, kGolden * dot(Key, vec3(0.30, 0.59, 0.11)), LowSun.y * leveled) : Key;
}
uniform vec3 Dusk;
// The light from everywhere. Where only some of it gets, in corners, below edges and in the shade, it has the colour of that.
float raised = 1.0;  // how much more of it is on a wall (see_walls)
#ifdef RETURNS
uniform vec4 Taken;    // so much of it what comes back from walls and floors takes the place of, and whether there is any (returned_light.h)
uniform float Burns;   // 1 where a part of that is from lava
float upright = 0.0;   // What stands upright gives up as much where little of it gets.
float lacks = 0.0;     // Where less than that comes back it only gets darker, or it would turn to the opposite colour.
vec3 given = vec3(0.0);  // and so much it has given up here
float brightness(vec3 light) { return dot(light, vec3(0.30, 0.59, 0.11)); }
vec3 around(float open) {
    open *= skyed * overhead;
    vec3 all = Ambient * (open * raised * mix(vec3(1.0), Dusk, (1.0 - open) * (1.0 - open)));
    vec3 part = mix(Taken.rgb, Ambient * (brightness(Taken.rgb) / max(brightness(Ambient), 0.01)), lacks);
    vec3 left = max(all - part * mix(open, 1.0, upright), all * 0.25);
    given = all - left;
    return left;
}
#else
vec3 around(float open) {
    open *= skyed * overhead;
    return Ambient * (open * raised * mix(vec3(1.0), Dusk, (1.0 - open) * (1.0 - open)));
}
#endif
float brightest(vec3 light) { return max(light.r, max(light.g, light.b)); }
// Much light at one place must not turn everything white.
vec3 limited(vec3 light) { return light * (Strength.x / (1.0 + 0.72 * max(brightest(light) - 1.0, 0.0))); }
// One has to see in the light of a lamp, too, where somebody stands. So a shadow is as dark there as anywhere else, and in all qualities: of what limited()
// leaves of `all` light as much is there as `remains`. The colour stays that of the light which gets there.
vec3 as_dark(vec3 light, vec3 all) {
    float most = brightest(all), wanted = remains * most / (1.0 + 0.72 * max(most - 1.0, 0.0));
    if (wanted > 1.0) wanted *= 0.28 / (1.0 - 0.72 * wanted);
    return light * mix(1.0, wanted / max(brightest(light), 0.001), leveled);
}
// The flat picture of a dark room already is as bright as the game's own white lamps make it. Where they reach, ours take the place of the light
// from everywhere: so a flame is warm on stone of any colour, and further out everything has the colour of the area. `all` is what the lamps give
// where nothing is in their way. in_the_dark (dark_rooms.h) works out the same.
// Beside a flame all is golden. Further out its light has met walls and floors and is nearly white, so there everything shows its own colour. In the night of
// the village it has met nothing.
float dimmed = 0.0;  // so much of the light from everywhere they take the place of
// So many times what they give is what one sees of it in a dark room.
float seen_of_lamps(vec3 all) {
    float much = dot(all, vec3(0.30, 0.59, 0.11));
    return mix(1.0, (0.70 + 0.50 * much) * smoothstep(0.0, 0.36, much) / max(much, 0.02), 1.0 - Strength.z);
}
vec3 with_lamps(vec3 air, vec3 lamps, vec3 all) {
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
    float dark = 1.0 - Strength.z, much = dot(all, kGrey), near = smoothstep(0.0, 0.36, much);
    lamps = mix(lamps, vec3(dot(lamps, kGrey)), (0.58 + 0.32 * dark) * (1.0 - 0.65 * Strength.w) * (1.0 - smoothstep(0.6, 2.7, much * (2.0 - dark))));
    dimmed = 0.72 * dark * near;
    return air * (1.0 - dimmed) + lamps * seen_of_lamps(all);
}
// What comes back from floors and walls has a limit. Where it would make a place so many times as light, up to a sixth more light nothing is lost, and
// more than about a third it never gets.
float allowed(float times) {
    const float kFree = 1.15, kMore = 0.20;
    return times > kFree ? kFree + kMore * (1.0 - exp((kFree - times) / kMore)) : times;
}
)";
// The light that comes back from something dull. `wrap` is how far it reaches around an edge.
constexpr const char* kDull = R"(
vec4 kept_first = vec4(0.0), kept_second = vec4(0.0);  // how much walls keep of each lamp's light, for who has asked (kKeptAtCorners)
vec3 by_lamps = vec3(0.0), all_lamps = vec3(0.0);      // as below
#ifdef BODY_GLINT
// For the one glint on a curved body. Keep the direction as we go, so the
// cheapest quality need not look up all eight lamps a second time.
vec3 toward_lamps = vec3(0.0);
float strongest_lamp = 0.0;
#endif
void add_dull(vec4 lamp, vec4 colour, float arrives, vec3 at, vec3 normal, float wrap) {
    if (colour.a <= 0.0) return;
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = 1.0 - near * near;
    if (part <= 0.0) return;
    vec3 light = colour.rgb * (part * part);
    all_lamps += light;
#ifdef BODY_GLINT
    float strength = brightest(light);
    strongest_lamp = max(strongest_lamp, strength);
    toward_lamps += (way + vec3(0.0, 0.0, 40.0)) * (strength * strength);
#endif
    by_lamps += light * (arrives * (max((dot(normal, way) / far + wrap) / (1.0 + wrap), 0.0) * 0.8 + 0.2));
}
vec3 dull_light(vec3 at, vec3 normal, float open, float key, float wrap) {
    by_lamps = all_lamps = vec3(0.0);
#ifdef BODY_GLINT
    strongest_lamp = 0.0;
    toward_lamps = vec3(0.0);
#endif
    for (int i = 0; i < 4; i++) add_dull(LampAt[i], LampColour[i], 1.0 - kept_first[i], at, normal, wrap);
    for (int i = 0; i < 4; i++) add_dull(LampAt[i + 4], LampColour[i + 4], 1.0 - kept_second[i], at, normal, wrap);
    return with_lamps(around(open) + key_there() * (by_key(normal) * key), by_lamps, all_lamps);
}
)";
// The same and what a surface throws towards the eye, for every pixel.
constexpr const char* kShining = R"(
vec3 dull = vec3(0.0), shine = vec3(0.0);
vec3 by_lamps = vec3(0.0), all_lamps = vec3(0.0);  // so much of the first is from them, and would be without any shadow
vec3 lost = vec3(0.0);      // what their shadows take of it
// So much of the light from everywhere comes from the flames in a room, by way of its walls, and so much of its main light. What stands before one keeps that away as well,
// further than its own light gets (Lamp::wide).
uniform vec2 FromFires;
const float kNoSide = 0.1;                        // where they give less than that it comes from no side
const float kComesBack = 0.5;                     // of the light from everywhere that lamps take the place of, where their shadows lie
float fires = 0.0, hidden = 0.0, aside = 0.0;     // what all of them give in that way, what of it somebody's shadow takes, and what of it a surface lacks that looks aside
float given_back = 0.0;                           // what of it comes back beside the shadows of things
const float kDaylight = 5.0;                      // as in light_shares.h
vec2 daylight = vec2(0.0);                        // so bright is the light of the windows at this place, whatever their bars and lead keep of it, and so much of the soft light it
                                                  // gives there (kInPicture)
float flames = 0.0;                               // what all lamps themselves give there, but for those that fill the room from nowhere, and without any shadow
uniform vec4 Beside[2], Hides[2];  // so much of the light of each flame that things keep from a floor comes back beside their shadows, and so much is hidden there at all times (LampShade::Fallen)
uniform vec4 Spills[2];            // In a dark room so much of it gets around what hides it from most of a floor, or nobody would see a way behind a wall that the game lights
float usual = 0.0;                 // that part of `fires`
vec3 filling = vec3(0.0);   // the light of a lamp that fills the room from nowhere, which is theirs as well
float cornered = 1.0;       // So much of every lamp's light gets to where it is narrow. The rest is nobody's shadow.
uniform vec3 SunWay;        // the way to the sun behind the windows of a room (window_shaders.h),
vec3 sunny = vec3(0.0);     // and its light at this place,
vec3 sunlit = vec3(0.0);    // as this surface has it
// Between walls (floor_light_shaders.h): how much they keep of each lamp's light, what the floor throws back, and in alpha how much light comes from everywhere
vec4 kept_first = vec4(0.0), kept_second = vec4(0.0), thrown = vec4(0.0, 0.0, 0.0, 1.0);
#ifdef RETURNS
vec3 comes_back = vec3(0.0), paint = vec3(1.0);  // to what stands upright, and its colour
float most_tint = 0.17;                          // so much of another one does it take at most
// From the grey in it to its brightest part, and that part.
vec2 fullness(vec3 colour) { float top = max(brightest(colour), 0.0001); return vec2(top - min(colour.r, min(colour.g, colour.b)), top); }
// Each place has this limit for itself, so what is dark stays darker than the rest: the foot of a wall and its corners. And stone stays the stone that it is: `had` is
// the light it was seen in before, and it takes no more than a tint of another colour. More light makes a full colour paler and not fuller, as much as it needs for
// that: blue light on blue stone would be a blue that nothing else has there.
vec3 returned_to(vec3 light) {
    if (brightest(comes_back) <= 0.0) return vec3(0.0);
    vec3 had = light + given, all = light + with_lamps(comes_back, vec3(0.0), all_lamps);
    float times = max(brightness(all * paint) / max(brightness(had * paint), 0.0001), 0.0001), lit = allowed(times);
    had *= lit;
    all *= lit / times;
    vec2 own = fullness(had * paint);
    all = mix(had, all, min(most_tint * own.y / fullness((all - had) * paint).x, 1.0));
    // A pure colour has no grey in it and gets none.
    float full = own.x / own.y, grey = 1.0 - full;
    full = full * mix(1.0, inversesqrt(max(lit, 1.0)), min(4.0 * grey, 1.0)) + most_tint * grey * grey;
    vec3 seen = all * paint, pale = all * clamp(brightness(seen) / max(seen, 0.0001), 0.5, 2.0);
    vec2 now = fullness(seen), less = now - fullness(pale * paint);
    all = mix(all, pale, clamp((now.x - full * now.y) / max(less.x - full * less.y, 0.0001), 0.0, 1.0));
    times = max(brightest(all * paint) * lit / own.y, 0.0001);
    return all * (allowed(times) / times) - light;
}
#else
vec3 returned_to(vec3 light) { return vec3(0.0); }
#endif
#ifdef RIDGES
// So much of this place is the crest of a ridge or a chipped edge. It has one streak, of what gives most there, or nobody could tell from it where that is. A faint
// lamp gives it none, and what comes from everywhere hardly any.
float ridge = 0.0;
vec3 streak = vec3(0.0);
#endif
#ifdef POLISHED
// What is polished shows each light itself, small and nearly white, in the middle of its shine. The main light it shows from where the game's drawings have it, so that it lies
// on a lid and on a forehead in the same rows as there, and the glow over a flame not far from that: it wanders to its side, but not off the lid. Like in the drawings it is
// broader across the room than high.
float ends = 0.0;  // 1 / the square of how far from its middle it ends. Whoever wants it sets that before asking for light
vec4 small_light = vec4(0.0);
float by_day = 0.0;
void add_small(vec3 way, vec3 back, vec3 colour, float much) {
    vec3 beside = (back - way) * vec3(0.45 + 0.55 * max(globe, jewel), 1.0, 1.0);
    much *= 1.0 - smoothstep(0.5, 1.0, dot(beside, beside) * ends);
    float white = 0.62 + 0.26 * mirrors;
    small_light += vec4(white + (1.0 - white) * colour / max(brightest(colour), 0.01), 1.0) * much;
}
// What comes from one side goes through a gem and gathers on the other. One sees that as a pool of light in it, and is deep where that went in.
vec4 gathers = vec4(0.0);  // the pool, and how much of all that came in (`entered`) is on this side
float entered = 0.0, strongest = 0.0;
void gather(vec3 way, vec3 normal, vec3 back, vec3 colour, float much) {
    vec3 eye = 2.0 * dot(normal, back) * normal - back;
    float there = max(dot(normal, normalize(eye - 0.95 * (way - eye * dot(way, eye)))), 0.0), most = there * there * there;
    most *= most;
    gathers += vec4(colour * (most * most), smoothstep(0.35, 1.0, there)) * much;
    entered += much;
}
#endif
float narrow(float turned, float power) { turned = clamp(turned, 0.0, 1.0); return turned / (power - power * turned + turned); }
#ifdef SMALL
// The smallest quality has no time for that. There what stands before a flame only keeps its own light away.
void add_lamp(vec4 lamp, vec4 of_lamp, float comes, float kept, vec3 beside, vec3 at, vec3 normal, vec3 back, vec3 how) {
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    vec3 colour = of_lamp.rgb * (part * part);
    kept *= 1.0 - beside.z * clamp(5.0 * near - 1.0, 0.0, 1.0);
    way /= far;
    all_lamps += colour;
    colour *= comes * (1.0 - kept);
    by_lamps += colour * (max((dot(normal, way) + how.z) / (1.0 + how.z), 0.0) * 0.8 + 0.2);
    shine += colour * (how.y * narrow(dot(back, way), how.x));
}
#else
// Where the day comes in nobody sees the shadow of a light that gives less than about a tenth of all there is at a place (kFaintShare, kPlainShare).
float is_plain(float share) { return smoothstep(0.06, 0.14, share); }
// What something keeps away is not taken off yet, for that depends on all other light. So this says how much of the colour of the lamp gets here, how much of its light comes by way of
// the walls, and what of both is kept away.
vec4 by_this = vec4(0.0);
void add_lamp(vec4 lamp, vec4 of_lamp, float comes, float kept, vec3 there, vec3 at, vec3 normal, vec3 back, vec3 how) {
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0), wide = far * max(lamp.w * 0.5, 0.0066667);
    wide = max(1.0 - wide * wide, 0.0);
    wide *= wide * dot(of_lamp.rgb, vec3(0.30, 0.59, 0.11)) * step(1.5, of_lamp.a);
    way /= far;
    fires += wide;
    // Where something large hides a flame from most of a floor, as a counter does with a hearth, the walls still have its light and throw it down there.
    float hides = there.y, counts = wide * clamp(1.4 - 2.0 * hides, 0.0, 1.0);
    usual += wide * hides;
    // A wall beside a hearth and the top of one above it would have little of that light anyway. And on its far side a body stands before the flame itself. What a stone of a
    // floor has less of on one side it has more of on the other. That is nobody's shadow, and neither is what comes back beside one.
    float faces = dot(normal.xy, way.xy), level = max(normal.z, 0.0), below = level * step(at.z, lamp.z), taken = kept * min(max(faces, 0.0) + below, 1.0);
    aside += wide * clamp((0.8 * level - 1.6) * faces, -0.5 * level, 0.8) * (1.0 - taken);
    given_back += counts * below * there.x;
    vec3 colour = of_lamp.rgb * (part * part);
    kept *= 1.0 - there.z * clamp(5.0 * near - 1.0, 0.0, 1.0);
#ifdef POLISHED
    float arrives = min(0.8 * brightest(colour), 1.0) * comes * cornered * is_outside(way * far, normal);
    if (ends > 0.0) add_small(to_glow(way * far), back, colour, arrives * (1.0 - 0.3 * kept) * how.y * (1.0 - 0.5 * by_day * (1.0 - globe)));
    strongest = max(strongest, arrives);
    if (globe > 0.0) gather(way, normal, back, 0.5 + 0.5 * colour / max(brightest(colour), 0.01), arrives);
#endif
    all_lamps += colour;
    flames += dot(colour, vec3(0.30, 0.59, 0.11)) * step(0.9, of_lamp.a);
    colour *= comes * cornered;
    float turned = max((dot(normal, way) + how.z) / (1.0 + how.z), 0.0) * 0.8 + 0.2;
    vec3 falls = colour * turned;
    filling += falls * step(of_lamp.a, 0.9);
    by_lamps += falls;
    vec3 shines = colour * ((1.0 - kept) * how.y * narrow(dot(back, way), how.x));
    shine += shines;
#ifdef RIDGES
    streak = max(streak, shines * smoothstep(0.12, 0.50, part * part));
#endif
    float comes_here = part * part * comes * cornered * turned;
    by_this = vec4(comes_here, wide, comes_here * kept, counts * taken);
}
#endif
void light_up(vec3 at, vec3 normal, float open, float key, vec2 shadow, float sharp, float wrap) {
    vec3 back = reflect(normalize(at - EyeAt), normal);
    float power = 3.0 + 110.0 * sharp * sharp * sharp;
    vec3 how = vec3(power, smoothstep(0.25, 0.55, open), wrap);
    by_lamps = all_lamps = lost = vec3(0.0);
    filling = vec3(0.0);
    fires = hidden = aside = given_back = usual = flames = 0.0;
    // What is as smooth as a mirror shows lamps, and no haze of all that is around it.
    vec3 light = key_there();
    shine = (light * (narrow(dot(back, KeyShine), power) * key * sunned * on_whole()) + Ambient * (0.16 * Strength.z * open * thrown.a * smoothstep(0.2, 1.0, back.z))) * min(8.0 - 8.0 * sharp, 1.0);
#ifdef RIDGES
    vec3 from_nowhere = shine;
    streak = vec3(0.0);
#endif
#ifdef POLISHED
    small_light = vec4(0.0);
    // Where the main light does not come it still shows the bright side of the room.
    by_day = min(dot(light, vec3(0.6)) * key * mix(0.6, 1.0, sunned) * on_whole() + of_room(open * thrown.a), 0.9);
    if (ends > 0.0 && mirrors < 0.5) add_small(as_drawn(), back, light + Ambient, by_day);
#endif
#ifndef SMALL
    vec4 of_each[8];
    for (int i = 0; i < 8; i++) of_each[i] = vec4(0.0);
#endif
    for (int i = 0; i < 4; i++) {
        // In the storm two lamps share a channel of the shadows.
        float dark = i == 0 || i == 2 ? shadow.x : shadow.y;
        if (LampColour[i].a <= 0.0) continue;
        add_lamp(LampAt[i], LampColour[i], 1.0 - dark, kept_first[i], vec3(Beside[0][i], Hides[0][i], Spills[0][i]), at, normal, back, how);
#ifndef SMALL
        of_each[i] = by_this;
#endif
    }
    for (int i = 0; i < 4; i++) {
        if (LampColour[i + 4].a <= 0.0) break;
        add_lamp(LampAt[i + 4], LampColour[i + 4], 1.0, kept_second[i], vec3(Beside[1][i], Hides[1][i], Spills[1][i]), at, normal, back, how);
#ifndef SMALL
        of_each[i + 4] = by_this;
#endif
    }
#ifdef POLISHED
    if (globe > 0.0) {
        // In that ball a lamp that is far away is as bright as one that is near. Where none comes it has some light by itself, so that one knows it in the dark, too.
        float seen = 1.0 / max(strongest, 0.10), own = 1.0 - smoothstep(0.02, 0.12, strongest);
        small_light *= seen;
        gathers *= seen;
        entered *= seen;
        add_small(as_drawn(), back, vec3(1.0), own);
        gather(as_drawn(), normal, back, vec3(1.0), own);
        gathers.rgb *= max(max(by_day, strongest), 0.6);
    } else if (jewel > 0.0) add_small(vec3(0.0), beside_its_light(normal), vec3(1.0), min(max(3.0 * by_day, strongest), 1.0));
    else if (mirrors > 0.0) add_small(as_drawn(), back, vec3(1.0), max(by_day, min(3.0 * by_day, 1.0) * (1.0 - 0.8 * min(strongest, 1.0))));
    small_light *= max(seen_of_lamps(all_lamps), 1.0);  // or something dull and white would be brighter than this
#endif
    // The light of a window is given for what is level. What faces it has more.
    // What stands upright would be the brightest thing of the room, in slivers between its edges.
    if (sunny.r + sunny.g > 0.0) sunlit = sunny * min(max(dot(normal, SunWay), 0.0) / SunWay.z, mix(0.55, 1.7, smoothstep(0.30, 0.75, normal.z)));
#ifdef SMALL
    dull = with_lamps(around(open * thrown.a) + thrown.rgb + light * (by_key(normal) * key), by_lamps, all_lamps);
    if (remains < 1.0) {
        sunned = skyed = 1.0;
        dull = as_dark(dull, with_lamps(around(min(open / crowded, 1.0) * thrown.a) + thrown.rgb + light * (by_key(normal) * key), by_lamps, all_lamps));
    }
#else
    // `whole` is the main light without its own shadow. That of the fires is not in that shadow either.
    vec2 much = key_on(normal);
    float of_fires = FromFires.y * fires / (fires + kNoSide);
    vec3 air = around(open * thrown.a), whole = light * ((much.x + much.y) * key), main = light * ((much.x * mix(sunned, 1.0, of_fires) + much.y) * key);
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
    // Around the light of a window the soft light is the day's, and close to a fire it is that of the fire (SunOnFloor::by_fires).
    float of_them = flames + 0.05, by_fires = of_them * of_them / (of_them * of_them + daylight.y * daylight.y);
    vec2 share = FromFires / (fires + kNoSide), by_them = share * by_fires;
    if (dot(kept_first + kept_second, vec4(1.0)) > 0.0) {
        // Light adds up, and each shadow takes what its own lamp gives here. Around the light of a window the share of that in all light says how much one sees of it. Of what a window
        // gives the picture shows only a part, so beside that the others are worth as much less.
        float all = dot(with_lamps(air + thrown.rgb + main, by_lamps, all_lamps), kGrey), true_all = max(all + kDaylight * daylight.x, 0.01);
        float fades = min((all + dot(sunlit, kGrey)) / true_all, 1.0), own = seen_of_lamps(all_lamps) / true_all, theirs = by_fires * all / true_all;
        float by_walls = (dot(air + filling, kGrey) * by_them.x + dot(whole, kGrey) * by_them.y) / true_all;
        for (int i = 0; i < 8; i++) {
            vec4 one = of_each[i];
            float seen = mix(is_plain(dot(LampColour[i].rgb, kGrey) * one.x * own + one.y * by_walls), 1.0, theirs) * fades;
            lost += LampColour[i].rgb * (one.z * seen);
            hidden += one.w * seen;
        }
        by_lamps -= lost;
    }
    vec2 away = by_them * hidden, gives = 1.0 - away - share * aside + by_them * given_back;
    // In a dark room it is never black in their shadows, and has the colour of the area there.
    float gone = kComesBack * dot(lost, kGrey) / max(dot(lost + by_lamps, kGrey), 0.01);
    lost = with_lamps(air * away.x + whole * away.y, lost + filling * away.x, all_lamps);
    by_lamps -= filling * (1.0 - gives.x);
    dull = with_lamps(air * gives.x + thrown.rgb + main - whole * (1.0 - gives.y), by_lamps, all_lamps) + air * (dimmed * gone);
    // As much as if no lamp were hidden here, or a place would have more of it only because it lies in a shadow.
    vec3 more = returned_to(dull + lost);
    dull += more;
    if (remains < 1.0) {
        // Where the shade of the main light and that of a lamp meet, both count.
        float before = brightest(dull);
        remains = 1.0 - Shady.y * (1.0 - sunned) * (1.0 - of_fires);
        remains *= 1.0 - 0.72 * remains * (1.0 - crowded);
        sunned = skyed = 1.0;
        dull = as_dark(dull, with_lamps(around(min(open / crowded, 1.0) * thrown.a) * gives.x + thrown.rgb + whole * gives.y, by_lamps, all_lamps) + more);
        lost *= brightest(dull) / max(before, 0.001);
    }
#endif
    if (sunny.r + sunny.g > 0.0) {
        dull += sunlit;
        vec3 by_sun = sunny * (0.5 * narrow(dot(back, SunWay), power));
        shine += by_sun;
#ifdef RIDGES
        streak = max(streak, by_sun);
#endif
    }
#ifdef RIDGES
    shine = mix(shine, streak + 0.2 * from_nowhere, ridge);
#endif
}
// Where the sun lies on something it is dazzling: limited() would leave little of that. In the shadow of a lamp just that is missing which this lamp gives there, so what is
// left is limited as it would be with all of it. A weak shadow would be lost in the pattern of a floor and takes more than that, 0.38 instead of 0.20. A strong one does not.
vec3 seen_light() {
#ifdef SMALL
    return limited(dull) + 0.36 * sunlit;
#else
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
    const float kClear = 1.4;
    vec3 all = dull + lost;
    // Where most of a floor lies in the shade of something that is a shadow no more, but how light it is there. An eye gets used to that, so all is a little lighter.
    float shaded = usual / (fires + kNoSide);
    float left = min(dot(dull, kGrey) / (max(dot(all, kGrey), 0.01) * clamp(1.12 - 1.1 * shaded, 0.3, 1.0)), 1.0);
    float seen = left * (1.0 - kClear * left * (1.0 - left)), deep = max(0.6 - seen, 0.0);
    // Close to its flame a shadow would take nearly all there is. In a lit room it leaves nearly half, because that much gets there from everything around.
    seen += Strength.z * deep * deep / (deep + 0.2);
    return dull * ((1.0 + 0.06 * shaded) * seen / max(left, 0.01) * Strength.x / (1.0 + 0.72 * max(brightest(all) - 1.0, 0.0))) + 0.36 * sunlit;
#endif
}
// Metal has bands of light and dark, and its shine has its own colour.
vec3 finished(vec3 colour, vec3 normal, float gloss, float metal) {
    vec3 body = colour * seen_light();
    if (metal > 0.0) {
        float turn = normal.x * 0.9 + normal.y * 0.5 - normal.z * 0.7;
        float band = smoothstep(-0.55, -0.25, turn) * (1.0 - smoothstep(-0.15, 0.10, turn)) + 0.55 * smoothstep(0.30, 0.55, turn);
        body *= 1.0 + metal * (band * 0.75 - 0.42);
    }
    vec3 bright = shine * mix(vec3(1.0), colour * 1.8, metal) * (gloss * Strength.y), lit = shoulder(body);
    lit += (1.0 - lit * 0.5) * (1.0 - exp(-bright));
    return metal > 0.0 ? gilded(lit, body + bright, colour, metal) : lit;
}
// Whether a colour is that of a flame.
float burns(vec3 colour) { return smoothstep(0.30, 0.55, colour.r - colour.b) * smoothstep(0.80, 0.95, colour.r); }
// A surface with a slope across and down its picture.
vec3 tilted(vec3 normal, vec2 slope) {
    vec3 side = vec3(sqrt(max(1.0 - normal.x * normal.x, 0.0)), 0.0, -normal.x);
    vec3 down = vec3(0.0, sqrt(max(1.0 - normal.y * normal.y, 0.0)), -normal.y);
    return normalize(normal + side * slope.x + down * slope.y);
}
)";

// A picture over a rectangle.
constexpr const char* kPlainVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 place;
varying vec4 tint;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
    tint = in_Colour;
}
)";

}  // namespace beyond
