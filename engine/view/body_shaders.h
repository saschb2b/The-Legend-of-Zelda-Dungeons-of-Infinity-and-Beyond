// The shaders of scenery: boxes, cards that face the camera and crowns of leaves. solids.h says what their corners carry.
#pragma once

namespace beyond {

constexpr const char* kBodyCorner = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Flat;      // the part of the room that the flat pictures show begins here, and there on their canvas, in its pixels
uniform vec2 Wind;      // time and strength
uniform vec3 Stands;    // where a thing stands whose corners start at 0. 0 for scenery
varying vec2 at;        // its picture on the canvas, in pixels
float flags, kind, card, rise, blow;
vec3 foot;              // where that corner is without wind
// Its place in the room, moved by the wind. That of a card is the one of its foot, and `rise` its height above that.
vec3 place() {
    flags = floor(in_Colour.a * 255.0 + 0.5);
    kind = mod(flags, 32.0);
    card = mod(floor(flags / 32.0), 2.0);
    rise = floor(in_Colour.b * 255.0 + 0.5) * card;
    blow = 0.0;
    foot = in_Position + Stands;
    vec3 stands = foot;
    if (mod(floor(flags / 64.0), 2.0) > 0.5) {
        float high = rise / 32.0, beat = sin(Wind.x * 0.085 + foot.x * 0.12 + rise * 0.07);
        blow = gust(foot.xy, Wind.x) * Wind.y;
        stands.x -= min(high * high, 2.4) * (Wind.y * 0.5 + 2.2 * blow + 0.8 * beat * (0.3 * Wind.y + blow));
    }
    vec2 drawn = in_TextureCoord;
    if (drawn.x > 98304.0) {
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
varying vec4 form;      // place on a ball; 1 leaves on a ball, 2 other leaves, 3 tiles of a roof; how much the wind blows.
                        // 6 for a shade, 7 for water that runs down a wall
varying float special;  // its flames shine, or it is a large crown
varying vec4 world;     // and light from above
varying vec3 facing;
#ifdef FULL
uniform vec4 Surfaces[54];
varying vec4 matter;
varying vec4 weave;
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
    form = vec4(aside, kind == 12.0 ? 2.0 - card : kind == 13.0 ? 3.0 : kind == 26.0 ? 6.0 : kind == 4.0 && flags > 127.5 ? 7.0 : 0.0, blow);
    special = step(128.0, flags);
    world = vec4(foot, open * (1.0 - 0.25 * Shaded.x));
    facing = normal;
#ifdef FULL
    int first = int(kind + 0.5) * 2;
    matter = Surfaces[first];
    weave = Surfaces[first + 1];
#else
    light = limited(dull_light(foot, normal, world.w, mix(open, 1.0, 0.5) * (1.0 - 0.75 * Shaded.x) * moonlight(foot.xy), 0.35) + Least) * (1.0 - Shaded.y);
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
vec3 face, normal;  // the ways that the whole surface and this pixel of it face
vec4 leaf;
float under = 1.0;  // the light that is left below what hangs over it
float leafy = 0.0;  // whether this is a leaf. There is wood between them, too
float random(vec2 cell) { return fract(sin(dot(mod(cell, 64.0), vec2(12.9898, 78.233))) * 437.5453); }
void lay_tiles() {
    // Rows down the slope of the roof
    vec2 down = normalize(face.xy + vec2(0.0, 0.001)), along_row = vec2(-down.y, down.x);
    float row = -world.z / max(length(face.xy), 0.2) / 4.6 + 50.0, number = floor(row), part = fract(row);
    float along = dot(world.xy, along_row) / 5.4 + 0.5 * mod(number, 2.0), side = fract(along) - 0.5, much = smoothstep(0.10, 0.25, length(face.xy));
    vec3 tile = vec3(along_row * side * 1.05, 0.0) + vec3(down * (part - 0.55), 0.0) * 0.75 + (random(vec2(floor(along), number)) - 0.5) * 0.14;
    face = normalize(face + tile * much);
    under = mix(1.0, (1.0 - 0.34 * (1.0 - smoothstep(0.0, 0.22, part))) * (1.0 - 0.20 * smoothstep(0.38, 0.5, abs(side))) * 1.12, much);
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

constexpr const char* kBodyFull = R"(
varying vec4 matter;
varying vec4 weave;
uniform sampler2D Structure;  // the slopes in the flat pictures, and how far from the edge of its drawing a pixel is (structure.h)
uniform float Least;
uniform vec2 Shaded;
uniform float Rain;
// A thread of water: a film, and drops that hurry down in it, each with a tail. `at` says how far from its middle this is, and how long the
// way was up to here.
vec4 running_water() {
    vec2 since = fract(Time * vec2(0.0151, 0.0087) - at.y / vec2(24.0, 41.0) + vec2(0.0, 0.4)), tail = 1.0 - since;
    float drops = tail.x * tail.x * tail.x * tail.x + 0.8 * tail.y * tail.y * tail.y, across = 1.0 - at.x * at.x;
    normal = normalize(facing + vec3(at.x * 0.7, 0.0, 0.30 + 0.25 * drops));
    light_up(world.xyz, normal, world.w, 0.7, vec2(0.0), 0.72, 0.35);
    return shown(finished(vec3(0.30, 0.36, 0.42) * (0.7 + drops), normal, 0.9, 0.0), across * min(0.32 + 0.75 * drops, 0.95) * Rain);
}
void main() {
    if (form.z > 5.5) {
        gl_FragColor = form.z > 6.5 ? running_water() : vec4(0.0, 0.0, 0.0, soft_shade() * world.w);
        return;
    }
    vec4 pixel = texture2D(gm_BaseTexture, sharp(at) * Canvas.xy);
    if (pixel.a < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 colour = pixel.rgb / pixel.a;
    vec4 structure = texture2D(Structure, at * Canvas.xy);
    vec2 slope = (structure.rg * 2.0 - 1.0) * matter.w;
    float grain = dot(grain_at(at / 64.0) - 0.5, weave), gloss = matter.x, sharpness = matter.y, sheen = 0.0;
    face = normalize(facing);
    if (form.z > 2.5) lay_tiles();
    if (form.z > 0.5 && form.z < 2.5) {
        hang_leaves(colour);
        gloss *= leafy * leaf.b;
        // Of a wet leaf only the drop on it shines.
        vec2 drop = leaf.rg - vec2(0.44, 0.62);
        if (Night.z > 0.0) gloss += Night.z * leafy * (1.6 * exp(dot(drop * drop, vec2(-26.0, -22.0))) - 0.16) * leaf.b;
        structure.b *= 1.0 - leafy;
        sheen = narrow(dot(reflect(normalize(world.xyz - EyeAt), face), KeyFrom), 5.0) * leafy * leaf.b;
    } else {
        normal = tilted(face, slope);
    }
    float open = world.w * under, key = mix(open, 1.0, 0.5) * (1.0 - 0.75 * Shaded.x) * moonlight(world.xy);
    if (Night.z > 0.0) soak(Night.z * open * (0.45 + 0.55 * max(face.z, 0.0)) * (1.0 - 0.70 * leafy), colour, gloss, sharpness);
    light_up(world.xyz, normal, open * (1.0 - 0.22 * structure.b), key, vec2(0.0), sharpness, 0.35);
    dull = dull * (1.0 + grain * 1.5) + Least;
    float fire = matter.z < -1.5 ? 1.0 : special * step(form.z, 0.5) * burns(colour);
    dull = mix(dull, vec3(1.75), fire);
    vec3 lit = finished(colour, normal, gloss * (1.0 - structure.b) * (1.0 + grain * 2.0) * (1.0 - fire), max(matter.z, 0.0));
    lit = mix(lit, max(lit, colour * 1.18), fire) + Key * (sheen * 0.20);
    // Light from behind catches the edges.
    lit += Key * colour * (0.16 * (1.0 - fire) * (1.0 - structure.a) * max(-normal.y * 0.6 - normal.x * 0.6 + 0.1, 0.0));
    gl_FragColor = shown(lit * (1.0 - Shaded.y), pixel.a);
}
)";

constexpr const char* kBodyPlain = R"(
varying vec3 light;
uniform vec3 KeyFrom;
void main() {
    if (form.z > 5.5) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, soft_shade() * light.b);
        return;
    }
    vec4 pixel = texture2D(gm_BaseTexture, sharp(at) * Canvas.xy);
    vec3 colour = pixel.rgb / max(pixel.a, 0.004);
    float fire = special * step(form.z, 0.5) * smoothstep(0.30, 0.55, colour.r - colour.b) * smoothstep(0.80, 0.95, colour.r);
    vec3 lit = light;
    if (form.z > 0.5) {
        face = normal = normalize(facing);
        float before = max(dot(face, KeyFrom), 0.25);
        if (form.z < 2.5) {
            hang_leaves(colour);
        } else {
            lay_tiles();
            normal = face;
        }
        // Half of the light there comes from one side.
        lit *= 0.5 * under + 0.5 * max(dot(normal, KeyFrom), 0.0) / before;
    }
    gl_FragColor = shown(mix(shoulder(colour * lit), colour * 1.18, fire), pixel.a);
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
    dark = Shade;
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
    // Only what is on the two pictures of scenery, or among the stones below them. No light comes through where two parts of a body meet.
    vec2 on = at - Flat.zw, inside = step(vec2(0.0), on) * step(on, vec2(704.0, 304.0));
    float much = there(vec2(0.6, 0.6)) + there(vec2(-0.6, 0.6)) + there(vec2(0.6, -0.6)) + there(vec2(-0.6, -0.6));
    gl_FragColor = dark * (min(much * 0.5, 1.0) * max(inside.x * inside.y, step(608.0, at.y) * step(at.y, 752.0)));
}
)";

// Upside down below its feet, for floors that mirror.
constexpr const char* kBodyMirroredVertex = R"(
uniform vec3 Lean;
uniform float Floor;
void main() {
    vec3 stands = place();
    if (card > 0.5) stands -= Lean * rise;
    else stands.z = Floor * 2.0 - stands.z;
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
}
)";
constexpr const char* kBodyMirroredFragment = R"(
varying vec2 at;
uniform sampler2D gm_BaseTexture;
uniform vec4 Canvas;
void main() { gl_FragColor = texture2D(gm_BaseTexture, at * Canvas.xy); }
)";

}  // namespace beyond
