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
uniform vec2 Roof;      // where the stones of this room's walls begin on the canvas. Below 0: it is under the open sky, on rock below -1, and the turf there grows, 0, is still, 1, or lies under snow, 2
varying vec3 world;
varying vec3 face;      // the way it faces
varying vec4 drawn;     // where in the room its picture is, 1 if it shows the stones of walls. The last: 1 if it goes down into a pit, and 2
                        // more if it is a stone of a wall, which has only the colour of that pixel (wall_courses.h)
varying vec4 at;        // its picture on the canvas in pixels, and its own place on that of both floors
varying vec2 shade;     // how much light from above there is, and how much of all light
float number = 0.0;     // of what it is made of
void read_corner() {
    float kind = floor((in_TextureCoord.x + 16384.0) / 32768.0);
    number = floor((in_TextureCoord.y + 1024.0) / 8192.0);
    drawn = vec4(in_TextureCoord - vec2(kind * 32768.0, number * 8192.0), mod(kind, 2.0), floor(kind * 0.5));
    world = in_Position;
    vec2 aside = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    face = vec3(aside, sqrt(max(1.0 - dot(aside, aside), 0.0)));
    at = vec4(drawn.xy + (drawn.z > 0.5 ? Roof : Flat.zw - Flat.xy), OnFloor.xy + in_Position.xy * OnFloor.zw);
    shade = in_Colour.ba;
}
)";
// The ledge of a wall that goes on over its top has the light of the one before it. By this number one knows its colour (WallStones::kOfLedges).
constexpr const char* kLedgeOnTop = "bool is_ledge() { return drawn.z > 0.5 && drawn.w > 1.5 && floor(drawn.x) == 7.0; }\n";
// The top of a wall. All light comes in below it, so it is darker than anything beside the floor, but for its edge. South of a lower floor it
// lies deep. There its one colour tells it from the stones of a pit. Those around that floor are as high as the upper one, and have its light.
constexpr const char* kTop = R"(
// Its pale edge catches more light, so that a line runs around the whole room (WallCourses::kOnEdge).
bool is_edge() { return abs(shade.y - 0.46) < 0.05; }
// Nor is the timber on a wall of a house as dark as other tops (wall_beams.h). One knows it by its picture, which lies in the place of the ledges.
bool is_beam() { return drawn.z > 0.5 && drawn.w < 0.5 && drawn.y > 127.5; }
// (A whole number of a corner gets to a pixel as a hair less on some chips, so nobody asks for one but halfway to the next.)
bool is_top() { return drawn.z > 0.5 && mod(drawn.w + 0.5, 2.0) < 1.0 && (world.z > 2.0 || (drawn.w > 1.5 && world.z < -2.0)) && !is_edge() && !is_ledge() && !is_beam(); }
float left_there(float open) { return is_ledge() ? 0.75 : is_edge() ? 2.0 * open : 0.42 + 0.50 * open; }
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
#else
varying vec4 light;         // on what is not level, and how much of that of windows gets there (behind_windows). On what is level red only says whether it is of earth
uniform float Level;        // whether this is, and has its light from a canvas
uniform float Floor;        // the height of the floor that it belongs to
#endif
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    read_corner();
    find_family(number);
#ifdef FULL
    int first = int(number + 0.5) * 2;
    matter = Surfaces[first];
    weave = Surfaces[first + 1];
#else
    light = vec4(abs(number - EARTH) < 0.5 ? 1.0 : 0.0, 0.0, 0.0, 0.0);
    if (Level > 0.5 && family.x >= 0.0) return;  // below 0 it is steel, which never asks the canvas
    // Tops of walls are lighter along their edges.
    vec3 tone = vec3(1.0);
    float upright = 1.0 - smoothstep(0.85, 0.97, face.z), open = shade.x, broad = moonlight(world.xy), key = mix(shade.x, 1.0, 0.5);
    bool stones = Roof.x >= 0.0, top = stones && is_top();
    if (stones && drawn.z > 0.5) tone = (1.0 + 0.45 * upright * smoothstep(0.3, 0.6, face.z)) * left_there(shade.x) * shown_further(world.xy, further_away(), seen_from(face));
    // What closes a wall between two floors lies over its pale edges (wall_ridges.h). The other qualities find less of the sky in the middle of a wall, and all of it on that
    // pale bar itself.
    if (stones && is_edge()) tone *= 1.0 - 0.48 * smoothstep(1.0, 2.6, world.z - Floor - 34.0);
    if (is_beam()) tone *= 0.8;
    key *= stones && face.z < 0.5 ? mix(1.0, broad, 0.55) : broad;
    if (top) {
        open *= 0.45;
        key *= 0.25 + 0.30 * upright;
        tone *= 0.70 + 0.30 * Strength.z;  // Lamps hardly light it.
    }
    if (drawn.w > 1.5) tone *= in_its_shade(face);
    // A corner lies between two sides, so the place is one just before it. Tops of walls have some light of every lamp, and a little of what a wall has more
    // than a floor.
    float high = top ? 60.0 : max(world.z - Floor, 0.0);
    vec2 ahead = face.xy * (upright / max(length(face.xy), 0.1));
    open *= see_walls(world.xy + ahead * 2.0, world.xy + ahead * (7.0 + 0.32 * high), high);
    raised = mix(1.0, raised, top ? max(upright, 0.2) : upright);
    light = vec4(limited(with_returned(dull_light(world, face, open, key, 0.2), open)) * (tone * mix(shade.y, 1.0, 0.25)), behind_windows(world));
#endif
}
)";

// The picture of a place of the relief
constexpr const char* kDrawn = R"(
varying vec3 world;
varying vec3 face;
varying vec4 drawn;
varying vec4 at;
varying vec2 shade;
uniform sampler2D gm_BaseTexture;
uniform vec4 Flat;
uniform vec2 FlatSize;      // of this picture on the canvas, less half a pixel
uniform vec2 Roof;
uniform float Gone;         // how far it has given way to what lies below it
// The light of the room falls on the upper stones of a pit. Further down it gets less, and at last there is none (Walls::kShaft).
float out_of_pit() { return mod(drawn.w + 0.5, 2.0) > 1.0 ? clamp(1.8 + world.z / 24.0, 0.0, 1.0) : 1.0; }
// It ends in the same place as the others beside it on the canvas.
vec2 flat_place(vec2 from) { return clamp(from, Flat.zw + 0.5, Flat.zw + FlatSize); }
vec4 flat_at(vec2 from) { return texture2D(gm_BaseTexture, flat_place(from) * Canvas.xy); }
// The five tones of the game's cliffs, from the dark of their joints to the light (wall_colour): the boulders on their tops have no picture that
// is drawn that late. One lies there with the tone that it says (crests.h), or grows out of the wall.
vec3 rock() {
    float tone = drawn.y < 1.0 ? drawn.x : 3.5;
    return tone < 1.0 ? vec3(0.125) : tone < 2.0 ? vec3(0.188, 0.220, 0.188) : tone < 3.0 ? vec3(0.376, 0.314, 0.188) : tone < 4.0 ? vec3(0.565, 0.471, 0.314) : vec3(0.753, 0.690, 0.533);
}
bool is_rock(bool roof) { return roof && Roof.x < -1.5 && drawn.w > 1.5; }
// Indoors the second number of Roof is a place on the canvas.
bool in_snow() { return Roof.x < 0.0 && Roof.y > 1.5; }
vec4 picture(bool roof, vec2 from) {
    vec4 pixel = texture2D(gm_BaseTexture, (roof ? from : flat_place(from)) * Canvas.xy);
    if (is_rock(roof)) return vec4(rock(), 1.0);
    // Cliffs are of earth, with grass on them. In snow they are as dark as the shade of it, so that one sees where the room ends.
    if (roof && Roof.x < 0.0) {
        vec3 turf = in_snow() ? vec3(0.49, 0.54, 0.64) : mix(vec3(0.29, 0.61, 0.28), vec3(0.15, 0.25, 0.16), Roof.y);
        return vec4(mix(vec3(0.30, 0.22, 0.16), turf, smoothstep(0.2, 0.4, face.z)), 1.0);
    }
    return pixel;
}
// How much of it lies on a stone: where that faces up, and on those of walls also where they lean back.
float snow_on(bool roof, float uneven) {
    float level = roof ? 0.70 : 0.56;
    return in_snow() ? smoothstep(level, level + 0.06, face.z + uneven) : 0.0;
}
const vec3 kSnowOnStone = vec3(0.68, 0.72, 0.80);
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
vec2 rings(vec2 at, float time) { return ring(at, time, 1.0) + ring(at.yx + 31.0, time, 0.83).yx; }
)";
// The puddles of the lighter qualities, where only the sky is seen in them, and the castle far behind the forest. The full one has its own
// among everything else. In the smallest quality it would have hard edges between the few drops, and look like holes in the way, so there is none.
// `light` is what falls on them, and in alpha what shines white.
constexpr const char* kPuddles = R"(
#ifndef SMALL
uniform sampler2D Mirror;     // the castle, upside down
uniform vec4 Screen;          // 1 / the size of the target
uniform float Castle;         // whether it is there
#endif
void lay_puddles(float bare, float time, inout vec3 colour, inout vec4 light, inout vec3 shines) {
    float deep = puddle_at(world.xy), pool = smoothstep(0.565, 0.585, deep) * bare, flash = clamp(Night.x - 4.0, 0.0, 1.0);
    vec2 drops = vec2(0.0);
    // Whoever looks along the ground sees the sky far away in it, where it is bright, and a little of that on all wet earth.
    float grazing = smoothstep(0.42, 0.74, 1.0 - normalize(EyeAt - world).z), shows = max(pool, 0.60 * bare * grazing);
#ifdef SMALL
    // There is no dark castle in it, so the earth itself is that of wet mud: dark, brown and dull, the more so the more water is near.
    colour *= mix(vec3(1.0), vec3(1.0, 0.90, 0.76) * (0.82 - 0.32 * smoothstep(0.42, 0.58, deep)), bare);
    light.a *= 1.0 - 0.40 * bare;
#else
    colour *= 1.0 - 0.42 * smoothstep(0.42, 0.58, deep) * bare;
#endif
    if (shows > 0.0) {
        float cloud = mix(smoothstep(0.30, 0.72, noise(world.xy / vec2(150.0, 80.0) + vec2(time * 0.0004, 0.0)).g), 1.0, 0.85 * grazing), bright = cloud * cloud;
        vec3 sky = vec3(0.34, 0.48, 0.56);
#ifdef SMALL
        // The water is as dark as the sky between its clouds, or a pale way looks like ice. It has light only along its edge.
        cloud -= 0.22 * grazing;
        bright = 0.05 + 0.62 * cloud * cloud + 0.12 * pool * (1.0 - smoothstep(0.585, 0.635, deep));
#else
        if (pool > 0.0) drops = rings(world.xy, time);
        bright -= dot(drops, vec2(0.45, 0.90));
#endif
        colour = mix(colour, colour * 0.55 + mix(vec3(0.05, 0.09, 0.12), sky, clamp(bright, 0.0, 1.4)), shows * 0.85) * (1.0 - 0.5 * Burst.a * pool);
        // The sky is as bright in the shade of a tree.
        light.rgb = max(light.rgb, vec3(0.80, 0.92, 1.05) * (shows * max(min(Night.y * (1.0 + 2.4 * grazing), 1.0), Night.y))) + Burst.rgb * (0.5 * shows);
    }
    // In lightning all wet earth shines like water, also in the shade.
    light.a = max(light.a, 0.30 * bare * flash);
#ifndef SMALL
    float still = Castle * max(pool * (0.55 + 0.20 * Night.y), 0.30 * bare * max(flash, Burst.a));
    if (still > 0.0) {
        vec2 pixel = gl_FragCoord.xy;
        vec4 castle = texture2D(Mirror, pixel * Screen.xy + drops * 0.01);
        float own = shines_there(castle);
        shines = castle.rgb * (still * own);
        colour = colour * (1.0 - castle.a * still) + castle.rgb * still * (1.0 - own);
        light.a *= 1.0 - max(castle.a - castle.b, 0.0) * (0.5 + 0.5 * pool);  // it is black before the sky
    }
#endif
    // A thin light line where its surface bends up to the ground
    colour += vec3(0.20, 0.27, 0.31) * (smoothstep(0.558, 0.572, deep) * (1.0 - smoothstep(0.578, 0.596, deep)) * bare);
    // For an eye close to the ground the sky and the torches would make one white band of a whole path.
    float low = 1.0 - smoothstep(80.0, 260.0, EyeAt.z);
    light.rgb *= 1.0 - bare * low * (1.0 - min(0.78 / max(max(light.r, light.g), max(light.b, 0.01)), 1.0));
    light.a = min(light.a, mix(4.0, 0.14 + 0.20 * pool, low));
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
uniform vec4 OnFloor;
uniform float Moved;          // how far floors that move have gone, in pixels
#ifdef HDR
uniform vec4 Plates;          // where those lie in the room that light up below a dancer: from the left and top ones to the right and low ones
#endif
// The shadows of who stands before a wall climb it. The line from a lamp through a place there meets the floor behind the wall, and that is where
// the canvas has it. Two lamps share a channel, and the closer one counts.
vec4 climbing(vec4 lamp, vec4 other) {
    vec2 way = world.xy - lamp.xy, there = world.xy - other.xy;
    if (dot(there, there) * other.w * other.w < dot(way, way) * lamp.w * lamp.w) {
        way = there;
        lamp = other;
    }
    float far = max(length(way), 1.0), fall = clamp(far / max(lamp.z - Screen.w, 8.0) * 0.55, 0.3, 1.5) / 1.65;
    return texture2D(Shadow, at.zw + way / far * (fall * max(world.z - Screen.w, 0.0)) * OnFloor.zw);
}
// The prints of feet (mud_shaders.h) lie on that canvas, too: from this row on, and in so many.
uniform vec2 OnPrints;
vec4 print_at(vec2 on) { return texture2D(Shadow, vec2(on.x, OnPrints.x + clamp(on.y, 0.001, 0.999) * OnPrints.y)); }
void main() {
    float fades = out_of_pit();
    if (fades <= 0.0) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    if (is_steel(family)) {
        light_up(world, face, 1.0, 1.0, vec2(0.0), 0.5, 0.35);
        gl_FragColor = blade(dull);
        return;
    }
    // The stones of walls have one colour each.
    bool roof = drawn.z > 0.5, plain = drawn.w > 1.5;
    // The skin of the ground says how much it shines instead of where the picture is read, and what has light of its own (GroundPainter::take_skin).
    float ground = step(9.0, matter.w);
    vec3 normal = normalize(face);
    float level = smoothstep(0.85, 0.97, normal.z);
    // Whoever looks into water sees what lies below it, somewhere else than on a dry floor. The steps of a wall stand in it and are none.
    vec4 shore = Wet.x > 0.0 && !plain ? texture2D(Water, OnWater.xy + world.xy * OnWater.zw) : vec4(0.0);
    float water = shore.r * level;
    vec2 from = at.xy, where = from;
    if (Wet.x > 0.0 && !plain && shore.b < 0.03 && Ground.a <= 0.0) {
        lies = 1.0;
        hollow = shore.r * 5.0 - 1.0;
        water = smoothstep(0.0, 0.10, hollow) * level;
    }
    if (water > 0.01) from += look_into(shore) * (lies > 0.5 ? level : water);
    where = plain ? its_pixel() : mix(read_skin(from), from, ground);
    float moves = ground * step(skin.r, 0.42), ember = ground * clamp((0.47 - skin.g) * 2.4, 0.0, 1.0), loose = ground * (1.0 - moves) * clamp((0.6 - skin.r) * 7.1, 0.0, 1.0);
    if (moves > 0.5) {
        // A floor that moves: 0 up, 1 down, 2 to the left, 3 to the right. What it shows comes again after eight pixels.
        float way = floor(skin.r * 10.0), on = way < 1.5 ? drawn.y : drawn.x;
        float gone = mod(on + (mod(way, 2.0) < 0.5 ? Moved : -Moved), 8.0) - mod(on, 8.0);
        read_skin(at.xy + (way < 1.5 ? vec2(0.0, gone) : vec2(gone, 0.0)));
    }
    vec4 pixel = picture(roof, where);
    float there = smoothstep(0.0, 0.35, shade.y) * pixel.a * (1.0 - Gone);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    // Cliffs have no picture of their own.
    bool cliff = roof && Roof.x < 0.0, skinned = !cliff && !plain;
    float sunk = !skinned ? 0.0 : depth_there() * (1.0 - ground);
    vec2 own = clamp((skin.rg - 0.6) * 2.5, 0.0, 1.0);
    own.x = mix(own.x, 0.5, moves);
    vec4 woven = weave;
    vec3 colour = pixel.rgb * (skinned ? skin.a * 2.0 : 1.0);
    float time = Wet.z, moon = moonlight(world.xy);
    // What stands still keeps from this place, and what moves. That lies on the floor, which may rise and fall as sand does. Only what is steep and the tops of
    // walls have what their light would go on to.
    float high = max(world.z - Screen.w, 0.0), over = roof ? high : high * (1.0 - smoothstep(0.3, 0.6, normal.z));
    vec2 reach = still_at(world.xy, high);
    vec4 dark = texture2D(Shadow, at.zw + Fall * over * OnFloor.zw) * vec4(vec3(roof && high > 2.0 ? 0.0 : smoothstep(0.0, 0.3, normal.z)), 1.0);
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
    find_sky(normal.z, reach.y);
    dark.r *= 1.0 - 0.35 * dark.a * (1.0 - storms);  // where somebody stands both are one shadow
    float open = shade.x * reach.y * (1.0 - 0.25 * storms * dark.r), key = mix(open, 1.0, 0.5);
    // Black does not shine: a hole, or the lines around things.
    float gloss = matter.x * smoothstep(0.02, 0.14, max(pixel.r, max(pixel.g, pixel.b))), sharpness = matter.y, metal = max(matter.z, 0.0);
    gloss = mix(gloss, own.x, ground);
    sharpness = mix(sharpness, 0.12 + 0.72 * own.x, ground);
    metal = mix(metal, own.y, ground);
    vec2 slope = slope_there * (matter.w - 10.0 * ground), print = vec2(0.0);
    if (roof) {
        // Tops of walls are of worn stone, lighter along their edges. Wood shines less.
        slope = cliff ? vec2(0.0) : slope_there * 0.8;
        gloss = is_beam() ? 0.03 : 0.16;
        sharpness = 0.35;
        metal = 0.0;
        woven = vec4(0.40, 0.0, 0.0, 0.0);
        if (!is_rock(roof)) colour *= (1.0 + 0.45 * (1.0 - level) * smoothstep(0.3, 0.6, normal.z)) * (cliff ? 1.0 : left_there(open));
    }
    // A wall that turns away ends as a line. Its picture would only flicker there.
    if (!plain) colour = min(colour, 0.10 + step(0.6, normal.z) + smoothstep(0.02, 0.09, dot(normal, normalize(EyeAt - world))));
    float grain = 0.0;
    if (plain) {
        slope = work_stone(roof && !is_ledge(), matter.w, colour, normal, open);
        if (in_snow()) {
            float lies = snow_on(roof, 0.45 * (noise(world.xy / 80.0).g - 0.5));
            colour = mix(colour, kSnowOnStone, lies);
            slope *= 1.0 - 0.8 * lies;
        }
    } else if (ground < 0.5) grain = 0.35 * dot(grain_at(vec2(drawn.x, -drawn.y) / 64.0) - 0.5, woven);
    key = let_through(key, world.xy, time) * moon;
    bool top = !cliff && is_top();
    if (top) key *= 0.55 - 0.30 * level;
    else sunny = on_warm(sun_at(world + vec3(bent * water, 0.0), sharp_on(normal)), colour) * ((1.0 - 0.92 * (1.0 - reach.x * (1.0 - dark.a))) * mix(open, 1.0, 0.6));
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
    // Green stones are none, nor is the moss on them. On a cliff all is grass, however dark.
    grass = cliff ? (plain || in_snow() ? 0.0 : level) : grass * step(woven.x, 0.2) * (1.0 - ground);
    if (cliff && !plain && in_snow()) {
        // There nobody has walked on the snow, and the wind has made long waves of it.
        vec4 broad = noise(world.xy / 210.0), narrow = noise(world.xy / 58.0);
        slope = level * (vec2(0.08, 0.14) * ((0.2 + broad.g) * sin(world.x * 0.09 + world.y * 0.17 + 7.0 * broad.r)) + (narrow.rg - 0.5) * 0.22);
        colour *= 1.0 + level * 0.10 * (narrow.a - 0.5);
    }
    if (grass > 0.0) {
        float blow = gust(world.xy, time) * Ways.y, broad = noise(world.xy / 300.0).r - 0.5;
        vec4 blade = turf_at((world.xy + vec2(blow * 1.1 * sin(time * 0.11 + world.y * 0.25), 0.0)) / 72.0);
        slope = mix(slope, (blade.rg * 2.0 - 1.0) * (0.50 - 0.20 * Night.z) + kDownwind * (0.33 * blow), grass);
        colour *= 1.0 + grass * ((blade.b - 0.60) * 0.42 + (blade.a - 0.5) * 0.10 + 0.16 * blow);
        colour *= 1.0 + grass * broad * vec3(0.50, 0.18, -0.25);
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
    if (Night.z > 0.0) soak(Night.z * (0.40 + 0.60 * level) * (0.50 + 0.50 * open) * (1.0 - 0.45 * grass), colour, gloss, sharpness);
    gloss *= 1.0 - 0.70 * grass * Night.z;

    float pool = 0.0, damp = 0.0, seen = 1.0, glow = 0.0, glitter = 0.0, grazing = 0.0, shows = 0.0, strikes = 0.0, flash = clamp(Night.x - 4.0, 0.0, 1.0);
    if (lies > 0.5) {
        lay_free(level, water, seen, colour, slope, gloss, sharpness);
        if (Ground.a < 0.0) sunk *= 1.0 - water;
        metal *= 1.0 - water;
        grain *= 1.0 - water;
    } else if (water > 0.01) {
        vec3 sea = pour(shore, colour);
        if (Wet.w < 1.0) seen = seen_there();
        colour = mix(colour, sea * mix(1.0, seen, surface), water);
        water *= surface;
        slope = mix(slope * surface, lean, water);
        gloss *= 1.0 - water;
        sharpness = mix(sharpness, 0.80, water);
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
        // The prints of feet fill with it.
        vec4 foot = print_at((at.xy - Flat.zw) / (FlatSize + 0.5));
        print = (foot.rg * 2.0 - 1.0) * (1.0 - grass);
        slope += print * (matter.w - 10.0 * ground);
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
        colour += vec3(0.20, 0.27, 0.31) * (smoothstep(0.558, 0.572, deep) * (1.0 - smoothstep(0.578, 0.596, deep)) * bare);
        slope = mix(slope, waves(world.xy, time) * 0.05 + drops * 0.6, pool);
        slope += drops * (0.6 * water);
        float bright = -dot(drops, vec2(0.45, 0.90));  // the side of a ring that shows the sky
        colour = colour * (1.0 + min(bright, 0.0) * 0.6 * water) + vec3(0.34, 0.48, 0.58) * (max(bright, 0.0) * water);
        gloss = mix(gloss + 0.30 * damp, 0.90, pool);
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
        behind = mirrored.a;
        if (even > 0.0) walls = walls_at(on) * (Polish.x * even * (1.0 - mirrored.a));
        float own = shines_there(mirrored);
        shines = mirrored.rgb * (still * own);
#ifdef HDR
        shines = min(shines, 0.6);  // The sparks themselves are brighter.
#endif
        colour = colour * (1.0 - mirrored.a * still) + mirrored.rgb * mix(vec3(1.0), vec3(0.70, 0.90, 1.05), stirred) * still * (1.0 - own);
    }

    normal = tilted(normal, slope);
    gloss *= (1.0 - sunk) * (1.0 + grain * 2.0);
    float steep = 1.0 - level;
    // A wall has what the floor before its foot throws back, and what stands between that and a lamp keeps its light from here, too. Its own ledges do not, or their edges would
    // go in and out of the light with every beat of a flame. Tops of walls have some light of every lamp, and a little of what a wall has more than a floor.
    vec2 out_there = face.xy * OnFloor.zw, ahead = out_there * (steep / max(length(face.xy), 0.1));
    see_walls(at.zw + out_there * ((2.0 + 0.16 * high) / max(length(face.xy), 0.25)), at.zw + ahead * (7.0 + 0.32 * high), top ? 60.0 : high + (roof ? level * clamp(6.0 * high - 12.0, 0.0, 24.0) : 0.0));
    raised = mix(1.0, raised, top ? max(steep, 0.2) : steep);
    vec3 glow_there = from_lava(world) * (0.35 + 0.65 * open), hot = vec3(0.0);
    if (Taken.a > 0.0) {
        // What stands upright has it from the side to which it looks. The walls of a pit have the glow of its lava, most at their foot, and see less of all else.
        bool stands = steep > 0.5;
        upright = steep;
        float burnt = min(glow_there.r * 0.6, 1.0), pit = burnt * steep * Taken.a;
        float side = stands ? side_of(face.xy) : 0.0;
        vec3 back = returned_on(stands ? at.zw + ahead * (7.0 + 0.32 * high) : at.zw, side) * (stands ? returned_up(high) * (side == 2.0 ? 0.80 : 1.0) : returned_level(high));
        back *= 1.0 - 0.9 * smoothstep(0.1, 0.4, -face.y);
        lacks = max(steep, 1.0 - returned_level(high)) * lacking(back);
        if (stands) comes_back = back, paint = colour;
        else thrown.rgb += back;
        hot = kHotAir * (pit * (1.0 - smoothstep(-24.0, -3.0, world.z)));
        thrown.a *= 1.0 - 0.75 * pit;
        // Then rock is only red where lava lights it: on its edge, as the game has painted it, and hardly any more where it looks away from it.
        glow_there *= mix(0.10 * burnt, 0.33, steep) * Taken.a + 1.0 - Taken.a;
    }
    // What stands close by keeps much of it from a corner. Lamps are about as high as the tops of walls, so these get little of their light, and their edges some more.
    cornered = mix(1.0, reach.y, 0.55) * (top ? 0.65 - 0.30 * level : 1.0);
    vec3 sun = Key * (key * sunned);
    light_up(world, normal, open * (1.0 - 0.30 * storms * dark.a) * (1.0 - 0.22 * sunk), key, dark.gb, sharpness, 0.2);
    // The net on a bed is a part of the light that falls straight on it: of the sun, a lamp or a window.
    if (water > 0.0) colour *= 1.0 + lines * water * clamp(dot(with_lamps(vec3(0.0), by_lamps, all_lamps) + sun * 0.8 + sunlit, vec3(1.0)) / max(dot(dull, vec3(1.0)), 0.01), 0.0, 1.0);
    // It is brightest close to the water.
    dull += Key * (net * (1.0 - 0.6 * smoothstep(6.0, 40.0, world.z - Screen.w)));
    dull *= 1.0 + grain * 1.5;
    dull += glow_there;
    if (Night.z > 0.0) {
        // A puddle shows the sky, which is as bright in the shade of a tree, and all of it is in lightning.
        float from_far = smoothstep(80.0, 260.0, EyeAt.z);
        dull = max(dull, vec3(0.80, 0.92, 1.05) * (shows * (1.0 + (0.35 + 0.40 * from_far) * grazing + 0.8 * strikes) * max(min(Night.y * (1.0 + 2.4 * grazing), 1.0), Night.y))) + Burst.rgb * shows;
        // Seen from far away wet grass shines nearly as much as a path, so the light of the torches leads to them.
        shine += light_lines(world, slope + (slope_there + print) * 0.4) * (Night.z * level * (0.42 - 0.30 * grass * (1.0 - 0.8 * grazing)) * (1.0 + 0.6 * grazing));
        // It keeps its colour, however bright it is. For a low eye lightning would make one white band of a whole path, and close to the ground so do
        // the torches: there puddles are still told from the mud around them.
        float most = 1.5 - max(0.75 * strikes, (1.0 - from_far) * (1.28 - 0.28 * pool));
        shine *= (1.0 - 0.85 * before) * most / max(max(shine.r, max(shine.g, shine.b)) * gloss * Strength.y, most);
    }
    // In a dark room one only sees what a lamp has found.
    ember *= mix(smoothstep(0.02, 0.25, max(dull.r, max(dull.g, dull.b))), 1.0, Wet.w);
    dull = max(dull, vec3(max(max(Deep.a * water * body * (1.0 + 1.2 * depth), ember), burns(pixel.rgb) * step(0.75, dull.r) * (1.0 - water)) * 1.7)) + Shallow.rgb * glow;
    // Water stays blue beside a flame, and steel grey. The gold of that lies on its waves. Close to a lamp it does not get as pale as stone.
    float white = dot(dull, vec3(0.30, 0.59, 0.11));
    dull = mix(dull, vec3(white), max((Roof.x < 0.0 ? 0.65 : 0.85) * water * body, 0.70 * moves));
    if (Roof.x >= 0.0) dull /= 1.0 + 0.45 * max(white - 0.70, 0.0) * water * body;
    // Below somebody it is as dark under the strongest lamp, so this comes after all light has been limited. The place keeps the colour of the shade.
    vec3 below = 1.0 - (0.90 - 0.20 * Ambient / max(max(Ambient.r, max(Ambient.g, Ambient.b)), 0.01)) * (dark.r * (1.0 - Deep.a * water));
    vec3 lit = with_glints(finished(warmed(colour, underfoot(family, colour, dull, level * max(ground, lies)) * (1.0 - water * body), dull), normal, gloss, metal), colour, gloss, metal);
    lit = (brighter(lit, 1.15, ember) + hot) * below * mix(shade.y, 1.0, 0.25 * there);
#ifdef HDR
    vec2 on_plates = step(Plates.xy, world.xy) * step(world.xy, Plates.zw);
    lit = brighter(lit, 1.8, on_plates.x * on_plates.y * smoothstep(0.6, 1.0, max(pixel.r, max(pixel.g, pixel.b))));
#endif
    if (water > 0.0) lit = on_water(lit, water, seen, sun, shines);
    // They have their light already.
    lit = lit * (1.0 - 0.8 * walls.a) + walls.rgb;
    if (max(even, glows) > 0.0) lit += (1.0 - 0.5 * min(lit, 1.0)) * lies_in_floor(world, stirs, film, vec2(glows, even)) * ((1.0 - behind) * (1.0 - 0.7 * dark.r));
    lit += (0.4 + 0.5 * Key) * (glitter * sunned);
    gl_FragColor = shown((lit + shines * 2.0) * fades, there);
}
)";

constexpr const char* kReliefPlain = R"(
varying vec4 light;
varying vec4 family;
uniform sampler2D Shadow;
uniform sampler2D Light;      // that on what is level: half of it, and in alpha how much shines white
uniform float Level;          // whether this is
uniform float Floor;          // the height of what is
uniform vec4 OnFloor;
uniform vec3 SunWay;
uniform vec3 Ways;            // the last: whether it rains
uniform float Darker;         // so much darker is a floor without the main light,
uniform vec3 ShadeHue;        // and what is left has this colour
#ifdef SMALL
float is_turf(vec3 colour) { return smoothstep(0.0, 0.06, colour.g - max(colour.r, colour.b)); }
// The drawn edge between grass and the way through the forest has teeth, and here not enough blades hide them. The mean of some places around this one has
// none. Only tiles of earth have such an edge. For all others these would be three reads for nothing in every pixel of the ground.
vec3 without_teeth(vec3 colour, vec2 from) {
    vec3 left = flat_at(from + vec2(-1.4, -0.8)).rgb, right = flat_at(from + vec2(1.4, -0.8)).rgb, below = flat_at(from + vec2(0.0, 1.6)).rgb;
    float turf = 0.25 * (is_turf(colour) + is_turf(left) + is_turf(right) + is_turf(below));
    return mix(colour, 0.25 * (colour + left + right + below), min(6.0 * turf * (1.0 - turf), 1.0));
}
#endif
void main() {
    if (is_steel(family)) {
        gl_FragColor = blade(light.rgb);
        return;
    }
    bool roof = drawn.z > 0.5, plain = drawn.w > 1.5;
    // Whoever looks into water sees what lies below it, somewhere else than on a dry floor. The steps of a wall stand in it and are none.
    vec4 shore = Wet.x > 0.0 && face.z > 0.93 && !plain ? texture2D(Water, OnWater.xy + world.xy * OnWater.zw) : vec4(0.0);
    vec2 from = at.xy;
    float water = shore.r;
    if (water > 0.0 && shore.b < 0.03 && Ground.a <= 0.0) {
        lies = 1.0;
        hollow = water * 5.0 - 1.0;
        water = smoothstep(0.0, 0.10, hollow);
    }
    if (water > 0.01) from += look_into(shore) * (lies > 0.5 ? 1.0 : water);
    vec4 pixel = picture(roof, plain ? its_pixel() : read_skin(from));
#ifdef SMALL
    if (Ways.z > 0.0 && Level > 0.5 && light.r > 0.5 && !roof && !plain) pixel.rgb = without_teeth(pixel.rgb, from);
#endif
    float there = smoothstep(0.0, 0.35, shade.y) * pixel.a * (1.0 - Gone);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 colour = pixel.rgb * (plain ? worked_stone(roof && !is_ledge()) : roof && Roof.x < 0.0 ? 1.0 : skin_tone);
    if (plain) colour = mix(colour, kSnowOnStone, snow_on(roof, 0.0));
    // A little darker than the blades that stand on it here and there (meadow_builder.h)
    bool is_level = face.z >= 0.93;
    float other = max(colour.r, colour.b), grass = 0.0;
    if (is_level) grass = smoothstep(0.05, 0.16, colour.g - other) * smoothstep(1.15, 1.35, colour.g / (other + 0.03));
    colour = mix(toned(colour * (1.0 - 0.12 * grass), family.xyz), colour, skin_own);
    vec4 much = vec4(light.rgb, 0.0);
    if (Level > 0.5) much = texture2D(Light, at.zw) * vec4(2.0, 2.0, 2.0, polished(pixel.rgb));
#ifdef SMALL
    // It is coarse, so what is close by does not count there, nor what lies on the floor. Black does not shine.
    // The shade of what stands still is in the skin's brightness (structure.h).
    if (Level > 0.5 && Polish.y > 0.0) much.rgb += light_in_floor(much);
    if (Level > 0.5) much.rgb *= mix(ShadeHue, vec3(1.0), smoothstep(0.60, 0.90, skin_tone));
    if (Level > 0.5) much *= mix(vec4(0.50, 0.50, 0.50, 0.25 - 0.25 * grass), vec4(1.0, 1.0, 1.0, 1.0 - 0.75 * grass), shade.x) * vec4(1.0, 1.0, 1.0, smoothstep(0.02, 0.14, max(colour.g, other)));
#else
    else
#endif
    {
        bool top = roof && abs(world.z) > 2.0;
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
            if (Level < 0.5) dark = texture2D(Shadow, at.zw + SunFall.xy * (world.z - Floor) * OnFloor.zw);
            much.rgb += 0.6 * (Level < 0.5 ? light.a : 1.0) * on_warm(sun_of(dark), pixel.rgb) * max(dot(face, SunWay) / SunWay.z, 0.0);
        }
    }
    if (lies > 0.5) much.a *= 1.0 + 0.2 * lay_damp(1.0, 0.0, colour);
    if (water > 0.01) {
        vec3 sea = pour(shore, colour);
        float seen = 1.0, covers = water, thick = step(Ground.a, -0.5);
        if (Wet.w < 1.0) {
            seen = seen_there();
            // A film is as light as the floor below it.
            if (lies > 0.5) seen = min(seen * mix(2.4, 1.0, body), 1.1);
        }
        water *= surface;
        sea = sea * ((1.0 + (lies > 0.5 ? 0.45 : Roof.x < 0.0 ? 0.65 : 0.8) * lines * surface) * (1.0 + 0.22 * lies)) + vec3(0.20, 0.27, 0.31) * rim;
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
        much = mix(much, vec4(max(much.rgb, vec3(Deep.a * body * (1.7 + 2.0 * depth))), much.a * thick), water);
        water *= body;
    } else if (lies < 0.5 && shore.g > 0.01) {
        float gloss = 0.0;
        much.rgb += Shallow.rgb * lay_edge(shore, 1.0, colour, gloss);
        much.a *= 1.0 + 2.0 * gloss;
    }
    vec3 shines = vec3(0.0);
    if (Ways.z > 0.0 && Level > 0.5) {
        float bare = (1.0 - water) * (1.0 - smoothstep(0.02, 0.07, colour.g - max(colour.r, colour.b)));
        if (bare > 0.0) lay_puddles(bare * Ways.z, Wet.z, colour, much, shines);
    }
    // Water stays blue beside a flame, and steel grey. Close to a lamp it does not get as pale as stone.
    float white = dot(much.rgb, vec3(0.30, 0.59, 0.11));
    much.rgb = mix(much.rgb, vec3(white), max((Roof.x < 0.0 ? 0.65 : 0.85) * water, 0.70 * skin_own));
    if (Roof.x >= 0.0) much.rgb /= 1.0 + 0.90 * max(white - 0.62, 0.0) * water;
    much.rgb += from_lava(world) * (0.26 + 0.49 * shade.x);
    vec4 theirs = family;
    if (is_level) theirs = underfoot(family, colour, much.rgb, 1.0);
    colour = shoulder(warmed(colour, theirs * (1.0 - water), much.rgb) * much.rgb);
#ifndef SMALL
    if (Roof.x < 0.0 && water > 0.0) colour += glints(much.rgb, Wet.z) * water;
#endif
    // What shines has most of the colour of its light.
    vec3 tint = 0.3 + 0.7 * much.rgb / max(max(much.r, much.g), max(much.b, 0.01));
    gl_FragColor = shown((colour + (1.0 - colour * 0.5) * much.a * tint + shines * 2.0) * out_of_pit(), there);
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
    if (matter.w > 9.0) matter.w = 1.0;
}
)";
constexpr const char* kReliefLightHead = R"(
varying vec4 matter;
uniform sampler2D Shadow;
uniform sampler2D Noise;
uniform float Time;
uniform vec4 OnFloor;
uniform float Low;        // whether one looks along the ground
uniform vec3 ShadeHue;    // of what is left of the light where something is in its way
uniform sampler2D Water;
uniform vec4 OnWater;     // as OnFloor
uniform float Covered;    // whether what lies on it is so thick that it has a surface of its own (free_pools.h)
vec4 noise(vec2 at) { return texture2D(Noise, at); }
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
    vec4 pixel = flat_at(at.xy), dark = texture2D(Shadow, at.zw);
    dark.a = shaded(dark.a);
    float here = dot(pixel.rgb, vec3(0.3, 0.6, 0.1)), w = bright(vec2(-1.0, 0.0)), e = bright(vec2(1.0, 0.0)), n = bright(vec2(0.0, -1.0)), s = bright(vec2(0.0, 1.0));
    float mean = (here * 2.0 + w + e + n + s) / 6.0, deep = clamp((mean - here) / (mean + 0.10) * 1.5, 0.0, 1.0);
    vec2 slope = clamp(vec2(w - e, n - s) * 0.80 / (mean + 0.14), -1.0, 1.0) * matter.w;
    if (Covered > 0.5) {
        float bare = 1.0 - smoothstep(0.22, 0.35, texture2D(Water, OnWater.xy + world.xy * OnWater.zw).r);
        deep *= bare;
        slope *= bare;
    }
    float storms = step(0.001, Night.z);  // storm_shade.h
    sunned = 1.0 - SunFall.w * dark.a;
    find_sky(face.z, 1.0);
    float open = shade.x * (1.0 - 0.25 * storms * dark.r), key = let_through(mix(open, 1.0, 0.5), world.xy, Time) * moonlight(world.xy);
    float gloss = matter.x * smoothstep(0.02, 0.14, max(pixel.r, max(pixel.g, pixel.b))) * (1.0 - deep), sharpness = matter.y;
    vec3 tone = vec3(1.0);
    float wet = 0.0;
    if (Night.z > 0.0) {
        soak(Night.z * (0.50 + 0.50 * open), tone, gloss, sharpness);
        tone = mix(tone, vec3(1.0), 0.45);  // little shines here, so what is wet cannot be as dark
        float grass = smoothstep(0.0, 0.04, pixel.g - max(pixel.r, pixel.b));
        wet = Night.z * gloss * (1.0 - 0.30 * grass);
        gloss *= 1.0 - 0.75 * grass;
    }
    vec3 normal = tilted(normalize(face), slope);
    see_walls(world.xy, world.xy, 0.0);
    if (Pane.w > 0.0) sunny = on_warm(sun_of(dark), pixel.rgb) * mix(open, 1.0, 0.6);
    light_up(world, normal, open * (1.0 - 0.30 * storms * dark.a) * (1.0 - 0.22 * deep), key, vec2(0.0), sharpness, 0.2);
    dull = max(dull, vec3(burns(pixel.rgb) * step(0.75, dull.r) * 1.7));
    // Then the lamps draw long lines on what is wet. A part of them is light, because only that has a colour.
    vec3 lines = Low > 0.0 ? light_lines(world, slope * 0.4) * (0.55 * Low * wet) : vec3(0.0);
    // Along the walls the stone is dull, and cloth is that everywhere.
    vec4 carried = Polish.y > 0.0 ? lies_in_floor(world) * (smooth_stone(pixel.rgb) * (1.0 - deep) * smoothstep(0.55, 0.95, shade.x) * (1.0 - 0.7 * dark.r)) : vec4(0.0);
    gl_FragColor = vec4(seen_light() * tone * mix(vec3(1.0), ShadeHue, dark.r) * (0.5 - mix(0.40 - 0.14 * dark.a, 0.36, storms) * dark.r) + lines * 0.30 + carried.rgb, 1.0 - exp(dot(shine * gloss + lines, vec3(0.3, 0.6, 0.1)) * -Strength.y - carried.a));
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
uniform float Low;        // whether one looks along the ground
void main() {
    see_walls(world.xy, world.xy, 0.0);
    // Everything shines like stone, or like wet stone.
    float wet = max(Night.z, 0.0), flash = clamp(Night.x - 4.0, 0.0, 1.0);
    light_up(world, vec3(0.0, 0.0, 1.0), 1.0, moonlight(world.xy), vec2(0.0), mix(0.40, 0.60, wet), 0.2);
    vec3 lines = Low > 0.0 ? light_lines(world, vec2(0.0)) * (0.42 * Low * wet) : vec3(0.0);
    float carried = Polish.y > 0.0 ? lies_in_floor(world).a : 0.0;  // its colour comes from light_in_floor
    // No tree stands in the way of lightning here, so with all of its shine everything would be white.
    gl_FragColor = vec4(limited(dull) * (0.5 - wet * (0.19 - 0.12 * flash)) + lines * 0.20,
                        (1.0 - 0.75 * flash) * (1.0 - exp(dot(shine + lines, vec3(0.3, 0.6, 0.1)) * -mix(0.20, 0.65, wet) * Strength.y - carried)));
}
)";

}  // namespace beyond
