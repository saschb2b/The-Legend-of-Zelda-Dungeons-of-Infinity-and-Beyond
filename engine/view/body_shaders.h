// The shaders of scenery: boxes, cards that face the camera and crowns of leaves. solids.h says what their corners carry.
#pragma once

namespace beyond {

// The game's pictures are dark where it is dark. What this view paints itself is as dark as they are beside it (Lighting::shown_at). That needs
// kLight.
constexpr const char* kGameLight = R"(
uniform vec4 Patches[12];   // of the light in dark rooms: the middle, 1 / its reach, and how bright it is there. The first that is not bright is the end
uniform vec3 PatchHues[12]; // a red one shows only what is red of a grey stone
uniform vec3 Everywhere;    // what all of them give to every place together, however far away they are
float room_is_lit() { return clamp((Strength.z - 0.08) / 0.92, 0.0, 1.0); }
// How much the game shows of a place. No shades are drawn on what has only a colour, and between lamps on all sides it would have none. So a side
// that looks to where that light comes from gets more of it than a floor, and one that turns away less. What the flat picture draws further away from
// everything in the room than it stands here gets less, too.
float turns_there = 1.0;  // the last of these sides
vec3 shown_further(vec2 place, float further, vec3 normal) {
    float open = room_is_lit(), all = max(Everywhere.r, max(Everywhere.g, Everywhere.b));
    if (open > 0.99) return vec3(1.0);
    vec3 lit = Everywhere;
    vec2 from = vec2(0.0);
    for (int i = 0; i < 12; i++) {
        if (Patches[i].w <= 0.0) break;
        vec2 way = Patches[i].xy - place;
        // Never below 0, and nobody leaves out the rest of the round: some compilers take the root all the same, and all of this place is black then.
        float far = length(vec3(way, further)), left = max(1.0 - far * Patches[i].z, 0.0);
        float much = Patches[i].w * left * left * sqrt(left);
        lit += PatchHues[i] * much;
        all += much;
        from += way * (much / max(far, 8.0));
    }
    turns_there = max(0.45 + 0.55 * normal.z + 0.75 * dot(normal.xy, from) / max(all, 0.001), 0.2);
    return mix(min(lit, vec3(1.0)) * turns_there, vec3(1.0), open);
}
vec3 shown_there(vec2 place, vec3 normal) { return shown_further(place, 0.0, normal); }
// It has what is high further up. So the frame of a door hardly gets any of the small light in it, and what stands between large ones as much as below.
vec3 shown_high(vec3 place, vec3 normal) { return shown_further(place.xy, 0.6 * max(place.z, 0.0), normal); }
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
vec3 tumbled(vec3 way) { return Tumbled.xyz == vec3(0.0) ? way : way + 2.0 * cross(Tumbled.xyz, cross(Tumbled.xyz, way) + Tumbled.w * way); }
uniform vec4 Vane;      // the pole of the weathercock (weathercock.h), how far the bird has turned on that, and its wheel around the axle
varying vec2 at;        // its picture on the canvas, in pixels
float flags = 0.0, kind = 0.0, card = 0.0, rise = 0.0, blow = 0.0, plain = 0.0, lies = 0.0;
vec2 taken = vec2(0.0); // the place in the room that its colour is from
float painted = 0.0;    // 1: its colour is one of this view (Props::kOnCanvas), and not from the game's pictures
vec3 foot = vec3(0.0);  // where that corner is without wind
float turns = 0.0;      // 1 for that bird, and 2 for its wheel
vec3 grown = vec3(0.0, 0.0, -1.0);  // of wood in one colour: where on its piece that corner is, and 1 for a cut end (wood_grain.h). Below 0: nobody has said it
vec3 turned_by(float angle, vec3 axis, vec3 way) { return way * cos(angle) + cross(axis, way) * sin(angle) + axis * (dot(axis, way) * (1.0 - cos(angle))); }
vec3 turned_with(vec3 way) { return turned_by(Vane.z, vec3(0.0, 0.0, 1.0), turns > 1.5 ? turned_by(Vane.w, AXLE, way) : way); }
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
        vec3 pole = vec3(Vane.xy, 0.0), middle = pole + (turns > 1.5 ? WHEEL_AT : vec3(0.0));
        foot = pole + turned_with(foot - middle) + turned_by(Vane.z, vec3(0.0, 0.0, 1.0), middle - pole);
    }
    if (plain > 0.5 && drawn.y >= 32768.0) {
        vec2 canvas = vec2(floor(drawn.x / 65536.0) * 65536.0, 32768.0), pixel = drawn - canvas, high = floor(pixel / 2048.0);
        vec2 said = floor((high + fract(pixel)) * vec2(64.0, 128.0) + 0.5);
        grown = said.y < 1024.0 ? vec3(said / vec2(4.0, 8.0), 0.0) : vec3((said - vec2(1024.0, 1536.0)) / 8.0, 1.0);
        pixel = floor(pixel - high * 2048.0) + 0.5;
        // Of its place only this is left. It is the one that the picture shows, or the one in the paint box.
        pixel = canvas.x < 98304.0 ? Flat.xy + mod(pixel - Flat.xy + 512.0, 2048.0) - 512.0 : vec2(pixel.x, PAINT_BOX + mod(pixel.y - PAINT_BOX, 2048.0));
        drawn = vec2(canvas.x, 0.0) + pixel;
    }
    vec3 stands = foot;
    lies = mod(floor(flags / 64.0), 2.0);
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
uniform float Least;    // light that is there even in the dark
uniform vec2 Shaded;    // how much of the main light walls keep from a thing, and how dark the way is that it stands in
uniform float Own;      // how much a thing keeps its own colours in every area. Above 1 it is lighter than what is around it, too
uniform vec3 ScreenAt, ScreenHalf, ScreenHue;  // the screen that runs on this machine: its middle, half its size and its light (screen_light.h). 0: none
#ifndef FULL
uniform vec3 FromGround; // what comes back from there by day
#endif
varying vec4 form;      // place on a ball; 1 leaves on a ball, 2 other leaves, 3 tiles of a roof; how much the wind blows.
                        // 4 for what has only one colour, 5 for tiles in one colour, 6 for a shade, 7 for water that runs down a wall, 8 for soft light, a quarter
                        // for what lies on a floor
varying float special;  // its flames shine, or it is a large crown, or has shingles or an upright grain. 2: old stone with moss on it. 3: it glows everywhere,
                        // and 4 is a screen that runs
varying vec4 world;     // and light from above
varying vec3 facing;
#ifdef FULL
uniform vec4 Surfaces[2 * MATTERS];
varying vec4 matter;
varying vec4 weave;
varying float own;      // `painted`, or below 0 how much the game shows of the place that its one colour is from
varying float screen;   // how much of its light gets here
varying vec3 fibres;
#else
uniform vec2 Shining[MATTERS];  // of every matter: how much it shines, and how narrowly
varying vec3 light;
varying vec3 gleam;        // what it shows of the main light on top of that
varying float lighter;     // this place than the one that its one colour is from
#endif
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
    float up = sqrt(max(1.0 - dot(aside, aside), 0.0)), open = card > 0.5 ? 0.76 + 0.24 * smoothstep(0.0, 12.0, rise) : in_Colour.b;
    // A card leans back towards the eye.
    vec3 normal = card > 0.5 ? vec3(aside.x, 0.829 * aside.y + 0.559 * up, 0.829 * up - 0.559 * aside.y) : vec3(aside, up);
    normal = tumbled(Tumbled.w < 0.0 ? vec3(normal.xy, -normal.z) : normal);
    if (turns > 0.5) {
        normal = turned_with(normal);
        if (turns > 1.5 && dot(normal, vec3(0.0, 0.559, 0.829)) < 0.0) normal = -normal;  // a blade is thin, and one sees both of its sides
    }
    foot.z += rise;
    form = vec4(aside, kind == 12.0 ? 2.0 - card : kind == 13.0 ? 3.0 + 2.0 * plain : kind == 26.0 ? 6.0 + 2.0 * step(128.0, flags) : kind == 4.0 && flags > 127.5 ? 7.0 : 0.25 * lies, blow);
    special = step(128.0, flags) * (kind == 24.0 ? 4.0 : plain > 0.5 && kind < 0.5 ? 2.0 : 1.0);
    world = vec4(foot, open * (1.0 - 0.25 * Shaded.x) * max(Own, 1.0));
    facing = normal;
    find_family(kind);
    family.x -= max(family.x, 0.0) * min(Own, 1.0);
    if (Own > abs(family.w)) family.w = min(Own, 1.0);
    if (plain > 0.5 && form.z < 4.5) form.z = 4.0 + 0.25 * lies;
#ifdef FULL
    int first = int(kind + 0.5) * 2;
    matter = Surfaces[first];
    weave = Surfaces[first + 1];
    own = has_lent_colour() ? painted - shown_where_taken() : painted;
    screen = from_screen(normal);
    fibres = grown;
#else
    float much = kind == 12.0 ? 0.3 : 1.0, wet = Night.z * open * (0.45 + 0.55 * up) * much, key = 0.0;
    lighter = 1.0;
    gleam = vec3(0.0);
    if (form.z > 5.5) {
        light = form.z > 7.5 ? in_Colour.bbb * shown_there(foot.xy, vec3(0.0, 0.0, 1.0)) : in_Colour.bbb;
        return;
    }
    vec3 there = vec3(1.0);
    if (painted > 0.5) there = shown_high(foot, normal);
    else if (has_lent_colour()) lighter = beside(shown_where_taken(), foot.xy, normal);
    if (room_is_lit() > 0.0) {
        // The gloss of the better qualities, but without that of lamps
        key = mix(open, 1.0, 0.5) * (1.0 - 0.75 * Shaded.x) * moonlight(foot.xy);
        vec2 shines = Shining[int(kind + 0.5)];
        shines = vec2(shines.x * much + 0.50 * wet, mix(shines.y, max(shines.y, 27.0), wet));
        vec3 back = reflect(normalize(foot - EyeAt), normal);
        float sun = max(dot(back, KeyShine), 0.0);
        gleam = Key * (key * sun / (shines.y - shines.y * sun + sun)) + Ambient * (0.16 * Strength.z * open * smoothstep(0.2, 1.0, back.z));
        gleam = (1.0 - exp(gleam * (shines.x * -Strength.y))) * ((1.0 - Shaded.y) * there);
    }
    light = limited(dull_light(foot, normal, world.w, key, 0.35) + FromGround * (world.w * max(0.55 - 0.55 * normal.z, 0.0)) + Least) * ((1.0 - Shaded.y) * (1.0 - 0.38 * wet) * there);
    vec3 screen = ScreenHue * from_screen(normal);
    light += screen * 3.0;
    gleam += screen * 0.30;
    if (special > 1.5 && room_is_lit() < 0.5) special = 0.0;
    if (kind == 24.0) special = 3.0 + step(128.0, flags), light = vec3(1.0);  // what burns or glows does so in the dark, too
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
// as that. Much light bleaches nothing that keeps its colours. And what lies on a floor is dark where that is.
constexpr const char* kOnItsFloor = R"(
float shining(float special) { return special > 3.5 ? 1.6 : 1.18; }
float spare(vec3 light, float own) { return 1.0 / max(1.0 + 0.85 * own * max(dot(light, vec3(0.30, 0.59, 0.11)) - 1.0, 0.0), 0.7); }
uniform sampler2D Shadow;
uniform vec4 OnFloor;   // a place in the room times the last two plus the first two is its place on that canvas
vec4 dark_there() { return abs(fract(form.z) - 0.25) < 0.1 ? texture2D(Shadow, OnFloor.xy + world.xy * OnFloor.zw) : vec4(0.0); }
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
uniform float Least;
uniform vec2 Shaded;
uniform float Rain;
uniform float Floor;    // the height of the one below it
uniform vec2 Fall;      // so far a shadow falls for every pixel of height. 1 and 1 for a thing: it would lie in its own
uniform vec4 Beam;      // of a gate (Props::beams), from its north-west corner to the other one. 0: there is none
uniform vec3 FromGround;  // what comes back from there by day. What looks up has none of it
// How light wood is there. Rings are the same lines, bent around the middle of a cut end, and closed because both halves are alike. Where nobody has said
// how it has grown, it is of boards from west to east, or upright ones.
float wood_there() {
    vec2 on = fibres.z > 0.5 ? vec2(abs(atan(fibres.y, fibres.x + 0.001)), length(fibres.xy) + RINGS) : fibres.xy;
    if (fibres.z < -0.5) {
        on = on_face(world.xyz, facing);
        if (special > 0.5) on = on.yx;
    }
    return grain_at(on / 64.0).g - 0.5;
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
// Lacquer is a dark mirror. In it one sees the windows of the wall behind it (kSunlight has their numbers), upside down, and drawn out towards the
// eye, because no table is quite even. Those in a wall at the side are too high up for that.
vec3 windows_in_lacquer(vec3 back) {
    float all = 0.0;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 middle = PaneAt[i].xy - SunFall.xy * PaneAt[i].z;
        float far = (middle.y - world.y) / min(back.y, -0.05);
        vec2 place = vec2(world.x + back.x * far - middle.x, (world.z + back.z * 0.62 * far - PaneAt[i].z) / PaneAt[i].w);
        vec2 over = abs(place) - Pane.yz;
        if (abs(PaneTurn[i].w) > 0.001 && far > 0.0 && max(over.x, over.y) < 1.0) all += passes(place, 0.30 + 0.015 * far);
    }
    // The sky in the glass has more colour than what falls from there onto a floor.
    vec3 sky = Sun / max(max(Sun.r, max(Sun.g, Sun.b)), 0.001);
    return sky * sky * all;
}
void main() {
    if (form.z > 5.5) {
        gl_FragColor = form.z > 7.5 ? soft_light(world.w * shown_there(world.xy, vec3(0.0, 0.0, 1.0))) : form.z > 6.5 ? running_water() : vec4(0.0, 0.0, 0.0, soft_shade() * world.w);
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
    // A shape of one colour shows one pixel everywhere. Its grain belongs to its place in the room, on all of its sides.
    bool plain = form.z > 3.5, tiled = form.z > 4.5 || (form.z > 2.5 && !plain);
    vec2 from = read_skin(at);
    vec4 pixel = texture2D(gm_BaseTexture, (plain ? at : from) * Canvas.xy);
    if (pixel.a < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 colour = pixel.rgb * ((plain ? 1.0 : skin.a * 2.0) / pixel.a);
    float sunk = plain ? 0.0 : depth_there();
    float up = world.z * 1.1 - world.y * 0.8;
    vec2 on = !plain ? vec2(at.x, -at.y) : abs(special - 1.0) < 0.5 ? vec2(-up, -world.x - world.y * 0.1) : vec2(world.x + world.y * 0.6, up);
    vec4 fine = vec4(0.0);
    float grain = 0.0;
    vec2 slope = slope_there * matter.w;
    if (plain && special < 1.5 && max(weave.x - 0.2, weave.z - 0.45) > 0.0) {
        // Stone looks as if the mason of the walls had made it, and as smooth as they are where that is asked for (paint_box.h).
        vec4 worked = worked_stone(on) * (abs(fract(at.y) - 0.25) < 0.1 ? 0.4 : 1.0);
        colour *= 1.0 + 1.1 * worked.z;
        slope = vec2(worked.x, -worked.y) * (0.6 * matter.w);
    } else if (plain && weave.y > 0.0) {
        grain = weave.y * wood_there() * (fibres.z > 0.5 ? 2.2 : 1.35);
        slope = vec2(-grain * matter.w);
    } else {
        // It is as uneven as that is light and dark. A skin has a structure of its own.
        fine = grain_at(on / 64.0) - 0.5;
        grain = dot(fine, weave) * (plain ? 1.0 : 0.35);
        if (tiled && special > 0.5) grain = 0.14 * fine.y;
        if (plain) slope = vec2(-grain * matter.w);
    }
    float gloss = matter.x, sharpness = matter.y, sheen = 0.0;
    // Crystals glow a little, each of their sides as much as light goes through it.
    float fire = matter.z < -1.5 ? 1.0 : max(special * step(form.z, 0.5) * burns(colour), -1.6 * matter.z * step(-0.5, matter.z) * world.w);
    face = normalize(facing);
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
        if (Night.z > 0.0) gloss += Night.z * leafy * (1.6 * exp(dot(drop * drop, vec2(-26.0, -22.0))) - 0.16) * leaf.b;
        sunk *= 1.0 - leafy;
        sheen = narrow(dot(reflect(normalize(world.xyz - EyeAt), face), KeyFrom), 5.0) * leafy * leaf.b;
    } else {
        normal = tilted(face, slope);
    }
    colour = mix(toned(colour, family.xyz), colour, fire);
    if (own > 0.5) {
        vec3 seen = mix(shown_high(world.xyz, normal), vec3(1.0), fire);
        colour *= seen;
        gloss *= max(seen.r, max(seen.g, seen.b));
    } else if (own < 0.0) {
        colour *= beside(-own, world.xy, normal);
    }
    vec4 dark = dark_there();
    float high = max(world.z - Floor, 0.0);
    vec2 reach = still_at(world.xy + facing.xy * 1.2, high);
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
    float open = world.w * under * mix(1.0, reach.y, 0.55 + 0.45 * clamp(normal.z, 0.0, 1.0)) * (1.0 - 0.45 * dark.r), key = mix(open, 1.0, 0.5) * moonlight(world.xy);
    if (Night.z > 0.0) soak(Night.z * open * (0.45 + 0.55 * max(face.z, 0.0)) * (1.0 - 0.70 * leafy), colour, gloss, sharpness);
    // Of its own shadow it asks before each of its sides, further out than an edge that lies over that, and it does not get up to its top.
    find_kept(OnFloor.xy + (world.xy + facing.xy * 4.0) * OnFloor.zw, high + 1.5);
    sunny = on_warm(sun_at(world.xyz, sharp_on(face)), colour) * ((1.0 - 0.92 * (1.0 - reach.x * (1.0 - dark.a) * (1.0 - Shaded.x))) * mix(open, 1.0, 0.6));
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
    light_up(world.xyz, normal, open * (1.0 - 0.22 * sunk), key, dark.gb, sharpness, 0.35);
    dull *= 1.0 - 0.55 * dark.r;
    vec3 more = Least + ScreenHue * (screen * 3.0);
    // What is spared of bright light has nothing to do with its grain, or that would be gone in the sun.
    float spared = spare(dull + more, family.w);
    dull = dull * (1.0 + grain * 1.5) + more;
    dull = mix(dull * spared, vec3(1.75), fire);
    shine *= spared;
    if (sharpness > 0.95 && Pane.w > 0.0) shine += windows_in_lacquer(reflect(normalize(world.xyz - EyeAt), normal)) * 1.1;
    vec3 lit = finished(warmed(colour, family * (1.0 - fire), dull), normal, gloss * (1.0 - sunk) * (1.0 + grain * 2.0) * (1.0 - fire), max(matter.z, 0.0));
    lit += ScreenHue * (screen * 0.30 * (1.0 - fire)) + hot;
    lit = mix(with_glints(lit, colour, gloss * (1.0 - sunk) * (1.0 - fire), max(matter.z, 0.0)), brighter(max(lit, colour * (shining(special) * Present)), 1.45, 1.0 - step(3.5, special)), fire) + Key * (sheen * 0.20);
    gl_FragColor = shown(lit * (1.0 - Shaded.y), pixel.a) * (1.0 - Gone);
}
)";

constexpr const char* kBodyPlain = R"(
varying vec3 light;
varying vec3 gleam;
varying float lighter;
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
        gl_FragColor = form.z > 7.5 ? soft_light(light) : vec4(0.0, 0.0, 0.0, soft_shade() * light.b);
        return;
    }
    if (is_steel(family)) {
        vec4 pixel = its_steel();
        gl_FragColor = shown(steel(pixel.rgb, normalize(facing), light, world.w), pixel.a);
        return;
    }
    // A shape of one colour shows one pixel everywhere.
    bool plain = form.z > 3.5, leaves = form.z > 0.5 && form.z < 2.5, tiled = form.z > 4.5 || (form.z > 2.5 && !plain);
    vec2 from = read_skin(at);
    vec4 pixel = texture2D(gm_BaseTexture, (plain ? at : from) * Canvas.xy);
    float tone = plain ? 1.0 : skin_tone;
    vec3 colour = pixel.rgb * (tone * lighter / max(pixel.a, 0.004));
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
    if (Pane.w > 0.0) lit += 0.6 * on_warm(sun_of(texture2D(Shadow, OnFloor.xy + (world.xy + SunFall.xy * (world.z - Floor)) * OnFloor.zw)), colour) * max(dot(facing, SunWay) / SunWay.z, 0.0);
#ifdef SMALL
    // The light of a torch comes through it.
    float veil = Veil.a * (1.0 - min(2.4 * max(lit.r - lit.b, 0.0), 0.85));
#endif
    float spared = spare(lit, family.w);
    lit *= spared;
    lit = shoulder(warmed(toned(colour, family.xyz), family, lit) * lit);
    lit += (1.0 - 0.5 * lit) * gleam * (spared * tone * (1.0 - 0.9 * SunFall.w * dark.a));
    gl_FragColor = shown(mix(lit, brighter(colour * (shining(special) * Present), 1.45, 1.0 - step(3.5, special)), fire), pixel.a);
#ifdef SMALL
    gl_FragColor.rgb = gl_FragColor.rgb * (1.0 - veil) + Veil.rgb * (veil * gl_FragColor.a);
#endif
}
)";

// What rises over the walls (upper_storey.h). Every stone of it has one colour, and all its light is in its corners: nobody throws a shadow as high up as that, and no
// window shines there. So it reads its colour and nothing else, as much of the picture as it fills.
constexpr const char* kStoreyPlain = R"(
varying vec3 light;
varying vec3 gleam;
varying float lighter;
varying vec4 family;
uniform float Gone;     // how much of it has dissolved (RoomModels::Passing)
#ifdef SMALL
uniform vec4 Veil;
#endif
void main() {
    if (form.z > 5.5) {
        gl_FragColor = (form.z > 7.5 ? soft_light(light) : vec4(0.0, 0.0, 0.0, soft_shade() * light.b)) * (1.0 - Gone);
        return;
    }
    vec4 pixel = texture2D(gm_BaseTexture, at * Canvas.xy);
    float spared = 1.0 / max(1.0 + 0.85 * family.w * max(dot(light, vec3(0.30, 0.59, 0.11)) - 1.0, 0.0), 0.7);
    vec3 lit = light * spared;
    lit = shoulder(warmed(toned(pixel.rgb * (lighter / max(pixel.a, 0.004)), family.xyz), family, lit) * lit);
    gl_FragColor = shown(lit + (1.0 - 0.5 * lit) * gleam * spared, pixel.a);
#ifdef SMALL
    float veil = Veil.a * (1.0 - min(2.4 * max(light.r - light.b, 0.0), 0.85));
    gl_FragColor.rgb = gl_FragColor.rgb * (1.0 - veil) + Veil.rgb * (veil * gl_FragColor.a);
#endif
    gl_FragColor *= 1.0 - Gone;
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
