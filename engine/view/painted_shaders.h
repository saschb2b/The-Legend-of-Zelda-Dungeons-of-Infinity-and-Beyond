// The shader of what one can take, open or break (docs/DIRECTION.md): a round clean body, painted as the game's drawing of it is, in clear fields with hard edges, with
// a thin dark line around it and one white gleam that is always the same. So far that is the clay pots (pots.h).
//
// It works out all of that from two numbers for each place: how many eighths around the pot it is, and how far along its line (PotLine). So an edge is as sharp as a pixel
// of the screen however near somebody stands, and no picture is asked. The light that falls on the pot comes to all of it from one side, and lies on it in three steps.
#pragma once

namespace beyond {

// What a corner says beside its place and the way that it faces: what of a pot it is, and how much of its light is left, from 0 to 63.
struct PaintedPart {
    enum Kind : int { kWall, kRaw };  // Raw clay is where it has broken, and the inner side of its pieces.
    static constexpr int alpha(Kind kind, int light = 63) { return kind + 4 * light; }
};

constexpr const char* kPaintedVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;        // the way that it faces, and PaintedPart
attribute vec2 in_TextureCoord;  // the eighth, and the place on its line
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;    // as in kBodyCorner: where something stands whose corners start at 0, and how it is turned
uniform vec4 Tumbled;
uniform vec3 Middle;    // of that, from there
uniform float Phase;    // so many eighths its own first one is turned away from the south
uniform vec2 Shaded;    // as in kBodyVertex
uniform float Own;
uniform vec4 Kept[2];   // how much of the light of each lamp something keeps from it
uniform vec3 Pixels;    // half the width of the picture in pixels, how many of those its dark line is wide, and at least
varying vec4 on;        // those two numbers, how many eighths it is from the middle of the gleam, and how much light is left. Below 0: that of raw clay
varying vec3 light;     // all that falls on it
varying vec3 white;     // and what of it is in the gleam
varying vec3 faces;     // how much it faces that light, and the eye. How wide the line is there, in pixels of the game
vec3 turned_over(vec4 turn, vec3 way) { return way + 2.0 * cross(turn.xyz, cross(turn.xyz, way) + turn.w * way); }
const vec3 kGrey = vec3(0.30, 0.59, 0.11);
vec3 lamps = vec3(0.0), of_lamps = vec3(0.0), way = vec3(0.0);
void add_lamp(vec4 lamp, vec4 colour, float kept, vec3 at) {
    if (colour.a <= 0.0) return;
    vec3 to = lamp.xyz - at;
    float far = max(length(to), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    vec3 gives = colour.rgb * (part * part);
    lamps += gives;
    gives *= 1.0 - kept;
    of_lamps += gives * 0.86;
    way += to * (dot(gives, kGrey) * step(0.75, colour.a) / far);
}
void main() {
    vec3 stands = turned_over(Tumbled, in_Position) + Stands, facing = turned_over(Tumbled, in_Colour.rgb * 2.0 - 1.0);
    vec3 middle = Stands == vec3(0.0) ? stands : Stands + turned_over(Tumbled, Middle);
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
    // From where the game draws the light on everything: above, a little from the left and from before it. A lamp pulls that to its side.
    const vec3 kDrawn = vec3(-0.50, 0.30, 0.81);
    float open = 0.92 * (1.0 - 0.25 * Shaded.x) * max(Own, 1.0), key = 0.0;
    if (room_is_lit() > 0.0) key = 0.95 * (1.0 - 0.75 * Shaded.x) * moonlight(middle.xy);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i], LampColour[i], Kept[0][i], middle);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i + 4], LampColour[i + 4], Kept[1][i], middle);
    vec3 of_key = key_there() * (by_key(kDrawn) * key), air = around(open);
    way = normalize(way + kDrawn * (0.10 + 0.8 * dot(air + of_key, kGrey)));
    // In the darkest corner one still sees what it is.
    const float kLeastThere = 0.17;
    vec3 there = max(shown_high(middle, vec3(0.0, 0.0, 1.0)), vec3(kLeastThere));
    light = limited(with_lamps(air + of_key, of_lamps, lamps) + FromGround * 0.10 + least_on(kDrawn));
    // It has the light of its room, but half of its colour and a little more of it than a wall: so gold is gold everywhere, and one sees it first.
    light = mix(light, vec3(dot(light, kGrey)), 0.5) * ((1.0 - Shaded.y) * 1.22 * there);
    white = mix(light, vec3(brightest(light)), 0.5) * 1.05 + 0.10;
    vec3 to_eye = EyeAt - middle, own_eye = turned_over(vec4(-Tumbled.xyz, Tumbled.w), to_eye);
    float part = floor(in_Colour.a * 255.0 + 0.5), left = floor(part / 4.0) / 63.0;
    // A little to the left of its middle, as the game draws it
    const float kEighths = 1.2732395, kAside = 0.44;
    float eighth = atan(own_eye.x, own_eye.y + 0.0001) * kEighths - kAside;
    on = vec4(in_TextureCoord.x - Phase, in_TextureCoord.y, in_TextureCoord.x - eighth, part - 4.0 * floor(part / 4.0) > 0.5 ? -max(left, 0.01) : left);
    float many = length(vec3(gm_Matrices[4][0][0], gm_Matrices[4][1][0], gm_Matrices[4][2][0])) * Pixels.x / max(gl_Position.w, 1.0);
    // The hole begins on the inner half of its lip, and nearer to the eye than its middle. There is no line.
    float at_hole = step(NECK_AT, in_TextureCoord.y) * smoothstep(0.0, 0.5, in_Colour.b * 2.0 - 1.0) * smoothstep(-0.1, 0.35, dot(in_Colour.rg * 2.0 - 1.0, normalize(own_eye.xy + vec2(0.0001))));
    at_hole = max(at_hole, smoothstep(LIP_TOP - 0.3, LIP_TOP + 0.4, in_TextureCoord.y));
    faces = vec3(dot(facing, way), dot(facing, normalize(to_eye)), max(min(Pixels.y / many, 0.35), Pixels.z / many) * (1.0 - 3.0 * at_hole));
}
)";

constexpr const char* kPaintedFragment = R"(
varying vec4 on;
varying vec3 light;
varying vec3 white;
varying vec3 faces;
#ifdef GL_OES_standard_derivatives
#define A_PIXEL(value) max(fwidth(value), 0.0001)
#else
#define A_PIXEL(value) 0.2
#endif
// How much of a pixel lies beyond an edge, where `far` is 0. And how much of it a line has that is so wide.
float beyond(float far, float pixel) { return clamp(far / pixel + 0.5, 0.0, 1.0); }
float line(float far, float half_wide, float pixel) { return clamp(min((half_wide - abs(far)) / pixel + 0.5, 2.0 * half_wide / pixel), 0.0, 1.0); }
void main() {
    const vec3 kGold = vec3(0.863, 0.643, 0.165), kNeck = vec3(0.184, 0.110, 0.118), kBelt = vec3(0.733, 0.518, 0.314), kBelly = vec3(0.518, 0.224, 0.227);
    const vec3 kInside = vec3(0.298, 0.188, 0.173), kGleam = vec3(0.965, 0.925, 0.847), kLine = vec3(0.110, 0.071, 0.078), kRaw = vec3(0.647, 0.404, 0.290);
    const float kWide = 4.4;  // an eighth of it at the ends of its teeth, in pixels of the game
    float high = on.y, pixel = A_PIXEL(high);
    // Three fifths of each eighth are a tooth.
    float belt = max(high - GAPS_END, min((0.3 - abs(fract(on.x) - 0.5)) * kWide, high - TEETH_END)), thin = A_PIXEL(belt);
    vec3 colour = mix(kBelly, kBelt, beyond(belt, thin));
    colour = mix(colour, kLine, line(belt, 0.09, thin));
    vec3 lit = light * (0.60 + 0.27 * smoothstep(-0.10, 0.02, faces.x) + 0.21 * smoothstep(0.44, 0.54, faces.x));
    // The gleam is a sign and no light in a mirror, so it has none of those steps.
    float aside = mod(on.z + 4.0, 8.0) - 4.0;
    vec2 square = vec2(0.27 - abs(aside), 0.80 - abs(high - GLEAM_AT));
    float gleams = beyond(square.x, A_PIXEL(square.x)) * beyond(square.y, pixel);
    colour = mix(colour, kNeck, beyond(high - BELT_ENDS, pixel));
    colour = mix(colour, kGold, beyond(high - LIP_BEGINS, pixel));
    float inside = beyond(high - LIP_ENDS, pixel);
    colour = mix(colour, kInside * (1.0 - beyond(high - HOLE_BEGINS, pixel)), inside);
    if (on.w < 0.0) colour = kRaw, gleams = 0.0;
    colour = mix(colour * lit, kGleam * white, gleams);
    // Where it turns away from the eye is its line. So round is the ball, and so round the ring of its lip.
    float turns = max(faces.y, 0.0), round = high > NECK_AT ? 1.3 : 5.6, rim = round * (1.0 - sqrt(1.0 - min(turns * turns, 1.0)));
    colour = mix(kLine * light, colour, max(beyond(rim - faces.z, A_PIXEL(rim)), max(inside, step(on.w, 0.0))));
    gl_FragColor = shown(shoulder(colour * abs(on.w)), 1.0);
}
)";

}  // namespace beyond
