// The shaders of what light does between walls: which lamps a place sees (lamp_shade.h), and what the floors throw back
// (thrown_light.h). How it falls in through windows is in window_shaders.h.
#pragma once

namespace beyond {

// How much of the light of four lamps does not arrive so high above a floor. `until` is what that place of their canvas says (FireShade::coded).
constexpr const char* kKeptThere = R"(
vec4 kept_there(vec4 until, float high) { return clamp(until * 2.0 + max(until - 0.5, 0.0) * 21.6 - high * 0.2, 0.0, 1.0); }
)";
// The other way round: until that height there is none of it, where so much of the flame is covered. At the edge of a shadow that is only so on the floor. What `climbs` has all of
// the floor's part before it starts to rise, or its edge would have a line in it.
constexpr const char* kKeptUntil = R"(
float kept_until(float high, float covered, float climbs) { return min(high, 5.0) * min(covered * (1.0 + 0.4 * climbs), 1.0) * 0.1 + max(high - 5.0, 0.0) * smoothstep(0.71, 1.0, covered) / 118.0; }
)";
// For bodies, at a place on the canvas of the shadows. Below these lies what of the light of each lamp does not arrive (Shadows::add_walls).
constexpr const char* kKeptFromBody = R"(
uniform float KeptHere;     // how much of it counts: 0 where it is not known for the floor below, and never all, because some light gets around a body from all sides
#ifdef BEST
#define PAIRS 4
#else
#define PAIRS 2
#endif
// That canvas has one number for a place, up to which height it is dark. So on a bed or a table the edge of a shadow would be hard and ragged, however soft it is on the floor
// beside them. Some places around are asked instead, up to two or three pixels of the room away. `pixel` is one of these on the canvas.
vec4 kept_around(vec2 on, vec2 pixel, float high) {
    vec2 way = vec2(0.5, 1.3);
    vec4 all = vec4(0.0);
    for (int i = 0; i < PAIRS; i++) {
        all += kept_there(texture2D(Shadow, on + way * pixel), high) + kept_there(texture2D(Shadow, on - way * pixel), high);
        way = 1.3 * vec2(0.38 * way.x - 0.92 * way.y, 0.92 * way.x + 0.38 * way.y);
    }
    return all / float(2 * PAIRS);
}
void find_kept(vec2 on, vec2 pixel, float high) {
    if (KeptHere <= 0.0) return;
    on = vec2(on.x * 0.5, 0.2666667 + on.y * 0.5);
    kept_first = kept_around(on, pixel, high) * KeptHere;
    if (LampColour[4].a > 0.0) kept_second = kept_around(vec2(on.x + 0.5, on.y), pixel, high) * KeptHere;
}
)";
// And for the corners of what grows
constexpr const char* kKeptFromPlant = R"(
vec4 kept_first = vec4(0.0), kept_second = vec4(0.0);
#ifdef CORNERS_READ
uniform sampler2D Shadow;
uniform float KeptHere;
void find_kept(vec2 on, float high) {
    if (KeptHere <= 0.0) return;
    on = vec2(on.x * 0.5, 0.2666667 + on.y * 0.5);
    kept_first = kept_there(texture2DLod(Shadow, on, 0.0), high) * KeptHere;
    if (LampColour[4].a > 0.0) kept_second = kept_there(texture2DLod(Shadow, vec2(on.x + 0.5, on.y), 0.0), high) * KeptHere;
}
#else
void find_kept(vec2 on, float high) {}
#endif
)";
// For somebody who is wide enough to stand in a shadow with a half of him: at his left end and at his right one.
constexpr const char* kKeptFromFigure = R"(
uniform vec4 UntilFirst[2], UntilSecond[2];
uniform vec2 Across;        // where the first one is, and 1 / how far it is to the other
void find_kept(vec3 at, float high) {
    const float kCounts = 0.8;  // ShadeOfLamps::kForFigures
    float right = clamp((at.x - Across.x) * Across.y, 0.0, 1.0);
    kept_first = kept_there(mix(UntilFirst[0], UntilFirst[1], right), high) * kCounts;
    kept_second = kept_there(mix(UntilSecond[0], UntilSecond[1], right), high) * kCounts;
}
)";

// What of the light from windows arrives on a floor. A canvas that is so coarse needs none of its pattern.
constexpr const char* kFromWindows = R"(
#ifdef FULL
vec3 from_windows(vec3 at, vec4 dark) { return sun_at(at, 2.5) * (comes_in(at.xy, 0.0) * (1.0 - 0.92 * Settled * dark.a)); }
#else
vec3 from_windows(vec3 at, vec4 dark) { return sun_of(dark); }
#endif
)";
// What of the light on a floor comes back from it, in its colour, and whether there is a floor and no wall.
constexpr const char* kThrownFragment = R"(
varying vec2 place;             // in the room
uniform sampler2D gm_BaseTexture;
uniform sampler2D Shade;        // the canvas of the shadows, where that has the light from windows,
uniform sampler2D Kept;         // that of what stands before the lamps,
uniform sampler2D Walls;        // and the map of the walls
uniform vec4 Flat, Canvas;
uniform vec2 FlatSize;
uniform vec4 OnFloor, OnKept, OnMap;  // where a place in the room is on each of them. The first two numbers of the last one are taken away before
uniform vec3 Floor;             // its height, whether it is the lower one, and how far the pictures of the last four lamps lie from the first
vec3 flat_at(vec2 aside) {
    vec2 at = clamp(place + aside - Flat.xy, vec2(0.5), FlatSize) + Flat.zw;
    vec4 pixel = texture2D(gm_BaseTexture, at * Canvas.xy);
    return pixel.rgb * pixel.a;
}
void main() {
    vec4 far = texture2D(Walls, (place - OnMap.xy) * OnMap.zw), dark = vec4(0.0);
    vec2 reach = still_at(place, 0.0);
#ifndef FULL
    dark = texture2D(Shade, OnFloor.xy + place * OnFloor.zw);
#endif
    dark.a = 1.0 - reach.x;
    float free = OnMap.z > 0.0 ? smoothstep(0.40, 0.60, Floor.y > 0.5 ? min(far.r, far.g) : far.r) : 1.0;
    vec3 colour = (flat_at(vec2(-1.0, -1.0)) + flat_at(vec2(1.0, -1.0)) + flat_at(vec2(-1.0, 1.0)) + flat_at(vec2(1.0, 1.0))) * 0.25;
    vec4 first = 1.0 - kept_there(texture2D(Kept, OnKept.xy + place * OnKept.zw), 0.0), second = 1.0 - kept_there(texture2D(Kept, OnKept.xy + vec2(Floor.z, 0.0) + place * OnKept.zw), 0.0);
    vec3 light = Ambient * 0.35 + Key * (KeyFrom.z * (1.0 - SunFall.w * dark.a) * moonlight(place)) + on_warm(from_windows(vec3(place, Floor.x), dark), colour);
    for (int i = 0; i < 8; i++) {
        vec3 way = LampAt[i].xyz - vec3(place, Floor.x);
        float away = max(length(way), 1.0), near = away * LampAt[i].w, part = max(1.0 - near * near, 0.0) * step(0.1, LampColour[i].a);
        float seen = i == 0 ? first.r : i == 1 ? first.g : i == 2 ? first.b : i == 3 ? first.a : i == 4 ? second.r : i == 5 ? second.g : i == 6 ? second.b : second.a;
        light += LampColour[i].rgb * (part * part * seen * (0.2 + 0.8 * max(way.z / away, 0.0)));
    }
    gl_FragColor = vec4(toned(colour, vec3(1.0)) * light * (0.5 * free), free * (0.6 + 0.4 * reach.y));
}
)";

// A leaf or a twig in the shadow of a tree (bough_grower.h), drawn with kTouchVertex. Its edge is as soft as a pixel of the canvas, so that it can sway.
constexpr const char* kBoughFragment = R"(
varying vec4 touch;             // along it and across it, from -1 to 1, how far it is to the side of the light before which it hangs (leaf_shade.h), and how wide its edge is
uniform float Much;
void main() {
    float inside = clamp((touch.z - 0.5) * 16.0, 0.0, 1.0);
    gl_FragColor = vec4(0.0, 0.0, 0.0, Much * inside * smoothstep(0.0, touch.w, 1.0 - touch.x * touch.x - abs(touch.y)));
}
)";

// How a shader reads all of it. In the best qualities it lies on the canvas of the shadows, below them, and `on` is a place on that. In the others
// each has its own.
constexpr const char* kBetweenWalls = R"(
#ifdef FULL
vec4 kept_on(vec2 on, float second) { return texture2D(Shadow, vec2((on.x + second) * 0.5, 0.2666667 + on.y * 0.5)); }
// A wall at the lower edge of the picture asks for the floor before it, which is no more on the canvas. So it gets the last row of its floor, and not what lies below that
vec4 thrown_on(vec2 on) { return texture2D(Shadow, vec2(on.x * 0.25, 0.4 + clamp(on.y, 0.0018, 0.2648) * 0.25)); }
#else
uniform sampler2D Kept;
uniform sampler2D Thrown;
uniform vec4 OnKept, OnThrown;
vec4 kept_on(vec2 at, float second) { return texture2D(Kept, OnKept.xy + vec2(second * 0.5, 0.0) + at * OnKept.zw); }
vec4 thrown_on(vec2 at) { return texture2D(Thrown, OnThrown.xy + at * OnThrown.zw); }
#endif
uniform vec3 Between;       // 0 where nothing keeps light of lamps away, or how much more light from everywhere walls have than floors. Then how much gets into a corner,
                            // and how much is thrown back, which is 0 without walls
vec4 until_first = vec4(0.0), until_second = vec4(0.0);  // so high it is kept there, for who asks again (polish_shaders.h)
// `before` is the place on the floor before it, for what stands upright.
void see_walls(vec2 on, vec2 before, float high) {
    if (Between.x <= 0.0) return;
    until_first = kept_on(on, 0.0);
    kept_first = kept_there(until_first, high);
    if (LampColour[4].a > 0.0) until_second = kept_on(on, 1.0), kept_second = kept_there(until_second, high);
    if (Between.z <= 0.0) return;
    thrown = thrown_on(before);
    // Close to the floor there is more of what comes back from it, and further up more of all other light.
    thrown.rgb *= Between.z * exp2(high * -0.06);
    thrown.a = mix(mix(Between.y, 1.0, min(high * 0.012, 0.4)), 1.0, smoothstep(0.30, 0.92, thrown.a));
    raised = mix(1.0, Between.x, min(high * 0.1, 1.0));
}
)";

// What comes back from everything that is lit (returned_light.h), on the canvas of the shadows beside what the floors throw back. `on` is a place on that, and the four
// pictures there are for both floors: what is level, and what faces the east, the south and the west. Here, too, a wall may ask for a floor that is out of the picture.
constexpr const char* kReturned = R"(
vec3 returned_on(vec2 on, float face) {
    return texture2D(Shadow, vec2(0.25 + (on.x - step(0.5, on.x) * 0.5 + face * 0.5) * 0.25, 0.4 + clamp(on.y, 0.0018, 0.2648) * 0.25)).rgb * 2.0;
}
// What faces the north sees about what a floor sees, and less of it.
float side_of(vec2 way) { return abs(way.x) < abs(way.y) ? 2.0 * step(0.0, way.y) : 2.0 - sign(way.x); }
// It gets as far up as the walls do. Their edge looks at the opposite one, and nothing is over their tops.
float returned_up(float high) { return 1.0 - 0.6 * smoothstep(22.0, 34.0, high); }
float returned_level(float high) { return 1.0 - smoothstep(24.0, 33.0, high); }
float lacking(vec3 back) { return 1.0 - clamp(brightness(back) / max(brightness(Taken.rgb), 0.01), 0.0, 1.0); }
// Right over lava the air glows as well, so its light is there on black stone, too.
const vec3 kHotAir = vec3(0.46, 0.18, 0.02), kRedAir = vec3(0.50, 0.07, 0.02);
)";

// The same for the corners of what stands between walls, in the lighter qualities. A system may have no textures for them: there walls let all
// light through, and nothing comes back from a floor.
constexpr const char* kKeptAtCorners = R"(
uniform vec3 Between;       // as above
#ifdef CORNERS_READ
uniform sampler2D Kept;
uniform sampler2D Thrown;
uniform vec4 OnKept, OnThrown;
const vec3 kGrey = vec3(0.30, 0.59, 0.11);
float thrown = 0.0;         // how much light comes back from the floor before it
float see_walls(vec2 at, vec2 before, float high) {
    if (Between.x <= 0.0) return 1.0;
    kept_first = kept_there(texture2DLod(Kept, OnKept.xy + at * OnKept.zw, 0.0), high);
    kept_second = kept_there(texture2DLod(Kept, OnKept.xy + vec2(0.5, 0.0) + at * OnKept.zw, 0.0), high);
    raised = mix(1.0, Between.x, min(high * 0.1, 1.0));
    // The better qualities follow what comes back from all floors and walls (returned_light.h). Here the floor before a wall stands for that, eight times
    // as light as it is, and further up a little more than three times.
    vec4 back = texture2DLod(Thrown, OnThrown.xy + before * OnThrown.zw, 0.0);
    thrown = dot(back.rgb, kGrey) * Between.z * (3.2 + 4.8 * clamp((34.0 - high) / 12.0, 0.0, 1.0));
    // Less light from everywhere gets into a corner, where there is little floor around.
    return mix(mix(Between.y, 1.0, min(high * 0.012, 0.4)), 1.0, clamp((back.a - 0.30) / 0.62, 0.35, 1.0));
}
// There it has a limit, a tint of its own, and takes the place of most of the light from no side. Here that light stays, so only what is more than that
// makes a wall lighter, up to the same limit, and nothing gets darker.
vec3 with_returned(vec3 light, float open) {
    float left = with_lamps(vec3(1.0), vec3(0.0), all_lamps).g;  // of what comes from no side, beside a lamp
    float more = (thrown - 0.75 * dot(around(open), kGrey)) * left / max(dot(light, kGrey), 0.0001);
    return light * allowed(1.0 + max(more, 0.0));
}
#else
float see_walls(vec2 at, vec2 before, float high) {
    if (Between.x > 0.0) raised = mix(1.0, Between.x, min(high * 0.1, 1.0));
    return 1.0;
}
vec3 with_returned(vec3 light, float open) { return light; }
#endif
)";

}  // namespace beyond
