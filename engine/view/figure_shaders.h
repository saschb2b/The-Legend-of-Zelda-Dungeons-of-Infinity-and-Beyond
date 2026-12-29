// The shaders of the game's figures in the scene. Most are cards from the page of figures (figure_page.h). What has no place there is drawn by its
// own Draw event, with a shader in place of the plain one and one around that which the game has for palettes and dark rooms.
//
// Names of one letter are not safe in the latter: the game's own shader has a macro `e`.
#pragma once

namespace beyond {

constexpr const char* kFigureVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 v_vTexcoord;
varying vec4 tint;
void drawn_by_the_game() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    v_vTexcoord = in_TextureCoord;
    tint = in_Colour;
}
)";
constexpr const char* kFigureVertexMain = R"(
uniform vec4 Spot;      // what is added to a column, the place and the height of its feet, and their row in the flat picture
uniform float Upright;  // 0 for what lies on the floor
varying vec4 stands;    // the feet in the room, and how high above them this is
void main() {
    drawn_by_the_game();
    vec2 on = (gm_Matrices[2] * vec4(in_Position.xy, 0.0, 1.0)).xy;
    stands = Upright > 0.5 ? vec4(on.x + Spot.x, Spot.yz, Spot.w - on.y) : vec4(on, Spot.z, 0.0);
}
)";

// Someone in the way through a wall is seen through its opening only.
constexpr const char* kGate = R"(
varying vec4 stands;
#ifndef LIT
uniform vec3 EyeAt;
#endif
uniform vec3 Lean;      // what a pixel of height adds to the place of something upright
uniform vec4 Gate;      // the foot of the wall that it is behind, its opening from and to, and how high that is. 0: behind none
uniform vec4 GateWay;   // where the opening leads, how far the wall leans back for every pixel of its height, and where it stands
uniform vec2 Shaded;    // how much of the main light walls take away, and how dark the way is
uniform float Seen;     // 1, or how much of it shines through what hides it. Not of its feet: blades of grass stand before them. More for a ghost
float behind(vec3 at) { return dot(at.xy, GateWay.xy) - Gate.x * (GateWay.x + GateWay.y) - (at.z - GateWay.w) * GateWay.z; }
float through() {
#ifdef AROUND
    if (Seen < 0.0) return -Seen;  // so much of all of it (thinning.h)
#endif
    if (Gate.w <= 0.0) return Seen < 1.0 ? Seen * smoothstep(4.0, 15.0, stands.w) : Seen;
    // Where the line from the eye to this pixel passes the wall
    vec3 at = stands.xyz + Lean * stands.w;
    float own = behind(stands.xyz + vec3(0.0, 0.0, stands.w)), near = behind(EyeAt), far = max(behind(at), 0.001);
    vec3 on = EyeAt + (at - EyeAt) * (near / (near - far));
    float along = abs(GateWay.x) > 0.5 ? on.y : on.x;
    vec3 edges = clamp(vec3(along - Gate.y, Gate.z - along, Gate.w - on.z + GateWay.w) * 3.0 + 0.5, 0.0, 1.0);
    return max(edges.x * edges.y * edges.z, clamp(0.5 - own * 3.0, 0.0, 1.0));
}
)";

// What is drawn by its own Draw event has one light for all of it.
constexpr const char* kFigurePlain = R"(
uniform vec4 FigureLight;  // and how brightly it shines by itself
#ifdef HDR
uniform float Shines;      // whether it gives light (brighter.h)
#endif
vec4 in_light(vec4 pixel) {
    pixel.a *= through();
    vec3 lit = pixel.rgb * FigureLight.rgb;
    return vec4(brighter(mix(shoulder(lit), lit, min(FigureLight.a, 1.0)), 1.45, Shines) * (0.8 - 0.8 * Shaded.y), pixel.a);
}
)";
constexpr const char* kFigureFragment = R"(
uniform sampler2D gm_BaseTexture;
varying vec2 v_vTexcoord;
varying vec4 tint;
void drawn_by_the_game() { gl_FragColor = texture2D(gm_BaseTexture, v_vTexcoord) * tint; }
)";
constexpr const char* kFigureMain = "void main() {\n    drawn_by_the_game();\n    gl_FragColor = in_light(gl_FragColor);\n}\n";

// In a dark room the game has lit its drawings already, and red light has turned green hats brown. The view lights everybody itself. So of that
// light it keeps how bright it is, or else one would see who hides in the dark, but only little of its colour.
constexpr const char* kOwnColours = R"(
void take_colour_away() {
    vec3 given = DoLighting_Room0(DoLighting_Room1(vec4(0.5, 0.5, 0.5, 1.0))).rgb * 2.0;
    float level = mix(dot(given, vec3(0.30, 0.55, 0.15)), max(given.r, max(given.g, given.b)), 0.4);
    gl_FragColor.rgb *= mix(vec3(1.0), vec3(level) / max(given, 0.02), 0.8) * min(1.0, 1.1 / max(level, 0.01));
}
)";
constexpr const char* kGameFigureMain = "void main() {\n    drawn_by_the_game();\n    take_colour_away();\n    gl_FragColor = in_light(gl_FragColor);\n}\n";
constexpr const char* kPagedFigureMain = "void main() {\n    drawn_by_the_game();\n    take_colour_away();\n}\n";

// Somebody stands in water. What is below the surface is seen through it, and around the legs lies a ring. Sand hides what is in it.
constexpr const char* kWading = R"(
uniform vec4 Wading;    // the middle of the hole that the legs make in the surface, how high above the feet that is, half its width, and time.
                        // 0: on dry land
uniform vec4 Shallows;  // the colour of what is light on it, and how far one sees into it
uniform float Shining;  // how much light the liquid has by itself
const float kRound = 0.36;  // how deep that hole is for its width, as the picture shows it
// How far below the surface this is. That ends at the front of the legs.
float under() {
    if (Wading.y <= 0.0) return -99.0;
    float across = (stands.x - Wading.x) / Wading.z;
    return Wading.y - stands.w - kRound * Wading.z * sqrt(max(1.0 - across * across, 0.0));
}
// How far outside of the ring a place is, or of one that is larger, in pixels.
float outside(vec2 on, float larger) {
    vec2 round = vec2(Wading.z, Wading.z * kRound) * larger, part = on / round;
    float far = length(part);
    return far * (far - 1.0) / max(length(part / round), 0.001);
}
vec4 wade(vec4 seen, float below, vec3 light) {
    seen *= mix(1.0, Shallows.a * exp(-0.20 * max(below, 0.0)), smoothstep(-0.4, 0.4, below));
    vec2 on = vec2(stands.x - Wading.x, Wading.y - stands.w);
    float turn = atan(on.y / kRound, on.x), time = Wading.w;
    // It climbs a little at them. Of that one sees a thin line, in uneven pieces that join and part.
    float far = outside(on, 1.0) - 0.45 - 0.30 * sin(turn * 3.0 + time * 0.050) - 0.20 * sin(turn * 8.0 - time * 0.037);
    float much = (1.0 - smoothstep(0.10, 0.62, abs(far))) * smoothstep(-0.75, 0.75, sin(turn * 2.0 - time * 0.029) + 0.7 * sin(turn * 5.0 + time * 0.041)) * 0.75;
#ifndef FULL
    // A ring runs out from there. In the best qualities it is a wave of the water (water_shaders.h).
    float age = fract(time / 70.0);
    much = max(much, (1.0 - smoothstep(0.2, 1.0, abs(outside(on, 1.04 + 0.36 * age)))) * min(age * 6.0, 1.0) * (1.0 - age) * 0.5);
#endif
    // Only the front half of both lies before the legs.
    much *= on.y > 0.0 ? 1.0 : 1.0 - seen.a;
    return vec4(mix(seen.rgb, shoulder(Shallows.rgb * max(dot(light, vec3(0.33)), Shining)) * 0.8, much), seen.a + (1.0 - seen.a) * much);
}
)";

// A card from the page: its front, and behind that its side, which is as thick as clay.
constexpr const char* kCardReads = R"(
uniform sampler2D gm_BaseTexture;  // the page with the colours
varying vec2 v_vTexcoord;
varying vec4 tint;
uniform vec3 Side;      // how far its back lies beside its front, in pixels of the page, and how dark the side is
uniform vec4 Cell;      // its own part of the page, from the upper left to the lower right. Beside that is somebody else
uniform vec3 Edge;      // the light of a screen behind him (screen_light.h). 0: there is none
uniform vec2 Grey;      // how much of his colours is gone, and of those of the light on him
uniform vec4 Spirit;    // the light that comes out of a ghost, and how high above his lower end he is whole. 0: it is none
vec4 front = vec4(0.0), side = vec4(0.0);
float brow = 0.0;       // how much of that falls here: on the upper edges of head and shoulders
vec4 behind(vec2 at) {
    vec2 there = step(Cell.xy, at) * step(at, Cell.zw);
    return texture2D(gm_BaseTexture, sharp(at) * Canvas.xy) * (there.x * there.y);
}
float most(vec3 colour) { return max(colour.r, max(colour.g, colour.b)); }
vec3 faded(vec3 colour) { return mix(colour, vec3(dot(colour, vec3(0.30, 0.55, 0.15))), Grey.x); }
// Everybody is a little lighter than the room, or its quiet and dark floors would hide him better than the flat ones do. Coloured light is darker
// than white light, but he is no worse to see in it. Much light makes what is pale of him hardly lighter than it is drawn, or grey stone would
// turn white and one would no longer know a face. And his black lines stay dark in it: they are what draws him.
vec3 under_light(vec3 colour, vec3 light) {
    const float kFound = 1.10, kOnLines = 0.85;
    float grey = max(dot(light, vec3(0.30, 0.55, 0.15)), 0.01), found = kFound * mix(1.0, most(light) / grey, 0.6);
    float pale = min(colour.r, min(colour.g, colour.b)) / max(most(colour), 0.01);
    light *= found / (1.0 + (0.65 + 0.20 * pale) * max(grey * found - 1.0, 0.0));
    return colour * light * mix(min(1.0, kOnLines / max(most(light), 0.01)), 1.0, smoothstep(0.10, 0.40, most(colour)));
}
// White of a figure is lighter than that of the room (`shoulder`), as the game draws it, but not so light that it would glow.
#ifdef SMALL
vec3 crest(vec3 colour) { return min(colour, 0.67 + 0.20 * colour); }
#else
vec3 crest(vec3 colour) { return min(colour, 0.80) + 0.09 * (1.0 - exp(max(colour - 0.80, 0.0) * -11.1)); }
#endif
// Much light makes colours pale, and a figure is known by its own. So this keeps them.
vec3 kept(vec3 colour) {
    float high = max(most(colour), 0.01);
    return mix(crest(colour), colour * (crest(vec3(high)).r / high), 0.8);
}
void look(float below) {
    vec2 at = v_vTexcoord / Canvas.xy;
    at.x += Side.y * 0.24 * sin(stands.w * 0.9 + Wading.w * 0.09) * clamp(below, 0.0, 1.0);
    front = texture2D(gm_BaseTexture, sharp(at) * Canvas.xy);
    vec4 above = behind(at - Side.xy), close = behind(at - Side.xy * 0.5);
    side = max(above, close);
    brow = front.a * (1.0 - 0.5 * (above.a + close.a)) * smoothstep(5.0, 13.0, stands.w);
    // Only what stands out behind the front is seen of it. The yellow line that a blade draws is light and has no side.
    side.a *= 1.0 - step(0.35 * side.a, side.r) * step(abs(side.r - side.g), 0.06 * side.r) * step(side.b, 0.42 * side.r);
    side.rgb *= Side.z / max(side.a, 0.004);
    side.a = clamp(side.a - front.a, 0.0, 1.0);
    front.rgb /= max(front.a, 0.004);
    float there = through();
    if (Spirit.w > 0.0) {
        // One sees more and less through him, as if he were of mist that rises
        float drifts = sin(stands.w * 0.30 - Wading.w * 0.030 + 1.3 * sin(stands.x * 0.16 + Wading.w * 0.019));
        there *= smoothstep(0.0, Spirit.w, stands.w) * (0.93 + 0.07 * drifts);
        side.a = 0.0;
    }
    front.a *= there;
    side.a *= there;
    brow *= there;
}
// In the colours of the game, but so much brighter, without any light but that of a ghost.
vec4 as_drawn(float bright) {
    return vec4(min(front.rgb * bright + Spirit.rgb, 1.0) * (0.8 * front.a) + min(side.rgb * bright, 1.0) * (0.8 * side.a), front.a + side.a);
}
uniform vec4 GlassAt, GlassTurn, GlassFall;  // the one coloured window beside him, as in window_shaders.h
vec3 edged(vec3 lit) {
    if (GlassAt.w > 0.0) {
        float high = stands.z + stands.w * 1.65;
        vec2 way = stands.xy + GlassFall.xy * high - GlassAt.xy;
        vec2 at = vec2(dot(way, GlassTurn.xy), dot(way, GlassTurn.zw));
        if (high < GlassAt.z - at.y && all(lessThan(abs(at), GlassFall.zw))) {
            vec2 stone = jewel_in(at, GlassFall.zw);
            // His black outlines stay black.
            float much = GlassAt.w * past_jewel(at, GlassFall.zw, stone.y, 1.0) * smoothstep(0.06, 0.36, most(lit));
            lit += (1.0 - lit) * blossom(at, stone.x) * (0.50 * much);
        }
    }
    return lit + (1.0 - 0.6 * lit) * Edge * brow;
}
)";

// A block around it: a face towards the eye, one above it, and light that breaks at the edges.
constexpr const char* kIce = R"(
uniform vec4 Ice;       // its middle and half its size, from the middle of the feet. 0: none
uniform float Shown;    // how light the game draws this place. Its pictures know that already, but not what is painted around them
uniform vec2 Facing;    // the cosine and the sine of how far a card leans back to face the eye
bool ice_shape(vec2 on, out vec3 ice_normal, out vec3 ice_colour, out float ice_much) {
    const float kRound = 1.8, kTop = 4.0;
    on -= Ice.xy;
    // No edge of ice is quite straight, and frost grows from there.
    vec4 rough = noise(on / 46.0);
    vec2 over = abs(on) - Ice.zw + kRound + (rough.rg - 0.5) * 1.6;
    float far = length(max(over, 0.0)) + min(max(over.x, over.y), 0.0) - kRound, there = clamp(0.5 - far * 4.0, 0.0, 1.0);
    if (there <= 0.0) { ice_normal = vec3(0.0, 0.0, 1.0); ice_colour = vec3(0.0); ice_much = 0.0; return false; }
    float down = on.y + Ice.w + (rough.g - 0.5) * 1.2 + on.x * 0.03, top = smoothstep(kTop + 0.2, kTop - 0.2, down), ridge = smoothstep(0.7, 0.1, abs(down - kTop));
    float frost = smoothstep(-3.0 - 5.0 * rough.r, 0.0, far), vein = smoothstep(0.030, 0.0, abs(noise(on.yx / 74.0 + 0.3).r - 0.5));
    float glint = smoothstep(0.90, 0.97, sin((on.x + on.y * 0.7) * 0.42 + 0.8)) * (1.0 - top);
    vec2 corner = clamp(over / kRound, 0.0, 1.0) * sign(on);
    ice_normal = normalize(mix(vec3(corner.x, 1.0 - 0.5 * abs(corner.x), 0.25), vec3(corner.x * 0.5, 0.25, 1.0), top) + vec3(vein * 0.3 + (rough.g - 0.5) * 0.4));
    ice_colour = mix(vec3(0.22, 0.56, 0.88), vec3(0.84, 0.95, 1.0), clamp(frost * 0.75 + top * 0.40 + ridge * 0.7 + vein * 0.5 + glint * 0.5, 0.0, 1.0));
    ice_much = there * clamp(0.13 + 0.55 * frost + 0.26 * top + 0.40 * ridge + 0.25 * vein + 0.22 * glint, 0.0, 0.94);
    return true;
}
)";

// The same with one light for all of it, and nothing in the ice.
constexpr const char* kIcePlain = R"(
uniform vec4 Ice;
uniform float Shown;
vec4 in_ice(vec4 inside, vec2 on, vec3 light) {
    const float kEdge = 1.8, kTop = 4.0;
    on -= Ice.xy;
    vec2 over = abs(on) - Ice.zw + kEdge;
    float far = length(max(over, 0.0)) + min(max(over.x, over.y), 0.0) - kEdge, down = on.y + Ice.w - kTop;
    float frost = clamp(1.0 + far * 0.2, 0.0, 1.0), top = clamp(0.5 - down * 2.5, 0.0, 1.0), ridge = clamp(1.2 - abs(down) * 1.7, 0.0, 1.0);
    vec3 colour = mix(vec3(0.22, 0.56, 0.88), vec3(0.84, 0.95, 1.0), clamp(frost * 0.75 + top * 0.40 + ridge * 0.70, 0.0, 1.0));
    float much = clamp(0.5 - far * 4.0, 0.0, 1.0) * clamp(0.13 + 0.55 * frost + 0.26 * top + 0.40 * ridge, 0.0, 0.94);
    return vec4(mix(inside.rgb, shoulder(colour * light) * (0.8 * Shown), much), 1.0 - (1.0 - inside.a) * (1.0 - much));
}
)";

// With all light for every pixel.
constexpr const char* kCardFull = R"(
uniform sampler2D Shapes;  // the page with the slopes
uniform vec4 Matter;       // gloss, sharpness, metal, and how round its parts are (matter.h). Metal below -2: keeps its colours, and then the
                           // first is how bright
uniform vec4 Weave;        // its fine structures
uniform vec3 From;         // the middle of its feet on the page, and how many pixels of that are one of the game
uniform float Least;       // light that is there even in the dark
uniform float Limit;       // of light. One for all of him, or beside a lamp his dark side would become as light as the other one
uniform float Clear;       // how far light goes through
uniform float Floor;       // the height of the one below him. Above 0: he has all light
uniform float Own;         // 1: a figure of ours, whose planes have their light in steps (own_pictures.h)
#ifdef AROUND
uniform vec4 Turned;       // of a card that turns to its eye: the cosine less 1 and the sine, its middle, and how much more a pixel of it rises
#endif
uniform vec3 Returned[4];  // what comes back from around him (returned_light.h): for what is level, and what faces the east, the south and the west
const float kInShade = 0.25;  // so much darker a shadow makes him where no lamp lights him: one must not have to look for him
void main() {
    float below = under();
    look(below);
    if (front.a + side.a < 0.004 && Ice.z <= 0.0 && Wading.y <= 0.0) discard;
    if (Matter.z < -2.0) {
        gl_FragColor = as_drawn(Matter.x);
        return;
    }
    vec4 shape = texture2D(Shapes, v_vTexcoord);
    shape.b = mix(1.0, shape.b, Matter.w);
    vec2 slope = (shape.rg * 2.0 - 1.0) * Matter.w;
    float ahead = sqrt(max(1.0 - dot(slope, slope), 0.04)), edge = smoothstep(0.35, 0.80, length(slope)) * (1.0 - side.a);
    vec3 normal = normalize(vec3(slope.x, Facing.x * slope.y + Facing.y * ahead, Facing.x * ahead - Facing.y * slope.y));
    normal = normalize(mix(normal, vec3(Side.x * 0.4, 0.80, 0.05), side.a));
    vec2 where = stands.xy;
    float rises = 1.65;
#ifdef AROUND
    float before = max(normal.y, 0.0);
    normal.xy += Turned.xx * normal.xy + Turned.yy * vec2(-normal.y, normal.x);
    where += (stands.x - Turned.z) * Turned.xy;
    rises += Turned.w;
#endif
    // The sky is above, some of the main light has been thrown about, and what turns away from the eye lies closer to what is beside it.
    vec3 at = vec3(where, stands.z + stands.w * rises);
    float sun = Floor < 1.0 ? still_at(vec2(where.x, where.y - 1.0), max(at.z - Floor, 0.0)).x : 1.0, shady = kInShade * (1.0 - sun);
    find_kept(vec3(where, stands.z), max(at.z - Floor, 0.0));
    float open = (0.76 + 0.24 * smoothstep(0.0, 12.0, stands.w)) * mix(0.58, 1.12, clamp(normal.z, 0.0, 1.0)) * mix((0.80 + 0.20 * ahead) * (0.80 + 0.20 * shape.b), 0.95, side.a);
    open *= 0.80 + 0.34 * clamp(dot(normal, KeyFrom), -0.3, 1.0);
    vec3 made = mix(Matter.xyz, vec3(1.0, 0.72, 0.80), shape.a);
    float key = (1.0 - 0.75 * Shaded.x) * mix(min(open, 1.0), 1.0, 0.5) * moonlight(where), gloss = made.x * shape.b, sharpness = made.y;
    vec3 colour = faded(front.rgb);
    at.z = stands.z + stands.w;
    vec2 on = (v_vTexcoord / Canvas.xy - From.xy) / From.z;
    float grain = dot(grain_at(on / 64.0) - 0.5, Weave);
    // Whatever gets onto a figure changes these four here. Rain reaches first what looks up. It shines in a few places there: light all over him
    // would make his lines grey.
    float rain = Night.z * smoothstep(0.2, 0.9, normal.z);
    if (rain > 0.0) {
        soak(rain * 0.5, colour, gloss, sharpness);
        sharpness = mix(sharpness, 0.90, rain);
    }
    float wet = step(-90.0, below) * smoothstep(-4.0, -1.0, below);
    colour *= 1.0 - 0.40 * wet;
    gloss += 0.35 * wet;
    vec3 turned = normal * normal;
    thrown.rgb = Returned[0] * (turned.z * step(0.0, normal.z)) + (normal.x > 0.0 ? Returned[1] : Returned[3]) * turned.x + Returned[2] * (turned.y * step(0.0, normal.y));
#ifdef AROUND
    // What turns its dark side to an eye that goes around him is as light there as from the south (by_key).
    if (Turned.w != 0.0) thrown.rgb += Key * (KeyBack * (before - max(normal.y, 0.0)) * key) + (Returned[1] + Returned[3]) * (0.5 * turned.y * step(normal.y, 0.0));
#endif
    float usually = 1.0, glows = 0.0;
    if (Own > 0.0) {
        glows = smoothstep(0.86, 0.96, shape.a);
        made = mix(Matter.xyz, vec3(1.0, 0.72, 0.80), min(shape.a, 0.8) * (1.0 - glows));
        gloss = made.x * shape.b;
        edge = 0.0;
    }
    vec3 ice_normal = vec3(0.0, 0.0, 1.0), ice_colour = vec3(0.0);
    float ice_much = 0.0;
    bool has_ice = Ice.z > 0.0 && ice_shape(on, ice_normal, ice_colour, ice_much);
    vec3 saved_state = vec3(sunned, skyed, remains);
    vec3 main_dull = vec3(0.0), main_shine = vec3(0.0), main_by_lamps = vec3(0.0);
    vec3 wade_dull = vec3(0.0), ice_dull = vec3(0.0), ice_shine = vec3(0.0);
    float base_open = open * (1.0 - 0.25 * Shaded.x);
    for (int pass = 0; pass < 4; pass++) {
        if (pass == 0 && Own <= 0.0) continue;
        if (pass == 2 && Wading.y <= 0.0) continue;
        if (pass == 3 && !has_ice) break;
        // pass 0: what a plane has that looks up to the eye. The others have as much, or a step more or less.
        vec3 p_at = pass == 2 ? vec3(where, stands.z) : at;
        vec3 p_normal = pass == 0 ? normalize(vec3(0.0, Facing.y, Facing.x)) : pass == 1 ? normal : pass == 2 ? vec3(0.0, 0.0, 1.0) : ice_normal;
        float p_open = pass < 2 ? base_open : 1.0;
        float p_sharp = pass == 3 ? 0.86 : sharpness;
        float p_wrap = pass < 2 ? Clear : pass == 2 ? 0.35 : 0.6;
        light_up(p_at, p_normal, p_open, key, vec2(0.0), p_sharp, p_wrap);
        if (pass == 0) {
            usually = max(most(dull), 0.01);
            sunned = saved_state.x;
            skyed = saved_state.y;
            remains = saved_state.z;
        } else if (pass == 1) {
            main_dull = dull; main_shine = shine; main_by_lamps = by_lamps;
            if (Wading.y <= 0.0 && !has_ice) break;
        } else if (pass == 2) {
            wade_dull = dull;
            if (!has_ice) break;
        } else {
            ice_dull = dull; ice_shine = shine;
        }
    }
    dull = main_dull; shine = main_shine; by_lamps = main_by_lamps;
    if (Own > 0.0) {
        float now = max(most(dull), 0.01) / usually;
        dull *= mix(mix(0.66, 1.0, smoothstep(0.80, 0.83, now)), 1.22, smoothstep(1.07, 1.10, now)) / now;
    }
    // At night the clouds behind draw a thin line of light on top of whoever is wet: where there is nothing of him beside a place, further out.
    vec3 rim = vec3(0.0);
    if (Night.z > 0.0) {
        float last = 1.0 - texture2D(gm_BaseTexture, v_vTexcoord + slope * (1.6 * From.z / max(length(slope), 0.1)) * Canvas.xy).a;
        rim = Ambient * (0.34 * Night.z * Night.y * last * (1.0 - side.a) * smoothstep(0.45, 1.0, normal.z));
    }
#ifdef AROUND
    // Against the sun its light runs along the edge of him that is nearest to it.
    vec2 looks = vec2(Turned.y, -1.0 - Turned.x);
    float against = Turned.w != 0.0 ? smoothstep(0.1, 0.7, dot(looks, KeyFrom.xy)) * sun * key : 0.0;
    if (against > 0.0) {
        vec2 out_of = slope / max(length(slope), 0.1), to_sun = normalize(vec2(dot(KeyFrom.xy, vec2(-looks.y, looks.x)), -KeyFrom.z));
        float last = 1.0 - texture2D(gm_BaseTexture, v_vTexcoord + out_of * (1.4 * From.z) * Canvas.xy).a;
        rim += Key * (0.8 * against * last * (1.0 - side.a) * smoothstep(0.1, 0.9, dot(out_of, to_sun)));
    }
#endif
    // An edge towards a light catches more of it, and shows best what colour that has.
    vec3 reached = max(dull - around(open), 0.0) * edge;
    dull = (dull + reached) * (1.0 + grain * 1.5) + Least;
    // Where no lamp and no window reaches somebody he has the colour of the shade around him. But lava or a lamp must not hide the colours of who
    // stands in its light, and least of all a blade's. It tints what is white or grey of him: blue armour would be pink beside a torch.
    float shaded = smoothstep(0.55, 0.95, most(around(open)) / max(most(dull), 0.01));
    float known = smoothstep(0.1, 0.6, 1.0 - min(colour.r, min(colour.g, colour.b)) / max(most(colour), 0.01));
    dull = mix(dull, vec3(most(dull)), Grey.y * (1.0 - 0.5 * shaded));
    dull = max(dull, mix(vec3(mix(mix(0.88, 0.97, known), 0.50, shaded)), mix(vec3(0.84, 0.82, 0.76), vec3(0.95), known), made.z) * most(dull));
    // What is clear glows where it is thin, and there one sees a little of what is behind it.
    float thin = Clear * (1.0 - shape.b);
    colour *= 1.0 + 0.5 * thin;
    front.a *= 1.0 - 0.18 * Clear - 0.35 * thin;
    // Metal shows what is above it bright and the floor around it dark. As if seen from straight ahead, so that it stays the same wherever it goes.
    colour *= mix(1.0, mix(0.60, 1.40, smoothstep(-0.30, 0.60, 2.0 * ahead * normal.z - Facing.x)), made.z);
    // Where a lamp is very near two tones of one cloth would become the same white.
    vec3 light = dull * Limit;
    light /= 1.0 + 0.6 * max(mix(most(light), dot(light, vec3(0.30, 0.55, 0.15)), 0.7) - 1.1, 0.0);
    float left = 1.0 - shady * clamp(1.0 - most(by_lamps) / max(most(dull), 0.01), 0.0, 1.0);
    // A gleam has half of the colour that it lies on. White ones as wide as a shell or a dome would take that away.
    vec3 gleam = mix(mix(vec3(1.0), colour / max(most(colour), 0.06), 0.6), colour * 1.8, made.z);
    vec3 body = mix(kept(under_light(colour, light)), front.rgb, glows), bright = rim + reached * (0.20 * min(most(colour), 1.0)) + shine * gleam * (gloss * (1.0 + grain * 2.0) * Strength.y);
    bright = mix(bright, vec3(most(bright)), Grey.y);
    vec3 lit = (body + (1.0 - body * 0.5) * (1.0 - exp(-bright))) * front.a + kept(side.rgb * light) * side.a;
    gl_FragColor = vec4(edged(lit * left) * 0.8, front.a + side.a);
    if (Wading.y > 0.0) {
        gl_FragColor = wade(gl_FragColor, below, limited(wade_dull) * left) * through();
    }
    if (Ice.z > 0.0) {
        if (has_ice) {
            vec3 ice_lit = (shoulder(ice_colour * limited(ice_dull)) + (1.0 - exp(-ice_shine * Strength.y))) * Shown;
            gl_FragColor = vec4(mix(gl_FragColor.rgb, ice_lit * 0.8, ice_much), 1.0 - (1.0 - gl_FragColor.a) * (1.0 - ice_much));
        }
        gl_FragColor *= through();
    }
    gl_FragColor.rgb *= 1.0 - Shaded.y;
}
)";

// The main light and the strongest lamp come from their sides, everything else from everywhere. In the smallest quality all of it does.
constexpr const char* kCardPlain = R"(
uniform vec4 FigureLight;  // and how bright it is if it keeps its colours, or else 0
uniform vec3 From;         // as above
uniform vec2 Under;        // so bright something leaves its feet and its head that is in the way of the light
#ifndef SMALL
uniform sampler2D Shapes;
uniform vec3 FigureKey, FigureLamp;
uniform vec3 KeyWay, LampWay;  // towards both, across and down the card and ahead of it
#endif
void main() {
    float below = under();
    look(below);
    if (Spirit.w > 0.0) {
        gl_FragColor = as_drawn(FigureLight.a);
        return;
    }
    front.rgb = faded(front.rgb) * (1.0 - 0.40 * step(-90.0, below) * smoothstep(-4.0, -1.0, below));
    float open = 0.76 + 0.24 * smoothstep(0.0, 12.0, stands.w);
#ifdef SMALL
    vec3 light = FigureLight.rgb * open;
#else
    vec4 shape = texture2D(Shapes, v_vTexcoord);
    vec3 normal = vec3(shape.rg * 2.0 - 1.0, 0.0);
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.04));
    normal = mix(normal, vec3(0.0, 0.9, 0.3), side.a);
    open *= mix(0.80 + 0.20 * shape.b, 0.85, side.a);
    vec3 light = FigureLight.rgb * open + FigureKey * max(dot(normal, KeyWay), 0.0) + FigureLamp * (max(dot(normal, LampWay) + 0.25, 0.0) * 0.64 + 0.2);
#endif
    light = mix(light, vec3(most(light)), Grey.y);
    light = max(FigureLight.a > 0.0 ? vec3(FigureLight.a) : light, 0.80 * most(light));
    vec3 lit = kept(under_light(front.rgb, light)) * front.a + kept(side.rgb * light) * side.a;
    float left = mix(Under.x, Under.y, min(stands.w / 22.0, 1.0));
    gl_FragColor = vec4(edged(lit * left) * (0.8 - 0.8 * Shaded.y), front.a + side.a);
    if (Wading.y > 0.0) gl_FragColor = wade(gl_FragColor, below, light * left) * through();
    if (Ice.z > 0.0) gl_FragColor = in_ice(gl_FragColor, (v_vTexcoord / Canvas.xy - From.xy) / From.z, light) * through();
}
)";

}  // namespace beyond
