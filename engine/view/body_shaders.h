// The shaders of scenery: boxes, cards that face the camera and crowns of leaves. solids.h says what their corners carry.
#pragma once

namespace beyond {

// The game's pictures are dark where it is dark. What this view paints itself is as dark as they are beside it (Lighting::shown_at). That needs
// kLight.
constexpr const char* kGameLight = R"(
uniform vec4 Patches[12];   // of the light in dark rooms: the middle, 1 / its reach, and how bright it is there. The first that is not bright is the end
float room_is_lit() { return clamp((Strength.z - 0.08) / 0.92, 0.0, 1.0); }
// How much the game shows of a place. No shades are drawn on what has only a colour, and between lamps on all sides it would have none. So a side
// that looks to where that light comes from gets more of it than a floor, and one that turns away less.
float shown_there(vec2 place, vec3 normal) {
    float open = room_is_lit(), lit = 0.0;
    if (open > 0.99) return 1.0;
    vec2 from = vec2(0.0);
    for (int i = 0; i < 12; i++) {
        if (Patches[i].w <= 0.0) break;
        vec2 way = Patches[i].xy - place;
        float far = length(way), left = max(1.0 - far * Patches[i].z, 0.0), much = Patches[i].w * left * left * sqrt(left);
        lit += much;
        from += way * (much / max(far, 8.0));
    }
    float turned = 0.45 + 0.55 * normal.z + 0.75 * dot(normal.xy, from) / max(lit, 0.001);
    return mix(min(lit, 1.0) * max(turned, 0.2), 1.0, open);
}
)";

constexpr const char* kBodyCorner = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Flat;      // the part of the room that the flat pictures show begins here, and there on their canvas, in its pixels
uniform vec2 Wind;      // time and strength
uniform vec3 Stands;    // where a thing stands whose corners start at 0. 0 for scenery
varying vec2 at;        // its picture on the canvas, in pixels
float flags = 0.0, kind = 0.0, card = 0.0, rise = 0.0, blow = 0.0, plain = 0.0, lies = 0.0;
float painted = 0.0;    // 1: its colour is one of this view (Props::kOnCanvas), and not from the game's pictures
vec3 foot = vec3(0.0);  // where that corner is without wind
// Its place in the room, moved by the wind. That of a card is the one of its foot, and `rise` its height above that.
vec3 place() {
    flags = floor(in_Colour.a * 255.0 + 0.5);
    kind = mod(flags, 32.0);
    card = mod(floor(flags / 32.0), 2.0);
    rise = floor(in_Colour.b * 255.0 + 0.5) * card;
    blow = 0.0;
    foot = in_Position + Stands;
    vec3 stands = foot;
    lies = mod(floor(flags / 64.0), 2.0);
    if (lies * card > 0.5) {
        float high = rise / 32.0, beat = sin(Wind.x * 0.085 + foot.x * 0.12 + rise * 0.07);
        blow = gust(foot.xy, Wind.x) * Wind.y;
        stands.x -= min(high * high, 2.4) * (Wind.y * 0.5 + 2.2 * blow + 0.8 * beat * (0.3 * Wind.y + blow));
    }
    lies *= 1.0 - card;
    vec2 drawn = in_TextureCoord;
    // It has the colour of one pixel (Modeller::kPlain).
    plain = step(32768.0, drawn.y);
    drawn.y -= plain * 65536.0;
    painted = step(98304.0, drawn.x);
    if (painted > 0.5) {
        at = drawn - vec2(131072.0, 0.0);
    } else {
        // The picture of what lies over the player is the next on the canvas.
        if (drawn.x > 32768.0) drawn.x += 352.0 - 65536.0;
        at = drawn - Flat.xy + Flat.zw;
    }
    return stands;
}
)";

constexpr const char* kBodyVertex = R"(
uniform vec3 Lean;      // what a pixel of height adds to the place of what stands like a card
uniform float Least;    // light that is there even in the dark
uniform vec2 Shaded;    // how much of the main light walls keep from a thing, and how dark the way is that it stands in
uniform float Own;      // how much a thing keeps its own colours in every area
varying vec4 form;      // place on a ball; 1 leaves on a ball, 2 other leaves, 3 tiles of a roof; how much the wind blows.
                        // 4 for what has only one colour, 5 for tiles in one colour, 6 for a shade, 7 for water that runs down a wall, a quarter for what lies on
                        // a floor
varying float special;  // its flames shine, or it is a large crown, or has shingles or an upright grain. 2: old stone with moss on it
varying vec4 world;     // and light from above
varying vec3 facing;
#ifdef FULL
uniform vec4 Surfaces[54];
varying vec4 matter;
varying vec4 weave;
varying float own;      // `painted`
#else
varying vec3 light;
#endif
void main() {
    vec3 stands = place();
    gl_Position = gm_Matrices[4] * vec4(stands + Lean * rise, 1.0);
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    float up = sqrt(max(1.0 - dot(aside, aside), 0.0)), open = card > 0.5 ? 0.76 + 0.24 * smoothstep(0.0, 12.0, rise) : in_Colour.b;
    // A card leans back towards the eye.
    vec3 normal = card > 0.5 ? vec3(aside.x, 0.829 * aside.y + 0.559 * up, 0.829 * up - 0.559 * aside.y) : vec3(aside, up);
    foot.z += rise;
    form = vec4(aside, kind == 12.0 ? 2.0 - card : kind == 13.0 ? 3.0 + 2.0 * plain : kind == 26.0 ? 6.0 : kind == 4.0 && flags > 127.5 ? 7.0 : 0.25 * lies, blow);
    special = step(128.0, flags) * (plain > 0.5 && kind < 0.5 ? 2.0 : 1.0);
    world = vec4(foot, open * (1.0 - 0.25 * Shaded.x));
    facing = normal;
    find_family(kind);
    family.x *= 1.0 - Own;
#ifdef FULL
    if (plain > 0.5 && form.z < 4.5) form.z = 4.0 + 0.25 * lies;
    int first = int(kind + 0.5) * 2;
    matter = Surfaces[first];
    weave = Surfaces[first + 1];
    own = painted;
#else
    light = limited(dull_light(foot, normal, world.w, mix(open, 1.0, 0.5) * (1.0 - 0.75 * Shaded.x) * moonlight(foot.xy), 0.35) + Least) * (1.0 - Shaded.y);
    if (kind == 24.0) light = vec3(1.6);  // what burns or glows
    if (painted > 0.5) light *= shown_there(foot.xy, normal);
    if (form.z > 5.5) light = in_Colour.bbb;
#endif
}
)";

// The shade where something touches the floor.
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
// The rows of a roof lie one below the other, and in each row the tiles lie half a tile further than in the one above. Their lower ends are
// round, or ragged if they are shingles, and below them begins the next row. house_roofs.cpp has the first row and the ridges.
void lay_tiles(inout vec3 colour) {
    // Every slope runs along one side of its house. It may hang through a little, but its rows are straight.
    vec2 down = abs(face.x) > abs(face.y) ? vec2(sign(face.x), 0.0) : vec2(0.0, sign(face.y)), along_row = vec2(-down.y, down.x);
    float much = smoothstep(0.10, 0.25, length(face.xy)), way = dot(world.xy, along_row) / mix(5.2, 3.3, special);
    float row = 64.0 - world.z / 2.2, number = floor(row), part = row - number;
    float along = way + 0.5 * mod(number + 1.0, 2.0), side = fract(along) - 0.5, own = random(vec2(floor(along), number));
    float till = 1.0 - mix(1.2 * side * side, 0.26 * own, special);
    if (part > till) {
        number += 1.0;
        part -= 1.0;
        along = way + 0.5 * mod(number + 1.0, 2.0);
        side = fract(along) - 0.5;
        own = random(vec2(floor(along), number));
        till = 1.0;
    }
    // How far this is below the end of the one above it
    float beside = 0.5 - abs(side), below = part + mix(1.2 * beside * beside, 0.12, special);
    face = normalize(face + (vec3(along_row * side * mix(1.0, 0.12, special), 0.0) + vec3(down * (part - 0.5) * 0.45, 0.0) + (own - 0.5) * 0.16) * much);
    under = mix(1.0, (1.0 - 0.46 * (1.0 - smoothstep(0.02, 0.34, below))) * (1.0 - 0.24 * smoothstep(0.38, 0.5, abs(side))) * 1.08, much);
    // Each was burnt in its own way, some are newer than others, their ends are worn, and where the rain runs down they are dark.
    float grey = dot(colour, vec3(0.3, 0.5, 0.2)), wet = 0.5 + 0.5 * sin(way * 0.9 + 1.7 * sin(way * 0.31));
    colour = mix(colour, vec3(grey), mix(0.32 * step(0.90, own), 0.30 + 0.35 * own, special));
    colour *= mix(1.0, (0.74 + 0.46 * own) * (1.0 - 0.20 * wet) * (1.0 + 0.24 * smoothstep(till - 0.26, till - 0.06, part)), much);
    // Moss likes the lowest rows. It begins in the gaps between them, and grows over whole tiles where it is damp.
    float high = mod(world.z - 4.4, 22.0), damp = sin(world.x * 0.11 + 1.7 * sin(world.y * 0.19)) * sin(world.y * 0.13 + 1.3 * sin(world.x * 0.07));
    float gap = max(smoothstep(0.55, 0.0, below), 0.8 * smoothstep(0.30, 0.50, abs(side)));
    float moss = smoothstep(0.40, 1.15, damp + 0.30 * own + 0.85 * gap - 0.06 * high) * much;
    colour = mix(colour, vec3(0.25, 0.32, 0.15) * (0.80 + 0.45 * own), moss * 0.80);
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

// What lies on a floor is dark where that is.
constexpr const char* kOnItsFloor = R"(
uniform sampler2D Shadow;
uniform vec4 OnFloor;   // a place in the room times the last two plus the first two is its place on that canvas
vec4 dark_there() { return abs(fract(form.z) - 0.25) < 0.1 ? texture2D(Shadow, OnFloor.xy + world.xy * OnFloor.zw) : vec4(0.0); }
)";

constexpr const char* kBodyFull = R"(
varying vec4 matter;
varying vec4 weave;
varying float own;
varying vec3 family;
uniform float Least;
uniform vec2 Shaded;
uniform float Rain;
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
// Old stone has moss where the rain stays, thick on what lies level, and pale spots of lichen everywhere else. In dark caves nothing grows.
void grow_moss(inout vec3 colour, vec4 fine) {
    float damp = sin(world.x * 0.23 + 1.7 * sin(world.y * 0.17 + world.z * 0.13)) * sin(world.y * 0.29 - world.z * 0.21 + 1.3 * sin(world.x * 0.15));
    float moss = smoothstep(0.10, 0.50, 0.55 * damp + 0.40 * face.z - 0.16 + 1.1 * fine.x + 0.5 * fine.y);
    float lichen = smoothstep(0.16, 0.26, fine.w * 0.8 - 0.3 * damp) * (1.0 - moss);
    float lit = room_is_lit();
    colour = mix(colour, vec3(0.62, 0.62, 0.47), lichen * 0.45 * lit);
    colour = mix(colour, vec3(0.25, 0.33, 0.15) * (1.0 + 1.3 * fine.z), moss * 0.88 * lit);
}
void main() {
    if (form.z > 5.5) {
        gl_FragColor = form.z > 6.5 ? running_water() : vec4(0.0, 0.0, 0.0, soft_shade() * world.w);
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
    vec2 on = !plain ? at : abs(special - 1.0) < 0.5 ? vec2(up, world.x + world.y * 0.1) : vec2(world.x + world.y * 0.6, up);
    vec4 fine = grain_at(on / 64.0) - 0.5;
    vec2 slope = (plain ? fine.xz * 0.5 : slope_there) * matter.w;
    float grain = dot(fine, weave), gloss = matter.x, sharpness = matter.y, sheen = 0.0;
    float fire = matter.z < -1.5 ? 1.0 : special * step(form.z, 0.5) * burns(colour);
    face = normalize(facing);
    if (tiled) lay_tiles(colour);
    if (special > 1.5) grow_moss(colour, fine);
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
    colour = mix(toned(colour, family), colour, fire);
    if (own > 0.5) {
        float seen = shown_there(world.xy, normal);
        colour *= seen;
        gloss *= seen;
    }
    vec4 dark = dark_there();
    float open = world.w * under * (1.0 - 0.45 * dark.r), key = mix(open, 1.0, 0.5) * (1.0 - 0.75 * Shaded.x) * (1.0 - 0.94 * dark.a) * moonlight(world.xy);
    if (Night.z > 0.0) soak(Night.z * open * (0.45 + 0.55 * max(face.z, 0.0)) * (1.0 - 0.70 * leafy), colour, gloss, sharpness);
    light_up(world.xyz, normal, open * (1.0 - 0.30 * dark.a) * (1.0 - 0.22 * sunk), key, dark.gb, sharpness, 0.35);
    dull = dull * (1.0 + grain * 1.5) * (1.0 - 0.55 * dark.r) + Least;
    dull = mix(dull, vec3(1.75), fire);
    vec3 lit = finished(colour, normal, gloss * (1.0 - sunk) * (1.0 + grain * 2.0) * (1.0 - fire), max(matter.z, 0.0));
    lit = mix(lit, max(lit, colour * 1.18), fire) + Key * (sheen * 0.20);
    gl_FragColor = shown(lit * (1.0 - Shaded.y), pixel.a);
}
)";

constexpr const char* kBodyPlain = R"(
varying vec3 light;
varying vec3 family;
uniform vec3 KeyFrom;
void main() {
    if (form.z > 5.5) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, soft_shade() * light.b);
        return;
    }
    // A shape of one colour shows one pixel everywhere.
    bool plain = form.z > 3.5;
    vec2 from = read_skin(at);
    vec4 pixel = texture2D(gm_BaseTexture, (plain ? at : from) * Canvas.xy);
    vec3 colour = pixel.rgb * ((plain ? 1.0 : skin_tone) / max(pixel.a, 0.004));
    float fire = special * step(form.z, 0.5) * smoothstep(0.30, 0.55, colour.r - colour.b) * smoothstep(0.80, 0.95, colour.r);
    vec3 lit = light;
    if (form.z > 0.5) {
        face = normal = normalize(facing);
        float before = max(dot(face, KeyFrom), 0.25);
        if (form.z < 2.5) {
            hang_leaves(colour);
        } else {
            lay_tiles(colour);
            normal = face;
        }
        // Half of the light there comes from one side.
        lit *= 0.5 * under + 0.5 * max(dot(normal, KeyFrom), 0.0) / before;
    }
    vec4 dark = dark_there();
    lit *= (1.0 - 0.62 * dark.r) * (1.0 - 0.40 * dark.a);
    gl_FragColor = shown(mix(shoulder(toned(colour, family) * lit), colour * 1.18, fire), pixel.a);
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
uniform vec4 Canvas;    // 1 / the size of that with the flat pictures
float there(vec2 aside) { return texture2D(gm_BaseTexture, (at + aside) * Canvas.xy).a; }
void main() {
    // Only what is on the two pictures of scenery, among the stones below them, or painted in one colour. No light comes through where two
    // parts of a body meet.
    vec2 on = at - Flat.zw, inside = step(vec2(0.0), on) * step(on, vec2(704.0, 304.0));
    float much = there(vec2(0.6, 0.6)) + there(vec2(-0.6, 0.6)) + there(vec2(0.6, -0.6)) + there(vec2(-0.6, -0.6));
    gl_FragColor = dark * (min(much * 0.5, 1.0) * max(inside.x * inside.y, step(608.0, at.y) * (step(at.y, 752.0) + step(872.0, at.y))));
}
)";

// Upside down below its feet, for floors that mirror.
constexpr const char* kBodyMirroredVertex = R"(
uniform vec3 Lean;
uniform float Floor;
uniform vec2 Shaded;
varying float seen;     // how much of it the game's light shows
void main() {
    vec3 stands = place();
    if (card > 0.5) stands -= Lean * rise;
    else stands.z = Floor * 2.0 - stands.z;
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
    seen = (painted > 0.5 ? shown_there(foot.xy, vec3(0.0, 0.0, 1.0)) : 1.0) * (1.0 - Shaded.y);
}
)";
constexpr const char* kBodyMirroredFragment = R"(
varying vec2 at;
varying float seen;
uniform sampler2D gm_BaseTexture;
uniform vec4 Canvas;
void main() { gl_FragColor = texture2D(gm_BaseTexture, at * Canvas.xy) * vec4(vec3(seen), 1.0); }
)";

}  // namespace beyond
