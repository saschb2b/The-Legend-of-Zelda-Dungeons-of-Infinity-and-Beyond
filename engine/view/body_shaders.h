// The shaders of scenery: boxes, cards that face the camera and crowns of leaves. solids.h says what their corners carry.
#pragma once

namespace beyond {

// The game's pictures are dark where it is dark. What this view paints itself is as dark as they are beside it (Lighting::shown_at). That needs
// kLight.
constexpr const char* kGameLight = R"(
uniform vec4 Patches[12];   // of the light in dark rooms: the middle, 1 / its reach, and Lighting::Patch::hangs. The first without a reach is the end
uniform vec3 PatchHues[12]; // and how bright it is there. A red one shows only what is red of a grey stone
uniform vec3 Everywhere;    // what all of them give to every place together, however far away they are
float room_is_lit() { return clamp((Strength.z - 0.08) / 0.92, 0.0, 1.0); }
// How much the game shows of a place. No shades are drawn on what has only a colour, and between lamps on all sides it would have none. So a side
// that looks to where that light comes from gets more of it than a floor, and one that turns away less. What the flat picture draws further away from
// everything in the room than it stands here gets less, too.
float turns_there = 1.0;  // the last of these sides
const float kNoWall = -1000.0;
// `high` over the floor is what may be on a wall. The flat picture draws a wall three tiles deep, and here it stands. So beside a lamp that hangs there both are far
// from where they are in that picture: what counts is how far they are from each other on the wall, and that the lamp is before it.
vec3 shown_from(vec2 place, float further, float high, vec3 normal) {
    float open = room_is_lit(), all = max(Everywhere.r, max(Everywhere.g, Everywhere.b));
    if (open > 0.99) return vec3(1.0);
    vec3 lit = Everywhere;
    vec2 from = vec2(0.0);
    for (int i = 0; i < 12; i++) {
        if (Patches[i].z <= 0.0) break;
        vec2 way = Patches[i].xy - place;
        // Never below 0, and nobody leaves out the rest of the round: some compilers take the root all the same, and all of this place is black then.
        float far = length(vec3(way, further)), off = far;
        if (high > kNoWall && Patches[i].w != 0.0) {
            const float kLampHigh = 20.0, kDrawn = 1.2;  // so much longer is a wall in that picture
            vec2 hangs = Patches[i].w > 500.0 ? vec2(Patches[i].w - 1000.0, 0.0) : vec2(0.0, Patches[i].w), inwards = sign(hangs), to_lamp = way + hangs;
            float below = kLampHigh - high, on_wall = 1.0 - smoothstep(8.0, 20.0, 6.0 - dot(to_lamp, inwards));
            way = mix(way, to_lamp, on_wall);
            far = mix(far, length(vec2(dot(to_lamp, inwards.yx), kDrawn * below)), on_wall);
            off = mix(off, length(vec3(to_lamp, below)), on_wall);
        }
        float left = max(1.0 - far * Patches[i].z, 0.0), much = left * left * sqrt(left);
        lit += PatchHues[i] * much;
        much *= max(PatchHues[i].r, max(PatchHues[i].g, PatchHues[i].b));
        all += much;
        from += way * (much / max(off, 8.0));
    }
    turns_there = max(0.45 + 0.55 * normal.z + 0.75 * dot(normal.xy, from) / max(all, 0.001), 0.2);
    return mix(min(lit, vec3(1.0)) * turns_there, vec3(1.0), open);
}
vec3 shown_further(vec2 place, float further, vec3 normal) { return shown_from(place, further, kNoWall, normal); }
vec3 shown_there(vec2 place, vec3 normal) { return shown_further(place, 0.0, normal); }
#ifdef AROUND
// The stones over the game's wall (closed_walls.h) have the colour of a pixel far below them, and with it the light of a door or a lamp that falls there.
// So much of that gets as far up as they are.
float left_above(vec3 place) {
    float open = room_is_lit(), up = place.z - 34.0, here = max(Everywhere.r, max(Everywhere.g, Everywhere.b)) + 0.004, there = here;
    if (up < 0.5 || open > 0.99) return 1.0;
    for (int i = 0; i < 12; i++) {
        if (Patches[i].z <= 0.0) break;
        vec2 way = Patches[i].xy - place.xy, left = max(1.0 - vec2(length(way), length(vec3(way, up))) * Patches[i].z, vec2(0.0));
        left *= left * sqrt(left) * max(PatchHues[i].r, max(PatchHues[i].g, PatchHues[i].b));
        here += left.x;
        there += left.y;
    }
    return mix(there / here, 1.0, open);
}
#endif
// Soft light (`form` says which) is there as far as the room is, and some of it in the dark, too: all of it there, and hardly any where other light is.
vec3 gleams_by(float which, vec2 place, float day) {
    vec3 shown = shown_there(place, vec3(0.0, 0.0, 1.0));
    return which > 8.5 ? 1.0 - 0.85 * day * shown : shown;
}
#define gleams_there(which, place) gleams_by(which, place, 1.0 - Soaked.z)
// It has what is high further up. So the frame of a door hardly gets any of the small light in it, and what stands between large ones as much as below.
vec3 shown_high(vec3 place, vec3 normal) { return shown_from(place.xy, 0.6 * max(place.z, 0.0), place.z, normal); }
float much_shown(vec2 place, vec3 normal) { return dot(shown_there(place, normal), vec3(0.30, 0.59, 0.11)); }
// What has the colour of one pixel of those pictures would be as dark everywhere as the place of that pixel, a tomb as its far edge. The game shows
// `there` of that. So much lighter or darker is another place.
float beside(float there, vec2 place, vec3 normal) {
    float much = much_shown(place, vec3(0.5 * normal.xy, 0.5 + 0.5 * normal.z)) / there;
    return clamp(much, 0.6 * clamp(much / turns_there, 0.1, 1.0), 4.0);
}
)";

constexpr const char* kBodyCorner = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Flat;      // the part of the room that the flat pictures show begins here, and there on their canvas, in its pixels
uniform vec2 Over;      // from there to the picture of what lies over the player
uniform vec2 Wind;      // time and strength
uniform vec3 Stands;    // where a thing stands whose corners start at 0. 0 for scenery
uniform vec2 LentFrom;  // where the picture of a long one begins in the room, which has its colours from one place of that. 0 for all others
uniform vec4 Tumbled;   // how it is turned (turn.h). 0 for whatever stands. Its last number is below 0 if one sees it from below: its faces point down then
bool is_tumbled() { return Tumbled.x > 0.0 || Tumbled.x < 0.0 || Tumbled.y > 0.0 || Tumbled.y < 0.0 || Tumbled.z > 0.0 || Tumbled.z < 0.0; }
vec3 tumbled(vec3 way) { return is_tumbled() ? way + 2.0 * cross(Tumbled.xyz, cross(Tumbled.xyz, way) + Tumbled.w * way) : way; }
uniform vec4 Vane;      // the pole of the weathercock (weathercock.h), how far the bird has turned on that, and its wheel around the axle. Or how something
                        // in the arcade moves (Motion): around which place and height it rocks, how far it has, and how much it has risen
bool vane_moves() { return Vane.x > 0.0 || Vane.x < 0.0 || Vane.y > 0.0 || Vane.y < 0.0 || Vane.z > 0.0 || Vane.z < 0.0 || Vane.w > 0.0 || Vane.w < 0.0; }
varying vec2 at;        // its picture on the canvas, in pixels
float flags = 0.0, kind = 0.0, card = 0.0, rise = 0.0, blow = 0.0, plain = 0.0, lies = 0.0;
vec2 taken = vec2(0.0); // the place in the room that its colour is from
float painted = 0.0;    // 1: its colour is one of this view (Props::kOnCanvas), and not from the game's pictures
vec3 foot = vec3(0.0);  // where that corner is without wind
float turns = 0.0;      // 1 for that bird, 2 for its wheel, 3 for what rocks and 4 for what rises
vec3 grown = vec3(0.0, 0.0, -1.0);  // of wood in one colour: where on its piece that corner is, and 1 for a cut end or 2 for bark (wood_grain.h). Below 0: nobody has said it
vec3 turned_by(float angle, vec3 axis, vec3 way) { return way * cos(angle) + cross(axis, way) * sin(angle) + axis * (dot(axis, way) * (1.0 - cos(angle))); }
vec3 turned_with(vec3 way) {
    if (turns > 2.5) return turns > 3.5 ? way : turned_by(Vane.z, vec3(0.0, 1.0, 0.0), way);
    return turned_by(Vane.z, vec3(0.0, 0.0, 1.0), turns > 1.5 ? turned_by(Vane.w, AXLE, way) : way);
}
// Its place in the room, moved by the wind. That of a card is the one of its foot, and `rise` its height above that.
vec3 place() {
    flags = floor(in_Colour.a * 255.0 + 0.5);
    kind = mod(flags, 32.0);
    card = mod(floor(flags / 32.0), 2.0);
    rise = floor(in_Colour.b * 255.0 + 0.5) * card;
    blow = 0.0;
    foot = tumbled(in_Position) + Stands;
    vec2 drawn = in_TextureCoord;
    // It has the colour of one pixel (Modeller::kPlain).
    plain = step(32768.0, drawn.y);
    drawn.y -= plain * 65536.0;
    turns = floor(drawn.y / 65536.0);
    if (turns > 0.5) {
        drawn.y -= turns * 65536.0;
        if (vane_moves()) {
            vec3 pole = vec3(Vane.xy, 0.0), middle = pole + (turns > 1.5 ? WHEEL_AT : vec3(0.0));
            if (turns > 2.5) middle = Stands + vec3(Vane.x, 0.0, Vane.y);
            foot = turns > 2.5 ? middle + turned_with(foot - middle) + vec3(0.0, 0.0, Vane.w) : pole + turned_with(foot - middle) + turned_by(Vane.z, vec3(0.0, 0.0, 1.0), middle - pole);
        }
    }
    if (plain > 0.5 && drawn.y >= 32768.0) {
        vec2 canvas = vec2(floor(drawn.x / 65536.0) * 65536.0, 32768.0), pixel = drawn - canvas, high = floor(pixel / 2048.0);
        vec2 said = floor((high + fract(pixel)) * vec2(64.0, 128.0) + 0.5);
        grown = said.y < 1024.0 ? vec3(said / vec2(4.0, 8.0), 0.0) : said.x < 640.0 ? vec3(said.x / 4.0, said.y / 8.0 - 128.0, 2.0) : vec3((said - vec2(1024.0, 1536.0)) / 8.0, 1.0);
        pixel = floor(pixel - high * 2048.0) + 0.5;
        // Of its place only this is left. It is the one that the picture shows, or the one in the paint box.
        pixel = canvas.x < 98304.0 ? Flat.xy + mod(pixel - Flat.xy + 512.0, 2048.0) - 512.0 : vec2(pixel.x, PAINT_BOX + mod(pixel.y - PAINT_BOX, 2048.0));
        drawn = vec2(canvas.x, 0.0) + pixel;
    }
    vec3 stands = foot;
    lies = mod(floor(flags / 64.0), 2.0);
    if (kind == 19.0 && flags > 191.5) lies = 0.0;  // kJewel
    if (Wind.y > 0.0 && lies * card > 0.5) {
        float high = rise / 32.0, beat = sin(Wind.x * 0.085 + foot.x * 0.12 + rise * 0.07);
        blow = gust(foot.xy, Wind.x) * Wind.y;
        stands.x -= min(high * high, 2.4) * (Wind.y * 0.5 + 2.2 * blow + 0.8 * beat * (0.3 * Wind.y + blow));
    }
    lies *= 1.0 - card;
    painted = step(98304.0, drawn.x);
    if (painted > 0.5) {
        at = drawn - vec2(131072.0, 0.0);
    } else {
        taken = drawn - vec2(65536.0 * step(32768.0, drawn.x), 0.0) + LentFrom;
        if (drawn.x > 32768.0) drawn += Over - vec2(65536.0, 0.0);
        at = drawn - Flat.xy + Flat.zw;
    }
    return stands;
}
)";

constexpr const char* kBodyVertex = R"(
uniform vec3 Lean;      // what a pixel of height adds to the place of what stands like a card
uniform vec2 Shaded;    // how much of the main light walls keep from a thing, and how dark the way is that it stands in
uniform float Own;      // how much a thing keeps its own colours in every area. Above 1 it is lighter than what is around it, too
uniform vec3 ScreenAt, ScreenHalf, ScreenHue;  // the screen that runs on this machine: its middle, half its size and its light (screen_light.h). 0: none
#ifndef FULL
uniform vec3 FromGround; // what comes back from there by day
uniform float Flares;    // so much brighter than usual is what glows, and the storm's light in the water that comes in with it
uniform float Present;   // how much of its room is there, also of that
#endif
varying vec4 form;      // place on a ball; 1 leaves on a ball, 2 other leaves, 3 tiles of a roof; how much the wind blows, or how much of what has one colour is gone.
                        // 4 for what has only one colour, 4.1 for a ball of glass, 5 for tiles in one colour, 6 for a shade, 7 for water that runs down a wall, 8 for soft light, 9 for light in the dark, a quarter
                        // for what lies on a floor, and for a shade that is haze and has the colour of that (haze_of) or a film of water indoors
varying float special;  // its flames shine, or it is a large crown, or has shingles or an upright grain. 2: old stone with moss on it. 3: it glows everywhere,
                        // 4 is a screen that runs. 5: it is as bright as its picture everywhere (matter.h, kFire)
varying vec4 world;     // and light from above
varying vec3 facing;
#ifdef FULL
uniform vec4 Surfaces[2 * MATTERS];
varying vec4 matter;
varying vec4 weave;
varying float own;      // `painted`, or below 0 how much the game shows of the place that its one colour is from. And 8 for each sixteenth of how bright a light is that
                        // is seen in it (Surface::small)
varying float screen;   // how much of its light gets here. Below 0: so bright is itself what glows in a storey. In the village nothing has a screen, but a window shines so
                        // much brighter or darker than by day
varying vec3 fibres;
#else
uniform vec2 Shining[MATTERS];  // of every matter: a quarter of how much it shines, and before the point how bright a light is that is seen in it (Look::put_matter). And how narrowly
varying vec3 light;
varying vec3 gleam;        // what it shows of the main light on top of that
varying float lighter;     // this place than the one that its one colour is from
varying vec4 small;        // the way between those to the eye and to the light that is seen in it, and how bright that is. It is there where the surface faces that way.
                           // Below 0 for beaten gold, which shows it in its own colour
varying float ends;        // Below 0 for all gold
#endif
// Only what is round or narrow shows a small light, and its corners say so in the last digit (find_small_light in solids.h).
float is_narrow() { return mod(floor(in_Colour.b * 255.0 + 0.5), 2.0) * (1.0 - card); }
// All of the screen's light is at its edge, and none a hand further. It counts three times on what has that colour, and a third of it shines back from
// whatever this is made of: here in the lighter qualities, and in kBodyFull.
float from_screen(vec3 normal) {
    if (ScreenHue == vec3(0.0)) return 0.0;
    vec3 way = ScreenAt - in_Position;
    float left = max(1.0 - length(max(abs(way) - ScreenHalf, 0.0)) / 9.0, 0.0);
    return left * left * clamp(0.45 + 0.75 * dot(normal, way) / max(length(way), 0.1), 0.0, 1.0);
}
// Most things are too small for that to make a difference, so only scenery and what is long takes its colour from a place in the room.
bool has_lent_colour() { return painted < 0.5 && plain > 0.5 && (Stands == vec3(0.0) || LentFrom != vec2(0.0)); }
float shown_where_taken() { return max(much_shown(taken, vec3(0.0, 0.0, 1.0)), 0.03); }
void main() {
    vec3 stands = place();
    gl_Position = gm_Matrices[4] * vec4(stands + Lean * rise, 1.0);
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    float up = sqrt(max(1.0 - dot(aside, aside), 0.0)), open = card > 0.5 ? 0.76 + 0.24 * smoothstep(0.0, 12.0, rise) : in_Colour.b, gone = 0.0;
    // Roots that go out of sight have two numbers in one there (FadingRoot).
    if (kind == ROOTS && lies > 0.5) {
        float both = floor(in_Colour.b * 255.0 + 0.5), light_of_it = floor(both / 16.0);
        open = light_of_it / 15.0;
        gone = 1.0 - (both - 16.0 * light_of_it) / 15.0;
        lies = 0.0;
    }
    // A card leans back towards the eye.
    vec3 normal = card > 0.5 ? vec3(aside.x, 0.829 * aside.y + 0.559 * up, 0.829 * up - 0.559 * aside.y) : vec3(aside, up);
    normal = tumbled(Tumbled.w < 0.0 ? vec3(normal.xy, -normal.z) : normal);
    if (vane_moves() && turns > 0.5) {
        normal = turned_with(normal);
        if (turns > 1.5 && turns < 2.5 && dot(normal, vec3(0.0, 0.559, 0.829)) < 0.0) normal = -normal;  // a blade is thin, and one sees both of its sides
    }
    foot.z += rise;
    // Water lies on what is wet as it does on a floor.
    bool water = kind == 4.0 && flags > 127.5;
#ifdef FULL
    // In an upper storey, which has a shader of its own in the lighter qualities (kStoreyVertex), corners say how bright what glows is itself, and stone where wood has its grain how much of
    // that light gets there.
    bool beating = lies * Beat.x >= 1.0 && !water && kind != 26.0;
    float glows = 0.0;
    if (beating) {
        bool steady = kind == 24.0 && flags > 191.5;
        lies = 0.0;
        glows = (steady ? 1.0 : beat_at(foot.y + foot.x * BEAT_ACROSS)) * (kind == 24.0 ? in_Colour.b : grown.x / 60.0);
        if (steady) flags -= 128.0;  // It is no screen.
    }
#else
    const bool beating = false;  // Storeys have a shader of their own there.
#endif
    form = vec4(aside, kind == 12.0 ? 2.0 - card : kind == 13.0 ? 3.0 + 2.0 * plain : kind == 26.0 ? 6.0 + max((2.0 + lies) * step(128.0, flags), 0.25 * painted * step(HAZES, at.y)) : water ? 7.0 + 0.25 * lies : 0.25 * lies, plain > 0.5 ? gone : blow);
    // Curved cupboard glass and pottery take a narrow reflection from the window.
    float curved = kind == 18.0 ? 0.25 : kind == 3.0 || kind == 17.0 ? 0.375 : 1.0;
    special = step(128.0, flags) * (kind == 24.0 ? 4.0 : plain > 0.5 && kind < 0.5 ? 2.0 : curved);
    if (kind == 24.0 && !beating && card < 0.5 && in_Colour.b < 0.002) special = 5.0;
    world = vec4(foot, open * (1.0 - 0.25 * Shaded.x) * max(Own, 1.0));
    facing = normal;
    find_family(kind);
    family.x -= max(family.x, 0.0) * min(Own, 1.0);
    if (Own > abs(family.w)) family.w = min(Own, 1.0);
    if (plain > 0.5 && form.z < 4.5) form.z = kind == 19.0 && flags > 127.5 ? 4.1 + 0.35 * step(191.5, flags) : 4.0 + 0.25 * lies;
    float around = form.z > 7.5 ? lit_there(at, 2.4) : 1.0;  // a window
#ifdef FULL
    world.w *= around;
    int first = int(kind + 0.5) * 2;
    matter = Surfaces[first];
    weave = Surfaces[first + 1];
    own = (has_lent_colour() ? painted - shown_where_taken() : painted) + 8.0 * floor(16.0 * max(-weave.w, 0.0) * is_narrow() + 0.5);
    weave.w = max(weave.w, 0.0);
    screen = kind == 24.0 ? -max(lit_there(at, 1.7), 0.06) : from_screen(normal);  // below 0: so bright it is itself
    if (beating) screen = kind == 24.0 ? -max(glows, 0.001) : glows;
    fibres = grown;
#ifdef AROUND
    // A negative weight asks for relief. On wood two more channels are free:
    // keep the squares of the board coordinates so the pixel can find the edges of its actual piece.
    bool board = (kind == 6.0 || kind == 7.0) && grown.z >= 0.0 && grown.z < 1.5;
    bool fixed_piece = turns < 0.5 && Tumbled.xyz == vec3(0.0);
    bool iron = kind == 14.0 && fixed_piece;
    if (plain > 0.5 && (board || iron)) {
        weave.z = iron && painted > 0.5 && fract(at.y) == 0.75 ? -1.25 : -1.0;
        if (board && special > 0.5) weave.xw = -(grown.xy - 32.0) * (grown.xy - 32.0);
    } else if (plain > 0.5 && fixed_piece && painted > 0.5) {
        // Only a marked stone takes cuts (worked in furniture_stoves). The paler caps have only a worn edge.
        if (kind == 0.0 && special < 0.5 && fract(at.y) >= 0.75) weave.z = fract(at.y) > 0.8 ? -1.25 : -1.0;
        // A book has distances to the head and foot of each strip, in the same channels as the grain.
        if (kind == 21.0 && grown.z == 0.0) weave.z = -2.0;
    }
#endif
#else
    float much = kind == 12.0 ? 0.3 : 1.0, wet = (Night.z + Soaked.x) * open * (0.45 + 0.55 * up) * much, key = 0.0;
    lighter = 1.0;
    gleam = vec3(0.0);
    small = vec4(0.0, 0.0, 1.0, 0.0);
    ends = 1.0;
    bool pool = BodyFlags.z > 0.0 && abs(form.z - 7.25) < 0.1;
    if (!pool && form.z > 5.5) {
        light = form.z > 7.5 ? in_Colour.bbb * around * gleams_there(form.z, foot.xy) : vec3(Strength.x, 0.0, in_Colour.b);
        return;
    }
    vec3 there = vec3(1.0);
    if (!pool) {
        if (painted > 0.5) there = shown_high(foot, normal);
        else if (has_lent_colour()) lighter = beside(shown_where_taken(), foot.xy, normal);
        if (room_is_lit() > 0.0) {
            // The gloss of the better qualities, but without that of lamps
            key = mix(open, 1.0, 0.5) * (1.0 - 0.75 * Shaded.x) * moonlight(foot.xy);
            vec2 shines = Shining[int(kind + 0.5)];
            shines = vec2(fract(shines.x) * 4.0 * much + 0.50 * wet, mix(shines.y, max(shines.y, 27.0), wet));
            vec3 back = reflect(normalize(foot - EyeAt), normal);
            float sun = max(dot(back, KeyShine), 0.0);
            gleam = Key * (key * sun / (shines.y - shines.y * sun + sun)) + Ambient * (0.16 * Strength.z * open * smoothstep(0.2, 1.0, back.z));
            gleam = (1.0 - exp(gleam * (shines.x * -Strength.y))) * ((1.0 - Shaded.y) * there);
        }
        find_whole(normal);
    }
    // Water and solid faces share the lamp loop. The open water has no key light.
    vec3 dull = dull_light(foot, normal, pool ? open : world.w, key, 0.35);
    if (pool) {
        light = (limited(dull) * 0.4 + FROM_STORM * (open * (1.0 + Flares))) * (1.0 - Shaded.y);
        return;
    }
    light = limited(dull + FromGround * (world.w * max(0.55 - 0.55 * normal.z, 0.0)) + least_on(normal)) * ((1.0 - Shaded.y) * (1.0 - 0.38 * wet) * there);
    vec2 polished = Shining[int(kind + 0.5)];
    polished.x = floor(polished.x) * 0.01;
    if (polished.x * is_narrow() > 0.0) {
        if (BodyFlags.x > 0.5) {
            mirrors = kind == 19.0 ? 1.0 : 0.0;
            jewel = mirrors * step(191.5, flags);
            globe = BodyFlags.x > 1.5 ? mirrors * step(127.5, flags) - jewel : 0.0;
        } else {
            mirrors = 0.0;
            jewel = 0.0;
            globe = 0.0;
        }
        // As in the better qualities (light_up), but of all lights together only one: the main light, and where that is not the lamps, each as much as it counts there.
        float day = min(dot(key_there(), vec3(0.6)) * key * on_whole() + of_room(open), 0.9) * (1.0 - globe), most = day;
        vec3 ways = as_drawn() * (day * day);
        float more = max(seen_of_lamps(all_lamps), 1.0);
#ifdef SMALL
        // All lamps together (add_dull). Only a ball of crystal asks each of them, for the one in its middle does not count there.
        if (globe <= 0.0) {
            float bright = min(0.8 * strongest_lamp * more, 1.0) * (1.0 - min(1.2 * day, 1.0));
            most = max(most, bright);
            vec3 toward = normalize(toward_lamps + vec3(0.0, 0.0, 0.0001));
            ways += normalize(mix(as_drawn(), toward, 0.4)) * (bright * bright);
        } else
#endif
        for (int i = 0; i < 8; i++) {
            if (LampColour[i].a <= 0.0) continue;
            vec3 way = LampAt[i].xyz - foot;
            float near = length(way) * LampAt[i].w, part = max(1.0 - near * near, 0.0), bright = min(0.8 * brightest(LampColour[i].rgb) * part * part * more, 1.0) * (1.0 - min(1.2 * day, 1.0)) * is_outside(way, normal);
            ways += to_glow(way) * (bright * bright);
            most = max(most, bright);
        }
        vec3 eye = normalize(EyeAt - foot);
        if (globe > 0.0) ways = ways / max(most * most, 0.01) + as_drawn() * (1.0 - smoothstep(0.02, 0.12, most)), most = 0.9;
        else if (jewel > 0.0) most = min(max(3.0 * day, most), 1.0), light *= deep_there(normal);
        else if (mirrors > 0.0) most = max(most, min(3.0 * day, 1.0) * (1.0 - 0.8 * most));
        ways = normalize(ways + vec3(0.0, 0.0, 0.0001));
        if (globe > 0.0) {
            // It is deep where the light goes in and light where it gathers, on the other side (gather).
            light *= 0.42 + 1.25 * smoothstep(0.10, 1.0, dot(normal, normalize(eye - 0.95 * (ways - eye * dot(ways, eye)))));
        }
        small = vec4(normalize(eye + ways), most * polished.x * brightest(there) * min(2.8 * Strength.y, 1.0) * (1.0 - Shaded.y));
        // As far as in kBodyFull. A way turns twice as much in a mirror as that does.
        bool beaten = plain > 0.5 && kind == 16.0 && flags > 127.5;
        ends = (beaten ? 0.68 : 0.56) - 0.38 * pow(max((polished.y - 3.0) / 110.0, 0.0), 0.33333);
        ends = 4.0 / (ends * ends);
        if (beaten) small.w = -small.w;
        if (jewel > 0.0) small = vec4(beside_its_light(normal) * 0.5, small.w + 8.0);
    }
    if (kind == 16.0) ends = -ends;
    vec3 screen = ScreenHue * (from_screen(normal) * Present);
    light += screen * 3.0;
    gleam += screen * 0.30;
    if (special > 1.5 && special < 4.5 && room_is_lit() < 0.5) special = 0.0;
    if (kind == 24.0) {
        if (special < 4.5) special = 3.0 + step(128.0, flags);
        light = vec3((special > 4.5 ? 1.0 : 1.0 + Flares) * Present * (1.0 - Shaded.y));  // what burns or glows does so in the dark, too
        gleam = vec3(max(lit_there(at, 1.7), 0.06) - 1.0);
    }
#endif
}
)";

// The shade where something touches the floor, and soft light around something that glows.
constexpr const char* kSoftShade = R"(
varying vec2 at;
varying vec4 form;
varying float special;
uniform sampler2D gm_BaseTexture;
// Darkest in its middle, and nothing at its ends.
float soft_shade() {
    vec2 on = 1.0 - smoothstep(0.60, 1.0, abs(form.xy));
    return on.x * on.y;
}
// One that has the colour of a pixel hides what it lies on with that, like haze, and is round: `strength` is that of all light in the room.
vec4 shade_there(float much, float strength) {
    if (form.z < 6.1) return vec4(0.0, 0.0, 0.0, much * soft_shade());
    float near = max(1.0 - dot(form.xy, form.xy), 0.0);
    much *= near * (2.0 - near);
    return vec4(texture2D(gm_BaseTexture, at * Canvas.xy).rgb * (0.8 * strength * much), much);
}
// That light has the colour of one pixel, and only adds to what is there.
vec4 soft_light(vec3 strength) {
    float near = max(1.0 - dot(form.xy, form.xy), 0.0);
    return vec4(texture2D(gm_BaseTexture, at * Canvas.xy).rgb * (near * near * strength), 0.0);
}
)";

// What lies in rows that hang over each other: the tiles of roofs and leaves.
constexpr const char* kRows = R"(
varying vec4 world;
varying vec3 facing;
uniform sampler2D Leaves;
uniform float Time;
vec3 face = vec3(0.0, 0.0, 1.0), normal = vec3(0.0, 0.0, 1.0);  // the ways that the whole surface and this pixel of it face
vec4 leaf = vec4(0.0);
float under = 1.0;  // the light that is left below what hangs over it
float leafy = 0.0;  // whether this is a leaf. There is wood between them, too
float random(vec2 cell) { return fract(sin(dot(mod(cell, 64.0), vec2(12.9898, 78.233))) * 437.5453); }
// A roof is laid with large flat slates of one colour. Each has a thickness: its lower edge is worn light and throws a soft shadow on the next row,
// and it is a little darker or smoother than those beside it. `special` ones are of smooth painted wood, rubbed light where the wind has been.
// What is level is the field on top of the slopes. That is arched, and has more of the light on the side of the sun.
float smoother = 1.0;
void lay_tiles(inout vec3 colour) {
    bool level = length(face.xy) < 0.5;
    if (level) face = normalize(vec3(face.xy * 1.4, face.z));
    vec2 down = level ? vec2(0.0, 1.0) : abs(face.x) > abs(face.y) ? vec2(sign(face.x), 0.0) : vec2(0.0, sign(face.y)), along_row = vec2(-down.y, down.x);
    float way = dot(world.xy, along_row);
    if (special > 0.5) {
        float rubbed = 0.5 + 0.5 * sin(way * 0.13 + 1.6 * sin(way * 0.061 + 2.0)) * sin(world.y * 0.11 + world.z * 0.17 + 1.2 * sin(way * 0.047));
        colour *= 0.97 + 0.07 * rubbed;
        return;
    }
    float row = level ? 16.0 + world.y / 7.2 : 64.0 - world.z / 3.3, number = floor(row), part = row - number;
    float across = way / 11.0 + 0.5 * mod(number, 2.0) + 0.11 * random(vec2(number, 3.0)), fits = fract(across) - 0.5, side = abs(fits), own = random(vec2(floor(across), number));
    // Their lower corners are round, and none is quite as long as the next.
    float bend = max(side - 0.32, 0.0) / 0.18, till = 0.96 + 0.04 * own - 0.18 * bend * bend, below = part > till ? part - till : part + 0.03;
    float edge = smoothstep(till - 0.22, till - 0.08, part) * (1.0 - smoothstep(till - 0.02, till + 0.01, part)), joint = smoothstep(0.462, 0.492, side) * step(part, till);
    under = (1.0 - (level ? 0.22 : 0.34) * (1.0 - smoothstep(0.0, 0.32, below))) * (1.0 - 0.20 * joint);
    colour *= (level ? 0.975 + 0.05 * own : 0.955 + 0.09 * own) * (1.0 + (level ? 0.13 : 0.24) * edge);
    smoother = 0.75 + 0.5 * own;
    face = normalize(face + vec3(down * (0.28 * edge + 0.05 * (part - 0.5)) + along_row * (0.24 * sign(fits) * smoothstep(0.42, 0.48, side)), 0.0) + vec3((own - 0.5) * (level ? 0.02 : 0.05)));
}
// Old stone has moss where the rain stays, thick on what lies level, and pale spots of lichen everywhere else. In dark caves nothing grows.
void grow_moss(inout vec3 colour, vec4 fine, float lit) {
    float damp = sin(world.x * 0.23 + 1.7 * sin(world.y * 0.17 + world.z * 0.13)) * sin(world.y * 0.29 - world.z * 0.21 + 1.3 * sin(world.x * 0.15));
    float moss = smoothstep(0.10, 0.50, 0.55 * damp + 0.40 * face.z - 0.16 + 1.1 * fine.x + 0.5 * fine.y);
    float lichen = smoothstep(0.16, 0.26, fine.w * 0.8 - 0.3 * damp) * (1.0 - moss);
    colour = mix(colour, vec3(0.62, 0.62, 0.47), lichen * 0.45 * lit);
    colour = mix(colour, vec3(0.25, 0.33, 0.15) * (1.0 + 1.3 * fine.z), moss * 0.88 * lit);
}
void hang_leaves(inout vec3 colour) {
    // Around a crown the rows bend, and get narrower towards its edge.
    bool ball = form.z < 1.5;
    vec2 on = vec2(world.x, world.y - world.z) / 3.2;
    vec3 across = vec3(1.0, 0.0, 0.0), down = normalize(vec3(0.0, face.z + 0.001, -face.y));
    if (ball) {
        vec2 turned = asin(clamp(form.xy * 0.97, -0.99, 0.99));
        on = vec2(turned.x, turned.y + 0.26 * turned.x * turned.x) * mix(5.2, 13.0, special) + 64.0;
        across = normalize(vec3(1.0, -0.4 * form.x, 0.0));
    }
    on += vec2(sin(Time * 0.071 + world.x * 0.21), cos(Time * 0.060 + world.y * 0.17)) * (0.04 + 0.22 * form.w);
    leaf = texture2D(Leaves, on / 16.0);
    // Every leaf has the colour of its middle.
    vec2 middle = at - vec2(across.x, across.y * 0.829) * ((leaf.r * 2.0 - 1.0) * 1.8) - vec2(down.x, down.y * 0.829 - down.z * 0.559) * ((leaf.g - 0.5) * 5.0);
    vec4 own = texture2D(gm_BaseTexture, middle * Canvas.xy);
    if (own.a > 0.9) colour = mix(colour, own.rgb / own.a, 0.85);
    leafy = smoothstep(1.10, 1.30, colour.g / (max(colour.r, colour.b) + 0.03));
    float hidden = 0.0;
    if (ball && special > 0.5) {
        // A large crown has three skirts, one below the other. Each is round, and dark where the one above hangs over it.
        float stem = on.y - 64.0 - leaf.g * 2.0, first = step(-3.0, stem), second = step(6.5, stem);
        float from = -19.0 + first * 16.0 + second * 9.5, till = mix(-3.0, 6.5 + 12.0 * second, first);
        hidden = 0.80 * first * exp((from - stem) * 0.36);
        float turned = mix(-0.95 + 0.35 * first, 0.92, clamp((stem - from) / (till - from), 0.0, 1.0));
        vec3 skirt = normalize(vec3(form.x, turned, sqrt(max(1.05 - turned * turned, 0.05))));
        face = normalize(mix(face, vec3(skirt.x, 0.829 * skirt.y + 0.559 * skirt.z, 0.829 * skirt.z - 0.559 * skirt.y), 0.70));
    }
    float turn = Time * (0.08 + 0.07 * leaf.a) + leaf.a * 40.0;
    vec2 stir = vec2(sin(turn), cos(turn * 0.83)) * (0.05 + 0.50 * form.w);
    vec2 slope = vec2((leaf.r * 2.0 - 1.0) * 0.50 + (leaf.a - 0.5) * 0.75, (leaf.g - 0.40) * 0.85 + (fract(leaf.a * 7.3) - 0.5) * 0.45) + stir;
    normal = normalize(face + (across * slope.x + down * slope.y) * leafy);
    colour *= mix(1.0, (0.92 + 0.36 * leaf.a) * (0.84 + 0.42 * leaf.g), leafy);
    leaf.b *= 1.0 - hidden;
    under = mix(1.0, 0.22 * (1.0 - hidden) + 1.05 * leaf.b, leafy);
}
)";

// Every part of a body of steel has the colour of one pixel of its picture.
constexpr const char* kSteelOfBody = R"(
vec4 its_steel() {
    vec4 pixel = texture2D(gm_BaseTexture, (floor(at) + 0.5) * Canvas.xy);
    return vec4(pixel.rgb / max(pixel.a, 0.004), pixel.a);
}
)";

// What shines by itself is brighter than its picture, and most of all a screen that runs. On a display with HDR lamps, neon and hot iron are as bright
// as that. Much light bleaches nothing that keeps its colours. The upper edge of whatever one looks for in the village is lighter by the first number of `Edge`,
// and further from grey by the second (light_on_things in hours.h). And what lies on a floor is dark where that is.
constexpr const char* kOnItsFloor = R"(
#ifdef FULL
uniform float Flares;   // so much brighter than usual is what glows
#define FLARED (1.0 + Flares)
#else
#define FLARED 1.0
#endif
#ifdef HDR
// The paint of what glows is dark, and the light that makes it bright ends at white. Here it gets as much as a lamp has.
float shining(float special, vec3 colour) { return (special > 3.5 ? 1.6 : min(1.75, 1.18 / max(max(colour.r, max(colour.g, colour.b)), 0.01))) * FLARED; }
#else
float shining(float special, vec3 colour) { return (special > 3.5 ? 1.6 : 1.18) * FLARED; }
#endif
float spare(vec3 light, float own) { return 1.0 / max(1.0 + 0.85 * own * max(dot(light, vec3(0.30, 0.59, 0.11)) - 1.0, 0.0), 0.7); }
uniform vec2 Edge;
vec3 with_edge(vec3 colour, float up) {
    vec2 more = Edge * smoothstep(0.35, 0.95, up);
    return max(colour + (colour - dot(colour, vec3(0.30, 0.59, 0.11))) * more.y, 0.0) * (1.0 + more.x);
}
uniform sampler2D Shadow;
uniform vec4 OnFloor;   // a place in the room times the last two plus the first two is its place on that canvas
vec4 dark_there() { return abs(fract(form.z) - 0.25) < 0.1 ? texture2D(Shadow, OnFloor.xy + world.xy * OnFloor.zw) : vec4(0.0); }
)";

// Water that has got in runs down a wall in a thin film (cellar_water.h). `at.x` goes from -1 to 1 across it, and `at.y` says how far it has run. Three threads wander
// in it, which are hardly seen but for the drops that hurry down in each. From 512 on it lies on a step, eight numbers for each, and glitters along its edge. Below 0
// `at.y` is a place in the pool at its foot, in which rings open where the drops land. From 1024 on it is the rain behind an opening of the storey: that is so far over
// its foot, and `at.x` a column of the room.
// Where the game keeps a room dark there is only one thread, and no light in it but that of his lamp.
constexpr const char* kFilm = R"(
// x: how much of the light it throws back, y: how much darker the wet stone is
vec2 film_there(vec2 at, bool is_dark) {
    float bright = 0.0;
    if (at.y > 1000.0) {
        // Streaks, one row of them close to the wall and one further out. At its foot one sees less of the sky.
        float up = at.y - 1024.0;
        for (int i = 0; i < 2; i++) {
            float near = 1.0 - float(i), wide = 1.7 + 0.9 * near, across = (at.x + 0.13 * up) / wide, line = floor(across), dice = fract(line * 0.618034 + 0.37 * near);
            float left = 1.0 - fract((up + Time * (0.70 + 0.40 * near + 0.25 * dice)) / (9.0 + 6.0 * near) + 7.0 * dice);
            bright += max(1.0 - abs(across - line - 0.5) * wide * 1.9, 0.0) * left * left * left * (0.40 + 0.35 * near);
        }
        return vec2(bright, 0.42 * (1.0 - smoothstep(0.0, 10.0, up)));
    }
    if (at.y < 0.0) {
        vec2 on = vec2(at.x, at.y + 2.0);
        for (int i = 0; i < 3; i++) {
            float number = float(i), since = fract(Time * (0.0125 + 0.0021 * number) + 0.37 * number), far = length(on - vec2(0.42 * (number - 1.0), -0.72));
            bright += max(1.0 - abs(far - 0.08 - 0.80 * since) * 9.0, 0.0) * (1.0 - since) * (1.0 - since);
        }
        return vec2(bright, 0.40 * (1.0 - smoothstep(0.55, 1.0, length(on) + 0.06 * sin(on.x * 9.0) * sin(on.y * 7.0 + 1.0))));
    }
    float wet = 1.0 - smoothstep(0.60, 1.0, abs(at.x) * (is_dark ? 2.0 : 1.0) + 0.09 * sin(at.y * 0.23) + 0.05 * sin(at.y * 0.71 + 1.0));
    if (at.y > 500.0) {
        // On a step each of its threads spreads a little. A line across all of them would be a rung.
        float step_of_it = floor(at.y / 8.0);
        for (int i = 0; i < 3; i++) {
            float number = float(i), middle = 0.46 * (number - 1.0) + 0.07 * sin(step_of_it + 2.3 * number), glint = sin(Time * 0.060 + 1.7 * step_of_it + 2.1 * number);
            bright += max(1.0 - abs(at.x - middle) * 4.5, 0.0) * (0.30 + 0.25 * glint * glint);
        }
        return vec2(bright + 0.24 * wet, 0.25 * wet);
    }
    for (int i = 0; i < 3; i++) {
        float number = float(i), middle = 0.46 * (number - 1.0) + 0.07 * sin(at.y * 0.11 + 2.3 * number);
        float drop = fract((at.y - Time * (0.55 + 0.07 * number)) / (31.0 + 9.0 * number) + 0.41 * number);
        drop *= drop;
        drop *= drop;
        bright += max(1.0 - abs(at.x - middle) * 5.5, 0.0) * (0.38 + 0.10 * sin(at.y * 0.31 - Time * 0.045 + 2.0 * number) + 0.70 * drop * drop);
    }
    // It shines between them, too. Wet stone that is only darker would be a gap in the wall.
    bright += wet * (0.25 + 0.08 * sin(at.y * 0.9 - Time * 0.30 + at.x * 3.0) * sin(at.y * 0.37 - Time * 0.17 - at.x * 2.0));
    return vec2(bright, 0.25 * wet);
}
)";

constexpr const char* kBodyFull = R"(
varying vec4 matter;
varying vec4 weave;
varying float own;
varying float screen;
varying vec3 fibres;
varying vec4 family;
uniform float Present;  // how much of its room is there: what burns or glows does so in the dark, but not where nothing is seen
uniform float Gone;     // and how much of it has dissolved (RoomModels::Passing)
uniform vec3 ScreenHue;
uniform vec4 Beat;      // above 1 in an upper storey
uniform vec2 Shaded;
uniform float Rain;
uniform float Floor;    // the height of the one below it
uniform vec3 Stands;    // as for its corners
uniform vec2 Fall;      // so far a shadow falls for every pixel of height. 1 and 1 for a thing: it would lie in its own
uniform vec4 Beam;      // of a gate (Props::beams), from its north-west corner to the other one. 0: there is none
uniform vec3 FromGround;  // what comes back from there by day. What looks up has none of it
#ifdef AROUND
uniform float Sides;      // 1: an eye goes around the player and sees all of them from near by
#ifdef GL_OES_standard_derivatives
#define WORKED_FACES
#endif
#endif
// Where on the wood this lies. Rings are the same lines, bent around the middle of a cut end, and closed because both halves are alike. Where nobody has said
// how it has grown, it is of boards from west to east, or upright ones.
vec2 along_board() {
    if (fibres.z >= -0.5) return fibres.xy;
    vec2 on = on_face(world.xyz, facing);
    return special > 0.5 ? on.yx : on;
}
#ifdef WORKED_FACES
// On a face between a and b the interpolated square of u is (a+b)*u - a*b. Its slope tells us the middle,
// and what it exceeds u*u by is the product of the distances to the two ends. No seams drawn across a board.
vec2 off_middle(vec2 across, vec2 down) {
    vec2 change = across * dFdx(-weave.xw) + down * dFdy(-weave.xw);
    return fibres.xy - 32.0 - 0.5 * change / max(across * across + down * down, 0.000001);
}
// The growth lines of PlanedWood bend around the knots. Read the height on both shoulders of a line,
// along the grain as well as across it, so even the ends of knots catch the passing lamp.
vec3 planed(vec2 place, vec3 right, vec3 down, vec2 dx, vec2 dy, vec2 off, vec3 outward, float growth, inout float sunk) {
    float width = length(vec2(dx.y, dy.y));
    float near = 1.0 - smoothstep(0.14, 0.35, width);
    if (near <= 0.0) return vec3(0.0);
    vec2 edge = vec2(0.21, 0.0);
    vec2 low = vec2(grain_at((place - edge) / 64.0).g, grain_at((place - edge.yx) / 64.0).g);
    vec2 high = vec2(grain_at((place + edge) / 64.0).g, grain_at((place + edge.yx) / 64.0).g);
    vec2 slope = (high - low) * vec2(1.7, 1.8);
    // Finer fibres run between the broad ridges. They follow the wide sweep of the same annual lines.
    float fine = 1.0 - smoothstep(0.055, 0.165, width);
    vec2 teeth = vec2(place.x * 1.25, place.y * 3.0 + 1.25 * (low.y + high.y - 1.0));
    slope.y += fine * 2.63 * (grain_at((teeth + edge.yx) / 64.0).g - grain_at((teeth - edge.yx) / 64.0).g);
    if (fibres.z > 0.5) {
        slope = 0.48 * slope.y * fibres.xy / max(length(fibres.xy), 0.1);
    } else if (special > 0.5) {
        // Only upright joinery (kGrownUp) has upright edges. A plate can be a fan of triangles with no joint.
        vec2 point = fibres.xy - 32.0;
        vec2 half_size = sqrt(max(off * off - weave.xw - point * point, 0.0));
        vec2 size = smoothstep(vec2(0.48), vec2(1.0), half_size);
        size *= smoothstep(vec2(1.2, 1.0), vec2(1.9, 1.8), half_size.xx);
        vec2 distance_in = max(half_size - abs(off), 0.0);
        vec2 worn = size * (1.0 - smoothstep(vec2(0.0), vec2(0.34), distance_in));
        vec2 crown = size * off / max(half_size, 0.1);
        slope += sign(off) * worn * vec2(0.26, 0.52) + crown * vec2(0.035, 0.16);
        // Small curved shells have the crown in their shape already.
        float broad = smoothstep(0.38, 0.91, half_size.y);
        float long_board = smoothstep(2.5, 5.0, half_size.x);
        slope *= (0.52 + 0.48 * broad) * (0.58 + 0.42 * long_board);
        // Where a short stave meets its hoop the lip keeps a thin line of light out.
        worn.x *= 1.0 + 0.6 * (1.0 - long_board);
        sunk = near * max(worn.x, worn.y) * 0.55;
    } else {
        // Only the sloping shoulders of a growth ring can hide the softer wood beside it.
        float level = smoothstep(0.86, 0.99, outward.z);
        float valley = max(0.5 * (low.y + high.y) - growth, 0.0);
        sunk = near * level * min(0.62, 9.3 * valley);
        slope *= 0.54 + 0.46 * level;
    }
    vec3 along = right * dy.y - down * dx.y;
    vec3 across = cross(outward, along) * sign(dot(cross(right, down), outward));
    along *= sign(dx.x * dy.y - dx.y * dy.x);
    float strength = near * weave.y * 1.395;
    return (along * slope.x + across * slope.y) * (strength / max(length(across), 0.0001));
}
// A high fibre catches what the hollow on the other side loses. Use the incident light before it wraps around
// the whole board, keeping the same reach and the shadows of walls and things.
float over_ridges(vec3 slope, vec3 outward, float key, vec2 shadow) {
    vec3 incoming = KeyFrom * (key * sunned * brightest(Key) * (0.24 + 0.76 * LowSun.x));
    float power = length(incoming);
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a < 0.9) continue;
        vec3 way = LampAt[i].xyz - world.xyz;
        float fall = max(1.0 - dot(way, way) * LampAt[i].w * LampAt[i].w, 0.0);
        way /= max(length(way), 1.0);
        float hidden = (i < 4 ? kept_first : kept_second)[i < 4 ? i : i - 4];
        float blocked = i < 4 ? (i == 0 || i == 2 ? shadow.x : shadow.y) : 0.0;
        float reaches = fall * fall * brightest(LampColour[i].rgb) * (1.0 - hidden) * (1.0 - blocked) * smoothstep(-0.45, 0.1, dot(way, outward));
        incoming += way * reaches;
        power += reaches;
    }
    return clamp(dot(incoming, slope) * 1.22 / (0.25 + power + 0.74 * (Pane.w > 0.0 ? brightest(Sun) : 0.0)), -0.34, 0.34);
}
// The hammer leaves a few shallow bowls. Cut them in space so a mark runs around the belly without a seam at its side.
// Each falls to zero slope before the next one begins.
vec3 forged(vec3 at, vec3 outward, float width) {
    // Turn the work so blows in a row do not run in a straight line along the face of a plate.
    const mat3 turn = mat3(2.0, 2.0, 1.0, -2.0, 1.0, 2.0, 1.0, -2.0, 2.0) / 3.0;
    // A light hammer raises the bowl a little at a time. Its smaller blows fade sooner than those on a hoop.
    bool sheet = weave.z < -1.125;
    float scale = sheet ? 2.45 : 1.0;
    vec3 cell = turn * at * (scale / 2.16) + vec3(0.16, 0.09, -0.07);
    float mark = fract(dot(floor(cell), vec3(0.3183, 0.7549, 0.5698)));
    vec3 off = fract(cell) - 0.5 + 0.16 * (fract(mark * vec3(7.0, 11.0, 13.0)) - 0.5);
    float hollow = max(1.0 - (5.8 + 3.5 * mark) * dot(off, off), 0.0);
    off = off * turn;
    float depth = sheet ? 0.82 * (0.82 + 0.25 * mark) : 1.51 * (0.45 + 0.80 * mark);
    return (outward * dot(off, outward) - off) * (depth * hollow * (1.0 - smoothstep(0.19, 0.47, width * scale)));
}
// Only a bevel turns through two directions at once. The third is the line of the edge.
// Nick it here and there along that line. Leave both flat faces and the corners untouched.
vec3 nicked(vec3 at, vec3 outward, float width) {
    vec3 n = abs(outward);
    vec3 edge = n.z < min(n.x, n.y) ? vec3(0.0, 0.0, 1.0) : n.x < n.y ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0);
    float side = max(n.x, max(n.y, n.z));
    float bevel = (1.0 - smoothstep(0.82, 0.99, side)) * (1.0 - smoothstep(0.04, 0.24, dot(edge, n)));
    float p = dot(edge, at) / 3.8;
    float dice = fract(0.618 * floor(p) + dot(floor(at - edge * dot(edge, at)), vec3(0.53, 0.37, 0.21)));
    float d = (fract(p) - 0.3 - 0.4 * dice) * 5.0;
    float cut = max(1.0 - d * d, 0.0) * smoothstep(0.4, 0.65, dice);
    return cross(outward, edge) * (0.26 * bevel * cut * (1.0 - smoothstep(0.10, 0.23, width)));
}
// Short cuts in a dressed stone. A blade leaves a long, shallow facet with a steep shoulder on one side.
// The cuts run a little askew. Light catches the existing chipped arrises without cutting new holes.
vec3 dressed(vec3 at, vec3 outward, float width) {
    vec3 n = abs(outward);
    vec3 along = n.x > max(n.y, n.z) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 up = n.z > max(n.x, n.y) ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0);
    vec2 p = vec2(dot(at, along), dot(at, up));
    vec2 cell = vec2(0.94 * p.x + 0.34 * p.y, 0.94 * p.y - 0.34 * p.x) / vec2(2.4, 1.05);
    vec2 index = floor(cell);
    float dice = fract(dot(index, vec2(0.218, 0.879)) + 0.071 * index.x * index.y);
    vec2 d = fract(cell) - 0.5 + 0.22 * (fract(dice * vec2(9.0, 17.0)) - 0.5);
    d.y += (dice - 0.5) * 0.56 * d.x;
    d *= vec2(2.8 + dice, 4.9 + dice);
    float hollow = max(1.0 - dot(d, d), 0.0);
    vec2 slope = d * vec2(0.28, 1.0) * hollow * (1.05 * smoothstep(0.22, 0.42, dice));
    slope.x += slope.y * (dice - 0.5) * 0.245;
    vec3 cut = along * (0.94 * slope.x - 0.34 * slope.y) + up * (0.34 * slope.x + 0.94 * slope.y);
    return (outward * dot(cut, outward) - cut) * smoothstep(0.84, 0.98, max(n.x, max(n.y, n.z))) * (1.0 - smoothstep(0.11, 0.24, width));
}
// The two distances in a binding run in opposite directions, even when a book leans or lies on its side.
// A line of constant height goes across the spine. Turn through a right angle to find the way up it.
vec3 binding(vec3 right, vec3 down, vec2 step_up, vec3 outward, inout float sunk) {
    vec3 up = cross(outward, right * step_up.y - down * step_up.x);
    up *= sign(dot(up, right * step_up.x + down * step_up.y)) / max(length(up), 0.000001);
    float off = 0.125 * (fibres.x - fibres.y), radius = 0.125 * (fibres.x + fibres.y);
    float near = 1.0 - smoothstep(0.07, 0.19, length(step_up));
    float edge = radius - abs(off);
    // The gilded band is a rounded cord. The leather turns under beside it, with a pressed rule
    // below the upper cord. A flat leaf or side of a cover has no bend and never gets a mark.
    float lip = 1.0 - smoothstep(0.0, 0.25, edge);
    float line = clamp((radius - off - 0.60) / 0.21, -1.0, 1.0);
    float deep = (1.0 - line * line) * smoothstep(1.3, 1.9, radius);
    float roll = smoothstep(0.07, 0.19, length(outward.xz));
    float slope = radius < 0.48 ? 0.36 * off / max(radius, 0.28) : (0.37 + 0.20 * roll) * lip * sign(off) + 1.28 * line * deep;
    sunk = near * (0.32 * lip + 0.54 * deep);
    return up * (slope * near);
}
#endif
// Bark (bark_picture.h) is dark in its furrows, and no two of its plates are alike. On the whole it is neither lighter nor darker than the wood, and one sees as much of it
// as of the lines of that: less where it is worn smooth. How it falls to the right and down is what it says around the wood and along it, or the other way round for what lies
// from west to east.
vec2 barked(inout vec3 colour, inout float sunk) {
    vec4 seen = pattern_at(fibres.yx / 64.0, 2.0);
    float much = 1.92 * weave.y;
    sunk = much * (1.0 - smoothstep(0.04, 0.62, seen.b));
    colour *= (1.0 - 0.44 * sunk) * (1.0 + much * (0.60 * seen.a - 0.13));
    vec2 falls = much * (1.4 - 2.8 * seen.rg);
    return special > 0.5 ? falls : falls.yx;
}
// A thread of water: a film that is hardly seen but for the stone that it makes dark and for its glints, and drops that hurry down in it, each
// with a tail. `at` says how far from its middle this is, and how long the way was up to here.
vec4 running_water() {
    vec2 since = fract(Time * vec2(0.0151, 0.0087) - at.y / vec2(24.0, 41.0) + vec2(0.0, 0.4)), tail = 1.0 - since;
    float drops = tail.x * tail.x * tail.x * tail.x + 0.8 * tail.y * tail.y * tail.y;
    float thick = 0.55 + 0.45 * sin(at.y * 0.61 + sin(at.y * 0.23) * 2.0), across = max(1.0 - at.x * at.x, 0.0);
    // It swells where a drop is, and lies in small waves that move on.
    float waves = sin(at.y * 1.9 - Time * 0.11) * 0.35 + sin(at.y * 0.83 - Time * 0.07) * 0.30;
    normal = normalize(facing + vec3(at.x * 0.9, 0.0, 0.42 + waves + 0.3 * drops));
    light_up(world.xyz, normal, world.w, 0.8, vec2(0.0), 0.80, 0.25);
    vec3 lit = finished(vec3(0.035, 0.045, 0.055), normal, 1.0, 0.0) * (1.4 + 1.6 * thick + 2.2 * drops);
    return shown(lit, across * min(0.12 + 0.12 * thick + 0.26 * drops, 0.6) * Rain);
}
vec4 film_of_water() {
    vec2 film = film_there(at, world.w <= 0.01);
    normal = normalize(facing + vec3(at.x * 0.35 * step(0.0, at.y) * step(at.y, 1000.0), 0.0, 0.25 + 0.5 * film.x));
    light_up(world.xyz, normal, world.w, 0.8, vec2(0.0), 0.80, 0.25);
    vec3 lit = finished(vec3(0.36, 0.40, 0.46), normal, 0.8, 0.0) + FROM_STORM * (world.w * (1.0 + Flares));
    return vec4(lit * (0.8 * film.x * (1.0 - Shaded.y)), film.y);
}
// Lacquer is a dark mirror. In it one sees the windows of the wall behind it (kSunlight has their numbers), upside down, and drawn out towards the
// eye, because no table is quite even. Those in a wall at the side are too high up for that.
vec3 windows_in_lacquer(vec3 back) {
    float all = 0.0;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 middle = PaneAt[i].xy - SunFall.xy * PaneAt[i].z;
        float far = (middle.y - world.y) / min(back.y, -0.05);
        vec2 place = vec2(world.x + back.x * far - middle.x, (world.z + back.z * 0.62 * far - PaneAt[i].z) / PaneAt[i].w);
        vec2 over = abs(place) - vec2(furthest(), Pane.z);
        asked = float(i);
        if (abs(PaneTurn[i].w) > 0.001 && far > 0.0 && max(over.x, over.y) < 1.0) all += passes(place, 0.30 + 0.015 * far);
    }
    // The sky in the glass has more colour than what falls from there onto a floor.
    vec3 sky = Sun / max(max(Sun.r, max(Sun.g, Sun.b)), 0.001);
    return sky * sky * all;
}
// A ball of glass is deep and of a full colour where light goes in, and light where that gathers. The more it turns away the more one sees the room in it: the floor below, dark
// where its own foot stands, then a dark line, and over that what light comes from above and the windows.
vec3 as_a_ball(vec3 lit, vec3 colour, vec3 normal, float open) {
    vec3 eye = normalize(EyeAt - world.xyz), back = reflect(-eye, normal), hue = colour / max(brightest(colour), 0.01);
    float turned = 1.0 - max(dot(normal, eye), 0.0), much = 0.18 + 0.82 * turned * turned, below = smoothstep(0.0, 0.14, -back.z) * (1.0 - 0.8 * smoothstep(0.30, 0.75, -back.z));
    vec3 room = FromGround / max(brightest(FromGround), 0.01) * (0.8 * below) + Ambient / max(brightest(Ambient), 0.01) * (smoothstep(-0.02, 0.10, back.z) * (0.12 + 0.70 * smoothstep(0.35, 0.95, back.z)));
    if (Pane.w > 0.0) room += windows_in_lacquer(back) * 1.5;
    float inside = gathers.a / max(entered, 0.01);
    lit *= (0.36 + 0.70 * inside) * mix(hue, vec3(1.0), 0.4 + 0.6 * inside) * ((1.0 - 0.35 * turned * turned) * (1.0 - 0.6 * much));
    return lit + (0.25 + 0.75 * hue) * gathers.rgb * 0.95 + room * (0.35 + 0.65 * hue) * (much * open * min(brightest(dull), 1.0));
}
void main() {
#ifdef WORKED_FACES
    // Take differences before any pixel can leave. The grain and its edges follow the same piece as the colour.
    bool worked_face = weave.z < -0.5;
    vec3 right = dFdx(world.xyz), down = dFdy(world.xyz);
    vec2 dx = dFdx(fibres.xy), dy = dFdy(fibres.xy);
    vec2 off = off_middle(dx, dy);
#else
    const bool worked_face = false;
#endif
    if (form.z > 5.5) {
        gl_FragColor = form.z > 7.5 ? soft_light(world.w * gleams_there(form.z, world.xy)) : form.z > 7.1 ? film_of_water() : form.z > 6.5 ? running_water() : shade_there(world.w, Strength.x);
        gl_FragColor *= 1.0 - Gone;
        return;
    }
    if (is_steel(family)) {
        vec4 pixel = its_steel();
        face = normalize(facing);
        light_up(world.xyz, face, 1.0, 1.0, vec2(0.0), 0.5, 0.35);
        gl_FragColor = shown(steel(pixel.rgb, face, dull, world.w) * (1.0 - Shaded.y), pixel.a);
        return;
    }
    float small = floor((own + 4.0) / 8.0), lent = own - 8.0 * small;
    // A shape of one colour shows one pixel everywhere. Its grain belongs to its place in the room, on all of its sides.
    bool plain = form.z > 3.5, tiled = form.z > 4.5 || (form.z > 2.5 && !plain);
    vec2 from = read_skin(at);
    vec4 pixel = texture2D(gm_BaseTexture, (plain ? at : from) * Canvas.xy);
    if (pixel.a < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    // A warning already carries its own light, even where another lamp would leave a glint.
    if (special > 4.5) {
        gl_FragColor = shown(pixel.rgb * (Present * (1.0 - Shaded.y) / pixel.a), pixel.a) * (1.0 - Gone);
        return;
    }
    vec3 colour = pixel.rgb * ((plain ? 1.0 : skin.a * 2.0) / pixel.a);
    if (plain) colour = own_stone(colour, at, normalize(facing).z, world.z - Floor);
    float sunk = plain ? 0.0 : depth_there();
    float up = world.z * 1.1 - world.y * 0.8;
    vec2 on = !plain ? vec2(at.x, -at.y) : abs(special - 1.0) < 0.5 ? vec2(-up, -world.x - world.y * 0.1) : vec2(world.x + world.y * 0.6, up);
#ifdef AROUND
    if (plain && Sides > 0.5) {
        on = on_face(world.xyz, facing);
        if (abs(special - 1.0) < 0.5) on = -on.yx;
    }
#endif
    vec4 fine = vec4(0.0);
    float grain = 0.0, told = screen;
    vec2 slope = slope_there * matter.w;
    vec3 relief = vec3(0.0);
    face = normalize(facing);
    if (plain && special < 1.5 && max(weave.x - 0.2, weave.z - 0.45) > 0.0) {
        // Rock through which a glow runs is broken another way on each of its faces.
        if (Beat.y > 0.0) on = on_face(world.xyz, facing);
        // Stone looks as if the mason of the walls had made it, and as smooth as they are where that is asked for (paint_box.h).
        vec4 worked = worked_stone(on);
#ifdef AROUND
        worked += finer_stone(on, length(world.xyz - EyeAt)) * vec4(0.55, 0.55, 0.40, 0.0);
        if (Sides > 0.5) worked *= shows_marks(normalize(facing), normalize(EyeAt - world.xyz));
#endif
        worked *= abs(fract(at.y) - 0.25) < 0.1 ? 0.4 : 1.0;
        colour *= 1.0 + 1.1 * worked.z;
        slope = vec2(worked.x, -worked.y) * (0.6 * matter.w);
        // That comes from below, out of its depth, and shows all of its small edges. Without them a large face would look like paper.
        if (Beat.y > 0.0) told *= clamp(1.0 - 1.1 * worked.y - 0.45 * worked.x, 0.0, 2.2);
#ifdef WORKED_FACES
        if (worked_face) {
            float width = max(length(right), length(down));
            relief = weave.z < -1.125 ? nicked(world.xyz - Stands, face, width) : dressed(world.xyz - Stands, face, width);
        }
#endif
    } else if (plain && fibres.z > 1.5) {
        slope = barked(colour, sunk);
    } else if (plain && weave.y > 0.0) {
        vec2 place = fibres.z > 0.5 ? vec2(abs(atan(fibres.y, fibres.x + 0.001)), length(fibres.xy) + RINGS) : along_board();
        float growth = grain_at(place / 64.0).g;
        grain = weave.y * (growth - 0.5) * (fibres.z > 0.5 ? 2.2 : 1.35);
        slope = vec2(-grain * matter.w);
#ifdef WORKED_FACES
        if (worked_face) relief = planed(place, right, down, dx, dy, off, face, growth, sunk) * matter.w;
#endif
    } else {
        // A fine thread follows the folds of the bedding. The coarser diagonal grain would read as stripes.
        bool cloth = plain && special > 0.5 && weave.w > 0.0;
        vec2 thread = vec2(world.x, world.y - world.z * 0.48);
        fine = grain_at((cloth ? thread * 2.7 : on * (matter.z > 0.0 ? 1.6 : 1.0)) / 64.0) - 0.5;
        grain = cloth ? dot(fine.xz, vec2(0.085, 0.055)) : dot(fine, vec4(weave.xy, max(weave.z, 0.0), weave.w)) * (plain ? 1.0 : 0.35);
        if (tiled && special > 0.5) grain = 0.14 * fine.y;
        // A lock of wool has a soft bright tip and a darker root. Break up the straight threads underneath.
        if (cloth && abs(fract(at.y) - 0.25) < 0.1) {
            vec2 nap = grain_at((thread * 0.88 + fine.zx * 0.48) / 64.0).xz - 0.5;
            grain += 0.20 * nap.x + 0.12 * nap.y;
            slope = nap * 0.32;
        } else if (plain) slope = vec2(-grain * matter.w);
#ifdef AROUND
        // Plaster is known by the quarter of a pixel that it shows, as smooth stone is.
        if (plain && !cloth && Sides > 0.5 && abs(fract(at.y) - 0.25) < 0.1) {
            vec3 strokes = trowelled(on, length(world.xyz - EyeAt));
            slope += slope_on(facing, strokes.xy);
            grain += strokes.z;
        }
#endif
#ifdef WORKED_FACES
        if (weave.z < -1.5) relief = binding(right, down, vec2(dx.x, dy.x) * 0.25, face, sunk);
        else if (worked_face) relief = forged(world.xyz - Stands, face, max(length(right), length(down)));
#endif
    }
    float gloss = matter.x, sharpness = matter.y, sheen = 0.0;
    // Crystals glow a little, each of their sides as much as light goes through it.
    float fire = matter.z < -1.5 ? 1.0 : max(special * step(form.z, 0.5) * burns(colour), -1.6 * matter.z * step(-0.5, matter.z) * world.w);
    if (tiled) {
        lay_tiles(colour);
        gloss *= smoother;
    }
    if (abs(special - 2.0) < 0.5) grow_moss(colour, fine, room_is_lit());
    if (form.z > 0.5 && form.z < 2.5) {
        hang_leaves(colour);
        gloss *= leafy * leaf.b;
        // Of a wet leaf only the drop on it shines.
        vec2 drop = leaf.rg - vec2(0.44, 0.62);
        if (Night.z + Soaked.x > 0.0) gloss += (Night.z + Soaked.x) * leafy * (1.6 * exp(dot(drop * drop, vec2(-26.0, -22.0))) - 0.16) * leaf.b;
        sunk *= 1.0 - leafy;
        sheen = narrow(dot(reflect(normalize(world.xyz - EyeAt), face), KeyFrom), 5.0) * leafy * leaf.b;
    } else {
        normal = worked_face && weave.y > 0.0 && special > 0.5 ? face : tilted(face, slope);
        if (worked_face) {
            // A broad light high in the sky fills the shallow cuts. Leave the long ridges on upright boards.
            float high_sun = (1.0 - LowSun.x) * smoothstep(0.35, 0.55, Ambient.b);
            if (weave.z < -1.5) {
                relief *= 1.0 - 0.14 * high_sun;
                sunk *= 1.0 - 0.32 * high_sun;
            } else if (weave.y <= 0.0 || special < 0.5) {
                relief *= 1.0 - (matter.z > 0.0 ? 0.62 : 0.39) * high_sun;
                sunk *= 1.0 - 0.55 * high_sun;
            }
            normal = normalize(normal + relief);
        }
    }
    colour = mix(toned(colour, family.xyz), colour, fire);
    vec3 hidden = vec3(0.0);  // what the dark takes of its colour, and what glows beside it in an upper storey shows all the same
    if (plain) colour = beside_flames(colour, at);
    if (lent > 0.5) {
        vec3 seen = mix(shown_high(world.xyz, normal), vec3(1.0), fire);
        hidden = colour * (1.0 - seen);
        colour *= seen;
        gloss *= max(seen.r, max(seen.g, seen.b));
    } else if (lent < -0.015) {
        // It is 0.03 and more if there is any. What is left of `small` is never quite 0, and beside() would make four times the light of that.
        colour *= beside(-lent, world.xy, normal);
    }
    vec4 dark = dark_there();
    float high = max(world.z - Floor, 0.0);
    vec2 reach = still_over(world.xy + facing.xy * 1.2, high, 1.5 * LowSun.w * max(facing.z, 0.0) * step(1.0, high));
    if (Fall.x < 1.0) {
        // Whoever throws it stands between this place and its light. Then the floor right below is dark as well, and nobody has a shadow on what is over him.
        dark.a = texture2D(Shadow, OnFloor.xy + (world.xy + Fall * high) * OnFloor.zw).a;
        if (dark.a > 0.0 && high > 1.0) dark.a = min(dark.a, texture2D(Shadow, OnFloor.xy + world.xy * OnFloor.zw).a);
        // The ground below a beam may have light where the beam itself lies in its own shadow.
        if (high > 24.0 && all(greaterThan(world.xy, Beam.xy)) && all(lessThan(world.xy, Beam.zw))) {
            float from = max(still_comes.x, still_comes.y - 3.0);
            reach.x = clamp((high - from) / max(still_comes.y - from, 1.0), 0.0, 1.0);
        }
    }
    if (facing.z > 0.6 && high > 4.0) dark.r = mark_above(world.xy);  // Stand::kFlat
    // Less than a floor: one sees its form by its own light and dark sides, and most of its shade is its own.
    sunned = 1.0 - 0.82 * SunFall.w * (1.0 - reach.x * (1.0 - dark.a) * (1.0 - Shaded.x));
    find_sky(0.5 * normal.z, 1.0);
    // What is steep has light from more than above it.
    float open = world.w * under * mix(1.0, reach.y, 0.55 + 0.45 * clamp(normal.z, 0.0, 1.0)) * (1.0 - 0.45 * dark.r), key = mix(open, 1.0, 0.5) * moonlight(world.xy) * through_clouds(world.xy);
    if (Night.z + Soaked.x > 0.0) soak((Night.z + Soaked.x) * open * (0.45 + 0.55 * max(face.z, 0.0)) * (1.0 - 0.70 * leafy), colour, gloss, sharpness);
    // Of its own shadow it asks before each of its sides, further out than an edge that lies over that, and it does not get up to its top.
    find_kept(OnFloor.xy + (world.xy + facing.xy * 4.0) * OnFloor.zw, OnFloor.zw, high + 1.5);
    find_whole(tiled ? normalize(facing) : face);
    sheen *= on_whole();
    sunny = on_warm(sun_at(world.xyz, sharp_on(face)), colour) * ((1.0 - 0.92 * (1.0 - mix(1.0, reach.x * (1.0 - dark.a), Settled) * (1.0 - Shaded.x))) * mix(open, 1.0, 0.6));
    daylight = by_windows;
    if (sunny.r + sunny.g > 0.004 || daylight.x > 0.2 * Sun.g) {
        // What stands before it takes its piece out of the light of a window, and who moves there, as with that of the main light.
        float comes = comes_in(world.xy + facing.xy * 1.5, high + 1.5 * step(1.0, high));
        if (Fall.x < 1.0) {
            vec2 on = OnFloor.xy + world.xy * OnFloor.zw;
            float moving = texture2D(Shadow, on + SunFall.xy * high * OnFloor.zw).g;
            if (moving > 0.0 && high > 1.0) moving = min(moving, texture2D(Shadow, on).g);
            comes *= 1.0 - moving;
        }
        sunny *= comes;
        daylight.x *= comes;
    }
    dark.gb *= step(0.001, Night.z);  // From here on these are the lamps of a storm.
    thrown.rgb += FromGround * (open * max(0.55 - 0.55 * normal.z, 0.0));
    vec3 hot = vec3(0.0);
    if (Taken.a > 0.0) {
        // Something round has it from several sides, each as much as it turns there.
        vec3 turned = normal * normal;
        upright = 1.0 - turned.z;
        vec2 on = OnFloor.xy + world.xy * OnFloor.zw, before = 6.0 * OnFloor.zw;
        const float kSome = 0.05;  // Hardly any place turns to all three sides.
        vec3 beside = vec3(0.0), level = vec3(0.0);
        if (turned.x > kSome) beside = returned_on(on + vec2(before.x * sign(normal.x), 0.0), 2.0 - sign(normal.x)) * turned.x;
        if (turned.y * step(0.0, normal.y) > kSome) beside += returned_on(on + vec2(0.0, before.y), 2.0) * turned.y;
        if (turned.z * step(0.0, normal.z) > kSome) level = returned_on(on, 0.0) * (turned.z * returned_level(high));
        // What hangs over lava has more of its light than the walls of its pit.
        float burnt = Burns * smoothstep(0.7, 1.4, beside.r - beside.b);
        beside *= returned_up(high) * (1.0 + burnt);
        hot = kHotAir * burnt;
        vec3 back = (beside + level) * (mix(open, 1.0, 0.75) * Taken.a);
        lacks = lacking(back);
        comes_back = back;
        paint = colour;
    }
    // What is drawn dark is a hole or a gap.
    float seen_in_it = small / 16.0 * (1.0 - fire) * smoothstep(0.10, 0.30, brightest(colour)), across = 0.56 - 0.38 * sharpness;
    // Under lacquer that light runs along the fibres of the wood, in streaks, and on metal it lies a little uneven, as a hammer has left it.
    if (plain && seen_in_it > 0.0) {
        if (weave.y > 0.0) seen_in_it *= clamp(0.75 + 8.0 * (grain_at(fibres.xy * vec2(0.4, 1.7) / 64.0).g - 0.5), 0.1, 1.4);
        else seen_in_it *= clamp(1.0 + 0.9 * fine.z * step(0.1, matter.z), 0.15, 1.6);
    }
    // Beaten gold is a sheet and no mirror: a light in it is wide, and as yellow as itself.
    bool beaten = plain && matter.z > 0.9 && special > 0.5;
    if (beaten) across += 0.12;
    mirrors = plain && abs(matter.z + 0.2) < 0.05 ? step(0.004, seen_in_it) : 0.0;
    globe = mirrors * step(abs(form.z - 4.1), 0.04);
    jewel = mirrors * step(abs(form.z - 4.45), 0.04);
    if (globe > 0.0) seen_in_it = 1.0, across = 0.29;  // nothing in a dungeon is polished as that
    ends = step(0.004, seen_in_it) / (across * across);
    float facets = 1.0;
#ifdef WORKED_FACES
    // The projected area loses some of what a sloping face gathers. Keep that small part, less where two pieces meet.
    if (worked_face && dot(relief, relief) > 0.000001) {
        float ridge = over_ridges(relief, face, key, dark.gb);
        facets += ridge * (weave.y > 0.0 ? 1.0 : 0.82) + 0.21 * min(dot(relief, relief), 0.6) - 0.12 * sunk;
    }
#endif
    light_up(world.xyz, normal, open * (1.0 - 0.22 * sunk), key, dark.gb, sharpness, 0.35);
    dull *= 1.0 - 0.55 * dark.r;
    vec3 more = least_on(normal) + ScreenHue * (told * 3.0);
    // What is spared of bright light has nothing to do with its grain, or that would be gone in the sun.
    float spared = spare(dull + more, family.w);
    dull = dull * (1.0 + grain * 1.5) + more;
    dull = mix(dull * spared, vec3(1.75), fire);
    shine *= spared;
    // A tall window draws out along the curve. Rough clay scatters much more of its light than glaze.
    if (plain && special > 0.2 && special < 0.4 && Pane.w > 0.0) {
        vec3 window = PaneAt[0].xyz - vec3(SunFall.xy * PaneAt[0].z, 0.0);
        vec3 toward = normalize(window - world.xyz), eye = normalize(EyeAt - world.xyz);
        if (special < 0.3) {
            // The height of the window limits one wash of light over the whole door.
            // The tilt of each piece of glass breaks it at the bars.
            float across = face.x - clamp(0.36 * toward.x + 0.35 * eye.x, -0.26, 0.26);
            float height = (world.z - 24.0) * 0.058 + 3.5 * face.z;
            shine += Sun * (0.42 * exp(-112.0 * across * across - 1.85 * height * height));
        } else {
            vec3 miss = (toward - reflect(-eye, face)) * vec3(1.0, 1.0, 0.54);
            shine += Sun * ((gloss > 0.6 ? 0.32 : 0.055) * exp(-14.0 * dot(miss, miss)));
        }
    }
    if (sharpness > 0.95 && Pane.w > 0.0) shine += windows_in_lacquer(reflect(normalize(world.xyz - EyeAt), normal)) * 1.1;
    vec3 lit = finished(warmed(with_edge(colour, normal.z * (1.0 - fire)), family * (1.0 - fire), dull), normal, gloss * (1.0 - sunk) * (1.0 + grain * 2.0) * (1.0 - fire), max(matter.z, 0.0));
    lit *= facets;
    lit += ScreenHue * (told * 0.30 * (1.0 - fire) * Present) + hot;
    if (Beat.x >= 1.0) lit += hidden * ScreenHue * (max(told, 0.0) * 3.0 * Present);
    // A flash that is too bright for the picture gets paler, or only its red would still grow.
    vec3 glowing = colour * (shining(special, colour) * Present);
    glowing += 0.5 * min(4.0 * Flares, 1.0) * max(brightest(glowing) - 1.0, 0.0);
    lit = mix(with_glints(lit, colour, gloss * (1.0 - sunk) * (1.0 - fire), max(matter.z, 0.0)), brighter(max(lit, glowing), 1.45, 1.0 - step(3.5, special)), fire) + Key * (sheen * 0.20);
    if (globe > 0.0) lit = as_a_ball(lit, colour, normal, open);
    if (jewel > 0.0) lit *= deep_there(normal);
    if (small_light.a > 0.0) {
        small_light *= seen_in_it * min(2.8 * Strength.y, 1.0) / max(small_light.a, 1.0);
        vec3 hue = colour * 1.35 + 0.1;
        hue = 0.5 * (min(hue, 1.0) + hue / max(brightest(hue), 1.0));
        lit = brighter(lit * (1.0 - small_light.a) + small_light.rgb * mix(vec3(1.0), hue, beaten ? 0.85 : 0.5 * max(matter.z, 0.0)), 1.5, small_light.a);
    }
    if (screen < 0.0) lit *= -screen;
    gl_FragColor = shown(lit * (1.0 - Shaded.y), pixel.a) * ((1.0 - Gone) * (plain ? 1.0 - form.w : 1.0));
}
)";

constexpr const char* kBodyPlain = R"(
varying vec3 light;
varying vec3 gleam;
varying float lighter;
varying vec4 small;
varying float ends;
varying vec4 family;
uniform vec3 KeyFrom, SunWay;
uniform float Floor;    // the height of the one below it
uniform float Darker;   // so much darker is a floor without the main light,
uniform vec3 ShadeHue;  // and what is left has this colour
uniform float Present;  // how much of its room is there, also of what burns or glows
#ifdef SMALL
uniform vec4 Veil;      // the light of the air before it, and how much of it that hides
#endif
void main() {
    if (form.z > 5.5) {
        if (form.z < 6.5) {
            gl_FragColor = shade_there(light.b, light.r);
        } else if (form.z > 7.5) {
            gl_FragColor = soft_light(light);
        } else {
            vec2 film = film_there(at, world.w <= 0.01);
            gl_FragColor = vec4(light * (0.8 * film.x), film.y);
        }
        return;
    }
    if (is_steel(family)) {
        vec4 pixel = its_steel();
        gl_FragColor = shown(steel(pixel.rgb, normalize(facing), light, world.w), pixel.a);
        return;
    }
    // A shape of one colour shows one pixel everywhere.
    bool plain = form.z > 3.5, leaves = form.z > 0.5 && form.z < 2.5, tiled = form.z > 4.5 || (form.z > 2.5 && !plain);
    vec4 pixel = texture2D(gm_BaseTexture, (plain ? at : read_skin(at)) * Canvas.xy);
    float tone = plain ? 1.0 : skin_tone;
    vec3 colour = pixel.rgb * (tone * lighter / max(pixel.a, 0.004));
    if (plain) colour = own_stone(colour, at, normalize(facing).z, world.z - Floor);
    float fire = special > 2.5 ? light.r : special * step(form.z, 0.5) * smoothstep(0.30, 0.55, colour.r - colour.b) * smoothstep(0.80, 0.95, colour.r);
    vec3 lit = light;
    if (leaves || tiled) {
        face = normal = normalize(facing);
        float before = max(dot(face, KeyFrom), 0.25);
        if (leaves) {
            hang_leaves(colour);
        } else {
            lay_tiles(colour);
            normal = face;
        }
        // Half of the light there comes from one side.
        lit *= 0.5 * under + 0.5 * max(dot(normal, KeyFrom), 0.0) / before;
    }
    if (special > 1.5 && special < 2.5) {
        // Its small leaves are those of a hedge.
        face = normalize(facing);
        vec4 small = texture2D(Leaves, vec2(world.x + world.y * 0.6, world.z * 1.1 - world.y * 0.8) / 40.0) - 0.5;
        grow_moss(colour, vec4(small.b * 0.6 - 0.1, small.r * 0.3, small.b * 0.6, 0.3 * small.g), 1.0);
    }
    vec4 dark = dark_there();
    if (facing.z > 0.6 && world.z - Floor > 4.0) dark.r = mark_above(world.xy);
    lit *= (1.0 - 0.62 * dark.r) * (1.0 - Darker * dark.a) * mix(vec3(1.0), ShadeHue, dark.a);
    // The light from a window climbs what stands there: this place has as much of it as the one of the floor behind it on its way.
    if (Pane.w > 0.0) lit += 0.6 * on_warm(sun_past(OnFloor.xy + (world.xy + SunFall.xy * (world.z - Floor)) * OnFloor.zw, world.z - Floor), colour) * max(dot(facing, SunWay) / SunWay.z, 0.0);
#ifdef SMALL
    // The light of a torch comes through it.
    float veil = Veil.a > 0.0 ? Veil.a * (1.0 - min(2.4 * max(lit.r - lit.b, 0.0), 0.85)) : 0.0;
#endif
    float spared = spare(lit, family.w);
    lit *= spared;
    vec3 seen = toned(colour, family.xyz);
    if (plain) seen = beside_flames(seen, at);
    seen = with_edge(seen, facing.z);
    // A limit for each colour alone turns gold green beside a flame, and one for all of them makes it copper and pale stone orange. So it is halfway between them for
    // gold, and the first one for what is pale.
    lit *= warmed(seen, family, lit);
    vec3 all = lit;
    float full = 0.5 * clamp(5.0 - 6.2 * dot(seen, vec3(0.30, 0.59, 0.11)), 0.0, 1.0);
    lit = mix(shoulder(lit), lit * min(0.56 / max(max(lit.r, max(lit.g, lit.b)), 0.01) + 0.20, 1.0), full);
    lit += (1.0 - 0.5 * lit) * gleam * (spared * tone * (1.0 - 0.9 * SunFall.w * dark.a));
    // Here only the direction of daylight is known.
    if (plain && abs(special - 0.25) < 0.05 && Pane.w > 0.0) {
        float across = facing.x + clamp(0.32 * SunFall.x, -0.26, 0.26);
        lit += 0.16 * Sun * (1.0 - smoothstep(0.02, 0.17, abs(across)));
    }
    if (ends < 0.0) lit = gilded(lit, all, seen, 1.0);
    if (abs(small.w) > 0.004) {
        bool jewel = small.w > 4.0;  // its corners say themselves how far they are from that light
        vec3 beside = jewel ? small.xyz : (normalize(facing) - normalize(small.xyz)) * vec3(0.45, 1.0, 1.0);
        float much = (jewel ? small.w - 8.0 : abs(small.w)) * (1.0 - smoothstep(0.5, 1.0, dot(beside, beside) * abs(ends))) * smoothstep(0.10, 0.30, max(colour.r, max(colour.g, colour.b)));
        vec3 own = seen * 1.35 + 0.1;
        own = 0.5 * (min(own, 1.0) + own / max(max(own.r, max(own.g, own.b)), 1.0));
        lit = mix(lit, (0.62 + 0.38 * light / max(max(light.r, max(light.g, light.b)), 0.01)) * mix(vec3(1.0), own, small.w < 0.0 ? 0.85 : 0.5 * step(ends, 0.0)), much);
    }
    if (special > 2.5) colour *= 1.0 + gleam.r;
    if (special > 4.5) gl_FragColor = shown(pixel.rgb * (light.r / max(pixel.a, 0.004)), pixel.a);
    else gl_FragColor = shown(mix(lit, brighter(colour * (shining(special, colour) * Present), 1.45, 1.0 - step(3.5, special)), fire), pixel.a);
#ifdef SMALL
    if (Veil.a > 0.0) gl_FragColor.rgb = gl_FragColor.rgb * (1.0 - veil) + Veil.rgb * (veil * gl_FragColor.a);
#endif
}
)";

// Its shadow on a floor, away from the main light or from a lamp.
constexpr const char* kBodyShadeVertex = R"(
uniform vec4 From;      // of the main light the way of the shadow for one pixel of height. Of a lamp its place, height over the floor, 1 / its reach
uniform float Floor;    // its height
uniform vec4 Shade;
varying vec4 dark;
void main() {
    vec3 stands = place();
    dark = Shade * (1.0 - lies);
    if (From.z <= 0.0) {
        stands.xy += From.xy * (card > 0.5 ? rise * 1.65 : stands.z - Floor);
    } else {
        vec2 way = foot.xy - From.xy;
        float far = max(length(way), 1.0), part = max(1.0 - far * far * From.w * From.w, 0.0);
        dark *= min(part * part * 1.6, 1.0) * smoothstep(8.0, 14.0, far);
        // That of a card never falls just to its side, where it would only be a line.
        if (card > 0.5) way.y = way.y < 0.0 ? min(way.y, far * -0.5) : max(way.y, far * 0.5);
        stands.xy += normalize(way) * ((card > 0.5 ? rise : stands.z - Floor) * clamp(far / From.z * 0.55, 0.3, 1.5));
    }
    gl_Position = gm_Matrices[4] * vec4(stands.xy, 0.0, 1.0);
}
)";
constexpr const char* kBodyShadeFragment = R"(
varying vec2 at;
varying vec4 dark;
uniform sampler2D gm_BaseTexture;
uniform vec4 Flat;
uniform vec2 Over, FlatSize;  // the size of a picture there, less half a pixel
uniform vec4 Canvas;          // 1 / the size of that with the flat pictures
float there(vec2 aside) { return texture2D(gm_BaseTexture, (at + aside) * Canvas.xy).a; }
float inside(vec2 on) {
    vec2 is_in = step(vec2(0.0), on) * step(on, FlatSize + 0.5);
    return is_in.x * is_in.y;
}
void main() {
    // Only what is on the two pictures of scenery, among the stones below them, or painted in one colour. No light comes through where two
    // parts of a body meet.
    vec2 on = at - Flat.zw;
    float much = there(vec2(0.6, 0.6)) + there(vec2(-0.6, 0.6)) + there(vec2(0.6, -0.6)) + there(vec2(-0.6, -0.6));
    float below = step(608.0, at.y) * (step(at.y, 752.0) + step(872.0, at.y) * step(at.y, 1056.0));
    gl_FragColor = dark * (min(much * 0.5, 1.0) * max(max(inside(on), inside(on - Over)), below));
}
)";

// Light that covers what has just appeared, up to a line that sinks (Standing::draw_light_on). It is a little nearer than the body, and never behind that.
constexpr const char* kBodyOfLightVertex = R"(
uniform float Covers;   // how high the line is, over the foot of the body
varying vec2 lit;       // how far this is below it, and how much it faces up
void main() {
    vec3 stands = place();
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    float up = sqrt(max(1.0 - dot(aside, aside), 0.0));
    lit = vec2((Covers - in_Position.z) / 5.0, up);
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
    gl_Position.z -= 0.0002 * gl_Position.w;
}
)";
// White above and golden where it faces him, so one sees what it is going to be. Where it ends it glows like embers. It is larger than any flame and
// comes in dark rooms, so with HDR it stays below one (brighter.h).
constexpr const char* kBodyOfLightFragment = R"(
varying vec2 lit;
void main() {
    float much = clamp(lit.x, 0.0, 1.0);
    vec3 light = mix(vec3(1.25, 0.62, 0.20), mix(vec3(1.25, 1.03, 0.64), vec3(1.25, 1.20, 1.04), lit.y), much);
    gl_FragColor = shown(brighter(light, 1.3, 1.0), much);
}
)";

// Upside down below its feet, for floors that mirror.
constexpr const char* kBodyMirroredVertex = R"(
uniform vec3 Lean;
uniform float Floor;
uniform float Fades;    // for every pixel of height (mirror.h)
uniform vec2 Shaded;
varying vec4 seen;      // how much of it the game's light shows, and how much is left
void main() {
    vec3 stands = place();
    float left = max(1.0 - max(card > 0.5 ? rise : stands.z - Floor, 0.0) * Fades, 0.2);
    if (card > 0.5) stands -= Lean * rise;
    else stands.z = Floor * 2.0 - stands.z;
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
    seen = vec4((painted > 0.5 ? shown_there(foot.xy, vec3(0.0, 0.0, 1.0)) : vec3(1.0)) * (1.0 - Shaded.y), 1.0) * left;
    // Soft light (gleams.h) is no body. Here it would be a pane in its colour.
    if (abs(kind - 26.0) < 0.5 && flags > 127.5) gl_Position = vec4(2.0, 2.0, 0.0, 1.0);
}
)";
constexpr const char* kBodyMirroredFragment = R"(
varying vec2 at;
varying vec4 seen;
uniform sampler2D gm_BaseTexture;
uniform vec4 Canvas;
void main() { gl_FragColor = texture2D(gm_BaseTexture, at * Canvas.xy) * seen; }
)";

}  // namespace beyond
