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

// Pictures of made_pictures.h. All of them go on past their edges. The fine structures, grass, pebbles and what lies on the ground are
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
)";

// All light at a point (lighting.h). The first four lamps have shadows, two in each channel of the canvas.
constexpr const char* kLight = R"(
uniform vec4 LampAt[8];      // the place, and 1 / its reach
uniform vec4 LampColour[8];  // and 1 if there is one, 2 if one sees its flame, 3 if there are two of them side by side, or 0.5 if it fills the room from nowhere (Lamp::broad)
uniform vec3 Ambient, Key, KeyFrom, KeyShine;  // the way to the main light, and to where one sees it in what shines
uniform vec3 EyeAt;
uniform vec3 Strength;       // of all light, of what shines, and of the surroundings in that: there are none in the dark
uniform float KeyBack;       // how much of the main light ground and sky throw back at what faces us and turns away from it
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
float by_key(vec3 normal) { return max(dot(normal, KeyFrom), 0.0) * sunned + KeyBack * max(normal.y, 0.0); }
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
    open *= skyed;
    vec3 all = Ambient * (open * raised * mix(vec3(1.0), Dusk, (1.0 - open) * (1.0 - open)));
    vec3 part = mix(Taken.rgb, Ambient * (brightness(Taken.rgb) / max(brightness(Ambient), 0.01)), lacks);
    vec3 left = max(all - part * mix(open, 1.0, upright), all * 0.25);
    given = all - left;
    return left;
}
#else
vec3 around(float open) {
    open *= skyed;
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
// Beside a flame all is golden. Further out its light has met walls and floors and is nearly white, so there everything shows its own colour.
float dimmed = 0.0;  // so much of the light from everywhere they take the place of
vec3 with_lamps(vec3 air, vec3 lamps, vec3 all) {
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
    float dark = 1.0 - Strength.z, much = dot(all, kGrey), near = smoothstep(0.0, 0.36, much);
    lamps = mix(lamps, vec3(dot(lamps, kGrey)), (0.58 + 0.32 * dark) * (1.0 - smoothstep(0.6, 2.7, much * (2.0 - dark))));
    dimmed = 0.72 * dark * near;
    return air * (1.0 - dimmed) + lamps * mix(1.0, (0.70 + 0.50 * much) * near / max(much, 0.02), dark);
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
void add_dull(vec4 lamp, vec4 colour, float arrives, vec3 at, vec3 normal, float wrap) {
    if (colour.a <= 0.0) return;
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = 1.0 - near * near;
    if (part <= 0.0) return;
    vec3 light = colour.rgb * (part * part);
    all_lamps += light;
    by_lamps += light * (arrives * (max((dot(normal, way) / far + wrap) / (1.0 + wrap), 0.0) * 0.8 + 0.2));
}
vec3 dull_light(vec3 at, vec3 normal, float open, float key, float wrap) {
    by_lamps = all_lamps = vec3(0.0);
    for (int i = 0; i < 4; i++) add_dull(LampAt[i], LampColour[i], 1.0 - kept_first[i], at, normal, wrap);
    for (int i = 0; i < 4; i++) add_dull(LampAt[i + 4], LampColour[i + 4], 1.0 - kept_second[i], at, normal, wrap);
    return with_lamps(around(open) + Key * (by_key(normal) * key), by_lamps, all_lamps);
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
// From the grey in it to its brightest part, and that part.
vec2 fullness(vec3 colour) { float top = max(brightest(colour), 0.0001); return vec2(top - min(colour.r, min(colour.g, colour.b)), top); }
// Each place has this limit for itself, so what is dark stays darker than the rest: the foot of a wall and its corners. And stone stays the stone that it is: `had` is
// the light it was seen in before, and it takes no more than a tint of another colour. More light makes a full colour paler and not fuller, as much as it needs for
// that: blue light on blue stone would be a blue that nothing else has there.
vec3 returned_to(vec3 light) {
    const float kTint = 0.17;
    if (brightest(comes_back) <= 0.0) return vec3(0.0);
    vec3 had = light + given, all = light + with_lamps(comes_back, vec3(0.0), all_lamps);
    float times = max(brightness(all * paint) / max(brightness(had * paint), 0.0001), 0.0001), lit = allowed(times);
    had *= lit;
    all *= lit / times;
    vec2 own = fullness(had * paint);
    all = mix(had, all, min(kTint * own.y / fullness((all - had) * paint).x, 1.0));
    // A pure colour has no grey in it and gets none.
    float full = own.x / own.y, grey = 1.0 - full;
    full = full * mix(1.0, inversesqrt(max(lit, 1.0)), min(4.0 * grey, 1.0)) + kTint * grey * grey;
    vec3 seen = all * paint, pale = all * clamp(brightness(seen) / max(seen, 0.0001), 0.5, 2.0);
    vec2 now = fullness(seen), less = now - fullness(pale * paint);
    all = mix(all, pale, clamp((now.x - full * now.y) / max(less.x - full * less.y, 0.0001), 0.0, 1.0));
    times = max(brightest(all * paint) * lit / own.y, 0.0001);
    return all * (allowed(times) / times) - light;
}
#else
vec3 returned_to(vec3 light) { return vec3(0.0); }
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
void add_lamp(vec4 lamp, vec4 of_lamp, float comes, float kept, vec3 beside, vec3 at, vec3 normal, vec3 back, vec3 how) {
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0), wide = far * max(lamp.w * 0.5, 0.0066667);
    wide = max(1.0 - wide * wide, 0.0);
    wide *= wide * dot(of_lamp.rgb, vec3(0.30, 0.59, 0.11)) * step(1.5, of_lamp.a);
    way /= far;
    fires += wide;
    // Where something large hides a flame from most of a floor, as a counter does with a hearth, the walls still have its light and throw it down there.
    float hides = beside.y, counts = wide * clamp(1.4 - 2.0 * hides, 0.0, 1.0);
    usual += wide * hides;
    // A wall beside a hearth and the top of one above it would have little of that light anyway. And on its far side a body stands before the flame itself. What a stone of a
    // floor has less of on one side it has more of on the other. That is nobody's shadow, and neither is what comes back beside one.
    float faces = dot(normal.xy, way.xy), level = max(normal.z, 0.0), below = level * step(at.z, lamp.z), taken = kept * min(max(faces, 0.0) + below, 1.0);
    hidden += counts * taken;
    aside += wide * clamp((0.8 * level - 1.6) * faces, -0.5 * level, 0.8) * (1.0 - taken) - counts * below * beside.x;
    vec3 colour = of_lamp.rgb * (part * part);
    kept *= 1.0 - beside.z * clamp(5.0 * near - 1.0, 0.0, 1.0);
    all_lamps += colour;
    colour *= comes * cornered;
    vec3 falls = colour * (max((dot(normal, way) + how.z) / (1.0 + how.z), 0.0) * 0.8 + 0.2);
    filling += falls * step(of_lamp.a, 0.9);
    by_lamps += falls * (1.0 - kept);
    lost += falls * kept;
    shine += colour * ((1.0 - kept) * how.y * narrow(dot(back, way), how.x));
}
#endif
void light_up(vec3 at, vec3 normal, float open, float key, vec2 shadow, float sharp, float wrap) {
    vec3 back = reflect(normalize(at - EyeAt), normal);
    float power = 3.0 + 110.0 * sharp * sharp * sharp;
    vec3 how = vec3(power, smoothstep(0.25, 0.55, open), wrap);
    by_lamps = all_lamps = lost = vec3(0.0);
    filling = vec3(0.0);
    fires = hidden = aside = usual = 0.0;
    // What is as smooth as a mirror shows lamps, and no haze of all that is around it.
    shine = (Key * (narrow(dot(back, KeyShine), power) * key * sunned) + Ambient * (0.16 * Strength.z * open * thrown.a * smoothstep(0.2, 1.0, back.z))) * min(8.0 - 8.0 * sharp, 1.0);
    for (int i = 0; i < 4; i++) {
        // In the storm two lamps share a channel of the shadows.
        float dark = i == 0 || i == 2 ? shadow.x : shadow.y;
        if (LampColour[i].a > 0.0) add_lamp(LampAt[i], LampColour[i], 1.0 - dark, kept_first[i], vec3(Beside[0][i], Hides[0][i], Spills[0][i]), at, normal, back, how);
    }
    for (int i = 0; i < 4; i++) {
        if (LampColour[i + 4].a <= 0.0) break;
        add_lamp(LampAt[i + 4], LampColour[i + 4], 1.0, kept_second[i], vec3(Beside[1][i], Hides[1][i], Spills[1][i]), at, normal, back, how);
    }
#ifdef SMALL
    dull = with_lamps(around(open * thrown.a) + thrown.rgb + Key * (by_key(normal) * key), by_lamps, all_lamps);
    if (remains < 1.0) {
        sunned = skyed = 1.0;
        dull = as_dark(dull, with_lamps(around(min(open / crowded, 1.0) * thrown.a) + thrown.rgb + Key * (by_key(normal) * key), by_lamps, all_lamps));
    }
#else
    // `whole` is the main light without its own shadow. That of the fires is not in that shadow either.
    float level = max(dot(normal, KeyFrom), 0.0), behind = KeyBack * max(normal.y, 0.0), of_fires = FromFires.y * fires / (fires + kNoSide);
    vec3 air = around(open * thrown.a), whole = Key * ((level + behind) * key), main = Key * ((level * mix(sunned, 1.0, of_fires) + behind) * key);
    vec2 share = FromFires / (fires + kNoSide), away = share * hidden, gives = 1.0 - share * (hidden + aside);
    // In a dark room it is never black in their shadows, and has the colour of the area there.
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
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
        // It is given for what is level. What faces it has more.
        // What stands upright would be the brightest thing of the room, in slivers between its edges.
        sunlit = sunny * min(max(dot(normal, SunWay), 0.0) / SunWay.z, mix(0.55, 1.7, smoothstep(0.30, 0.75, normal.z)));
        dull += sunlit;
        shine += sunny * (0.5 * narrow(dot(back, SunWay), power));
    }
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
    body = shoulder(body);
    vec3 bright = shine * mix(vec3(1.0), colour * 1.8, metal) * (gloss * Strength.y);
    return body + (1.0 - body * 0.5) * (1.0 - exp(-bright));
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
