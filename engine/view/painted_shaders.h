// The shader of what one can take, open or break (docs/DIRECTION.md): a round clean body, painted as the game's drawing of it is, in clear fields with hard edges, with
// a thin dark line around it and one white gleam that is always the same. So far that is the clay pots (pots.h).
//
// It works out all of that from two numbers for each place: how many eighths around the pot it is, and how far along its line (PotLine). So an edge is as sharp as a pixel
// of the screen however near somebody stands, and no picture is asked. The light that falls on the pot comes to all of it from one side, and lies on it in three steps.
//
// Its dark line needs no body of its own: what of the pot is near to its outline is moved to just outside of that, and all beyond it is the line.
#pragma once

namespace beyond {

// What a corner says beside its place and the way that it faces: what of a pot it is, and how much of its light is left, from 0 to 63.
struct PaintedPart {
    enum Kind : int { kWall, kRaw, kPiece, kLine };  // Raw clay is where it has broken, and the inner side of its pieces. Those have no gleam, and their line is a body of its own.
    static constexpr int kWhole = 63, kFewRows = 62;  // A wall has all of its light. Where it has few rows of faces, more of them are moved to its outline.
    static constexpr int alpha(Kind kind, int light = kWhole) { return kind + 4 * light; }
};

constexpr const char* kPaintedVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;        // the way that it faces, and PaintedPart
attribute vec2 in_TextureCoord;  // the eighth, and the place on its line
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;    // as in kBodyCorner: where something stands whose corners start at 0, and how it is turned
uniform vec4 Tumbled;
uniform vec3 Middle;    // of that, from there
uniform vec2 Phase;     // how many eighths it is turned away from the south, and how much of its foot is in a hat
uniform vec2 Shaded;    // as in kBodyVertex
uniform vec3 PotBall;
uniform vec4 PotRing;
uniform float Own;
uniform vec4 Kept[2];   // how much of the light of each lamp a wall keeps from it
uniform vec3 Pixels;    // half the width of the picture in pixels, how many of those its dark line is wide, and at least
varying vec4 on;        // those two numbers, how many eighths it is from the middle of the gleam, and how much light is left. Below 0: that of raw clay
varying vec3 light;     // all that falls on it
varying vec3 white;     // and what of it is in the gleam
varying vec2 faces;     // how much it faces that light, and how far inside of its outline it is, in pixels of the game. Below 0 is its line.
vec3 turned_over(vec4 turn, vec3 way) { return way + 2.0 * cross(turn.xyz, cross(turn.xyz, way) + turn.w * way); }
const vec3 kGrey = vec3(0.30, 0.59, 0.11);
vec3 lamps = vec3(0.0), way = vec3(0.0);
void add_lamp(vec4 lamp, vec4 colour, float kept, vec3 at) {
    if (colour.a <= 0.0) return;
    vec3 to = lamp.xyz - at;
    float far = max(length(to), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    vec3 gives = colour.rgb * (part * part * (1.0 - kept));
    lamps += gives;
    way += to * (0.86 * dot(gives, kGrey) * step(0.75, colour.a) / far);
}
// The way from a corner to its outline as that eye sees it, and the one that leads out of it there. The ball is an egg, and the lip is a ring.
vec3 to_outline(vec3 from, float high, vec3 eye, out vec3 leads) {
    if (high > NECK_AT) {
        vec2 aside = from.xy / max(length(from.xy), 0.01);
        float away = dot(aside, eye.xy);
        vec2 over = normalize(vec2(max(abs(eye.z), 0.05), eye.z < 0.0 ? away : -away)), ring = over * PotRing.zw;
        ring = PotRing.xy + ring / sqrt(dot(ring, over));
        leads = vec3(aside * over.x, over.y);
        return vec3(aside * ring.x, ring.y) - from;
    }
    vec3 as_ball = vec3(1.0, 1.0, PotBall.z), along = normalize(eye * as_ball), place = (from - vec3(0.0, 0.0, PotBall.x)) * as_ball;
    vec3 off = place - along * dot(place, along), to = off * (PotBall.y / max(length(off), 0.01) - 1.0) / as_ball;
    leads = normalize(off * as_ball);
    return to * (from.z + to.z < 0.0 ? from.z / -to.z : 1.0);  // It ends at its foot.
}
void main() {
    float part = floor(in_Colour.a * 255.0 + 0.5), left = floor(part / 4.0) / 63.0, kind = part - 252.0 * left, high = in_TextureCoord.y;
    vec3 place = in_Position, front = in_Colour.rgb * 2.0 - 1.0, middle = Stands == vec3(0.0) ? place : Stands + turned_over(Tumbled, Middle);
    vec3 to_eye = EyeAt - middle, own_eye = normalize(turned_over(vec4(-Tumbled.xyz, Tumbled.w), to_eye));
    // How many pixels one of the game is wide there, and how wide the line
    float far = dot(vec4(gm_Matrices[4][0][3], gm_Matrices[4][1][3], gm_Matrices[4][2][3], gm_Matrices[4][3][3]), vec4(middle, 1.0));
    float many = length(vec3(gm_Matrices[4][0][0], gm_Matrices[4][1][0], gm_Matrices[4][2][0])) * Pixels.x / max(far, 1.0), wide = max(min(Pixels.y / many, 0.35), Pixels.z / many);
    float inside = 9.0;
    if (kind < 0.5) {
        vec3 from = vec3(place.xy - Middle.xy, place.z), leads, to = to_outline(from, high, own_eye, leads);
        float few = step(left, 0.99), near = smoothstep(0.83 - 0.16 * few, 0.94 - 0.13 * few, dot(front, leads)) * step(0.45, abs(high - NECK_AT + 0.45));
        vec3 moves = (to + leads * wide) * near;
        place += moves;
        inside = dot(to - moves, leads);
        if (Phase.y > 0.0) {
            place.z = max(place.z, Phase.y);
            inside = min(inside, place.z - Phase.y - wide);
        }
        // The ring of its lip is small. So that one sees from above how round it is, it leans outwards for the light.
        front = normalize(front + vec3(from.xy * (0.45 * step(NECK_AT, high) / max(length(from.xy), 0.01)), 0.0));
    }
    vec3 stands = turned_over(Tumbled, place) + Stands, facing = turned_over(Tumbled, front);
    if (kind > 2.5) {
        vec3 towards = normalize(to_eye), aside = facing - towards * dot(facing, towards);
        stands += aside * (wide / max(length(aside), 0.3));
    }
    gl_Position = gm_Matrices[4] * vec4(stands, 1.0);
    // From where the game draws the light on everything: above, a little from the left and from before it. A lamp pulls that to its side.
    const vec3 kDrawn = vec3(-0.50, 0.30, 0.81);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i], LampColour[i], Kept[0][i], middle);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i + 4], LampColour[i + 4], Kept[1][i], middle);
    vec3 of_key = room_is_lit() > 0.0 ? key_there() * (0.95 * by_key(kDrawn)) : vec3(0.0), air = around(0.92 * max(Own, 1.0));
    float of_air = dot(air, kGrey), by_sun = dot(of_key, kGrey), of_lamps = 0.86 * dot(lamps, kGrey);
    way = normalize(way + kDrawn * (0.10 + 0.8 * (of_air + by_sun)));
    // What one can use never drowns: the shade of a wall takes a fifth of its light at most, and nothing of its colour. But a room that the game keeps dark hides it, too.
    float reaches = of_air * (1.0 - 0.25 * Shaded.x) + by_sun * ((1.0 - 0.75 * Shaded.x) * moonlight(middle.xy)) + of_lamps;
    float unshaded = max(reaches / max(of_air + by_sun + of_lamps, 0.01) * (1.0 - Shaded.y), 0.8 * room_is_lit());
    vec3 there = shown_high(middle, vec3(0.0, 0.0, 1.0));
    light = limited(with_lamps(air + of_key, lamps * 0.86, lamps) + FromGround * 0.10 + least_on(kDrawn));
    // It has the light of its room, but only a fifth of its colour and a little more of it than a wall: so gold is gold everywhere, and one sees it first. Beyond all lamps
    // of a dark room it has less of it than a wall, and one only guesses the round of its lip.
    light = mix(light, vec3(dot(light, kGrey)), 0.8) * (unshaded * mix(0.7, 1.3, smoothstep(0.05, 0.30, brightest(there))) * there);
    white = mix(light, vec3(brightest(light)), 0.5) * 1.05 + 0.10 * brightest(there);
    // A little to the left of its middle, as the game draws it
    const float kEighths = 1.2732395, kAside = 0.44;
    float eighth = atan(own_eye.x, own_eye.y + 0.0001) * kEighths - kAside;
    on = vec4(in_TextureCoord.x - Phase.x, high, kind > 0.5 ? 4.0 : in_TextureCoord.x - eighth, kind > 0.5 && kind < 1.5 ? -max(left, 0.01) : left);
    faces = vec2(dot(facing, way), inside);
}
)";

constexpr const char* kPaintedFragment = R"(
varying vec4 on;
varying vec3 light;
varying vec3 white;
varying vec2 faces;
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
    float lip = step(NECK_AT, high);
    float lit = 0.555 + 0.25 * smoothstep(0.02, 0.18, faces.x - 0.10 * lip) + 0.195 * smoothstep(0.44, 0.58, faces.x - 0.06 * lip);
    // The gleam is a sign and no light in a mirror, so it has none of those steps.
    float aside = mod(on.z + 4.0, 8.0) - 4.0;
    vec2 square = vec2(0.27 - abs(aside), 0.80 - abs(high - GLEAM_AT));
    float gleams = beyond(square.x, A_PIXEL(square.x)) * beyond(square.y, pixel);
    colour = mix(colour, kNeck, beyond(high - BELT_ENDS, pixel));
    colour = mix(colour, kGold, beyond(high - LIP_BEGINS, pixel));
    float inside = beyond(high - LIP_ENDS, pixel);
    colour = mix(colour, kInside * (1.0 - beyond(high - HOLE_BEGINS, pixel)), inside);
    gleams *= smoothstep(0.08, 0.32, white.g);  // It is light, and there is none of it in the dark.
    if (on.w < 0.0) colour = kRaw, gleams = 0.0;
    colour = mix(colour * light * 1.08, kGleam * white, gleams);
    colour = mix(kLine * light, colour, max(beyond(faces.y, A_PIXEL(faces.y)), max(inside, step(on.w, 0.0))));
    // Bright gold stays gold: a limit for each colour alone takes red from it first, and what is left of it is green. One for all of them leaves it as orange as a fruit.
    // The steps come after that, or they would be nearly the same where it is bright.
    colour *= abs(on.w);
    float most = max(max(colour.r, max(colour.g, colour.b)), 0.001);
    lit = mix(lit, 1.0, gleams);
    // What has less light is a little warmer, as a painter does it. Gold would be as green as olives there.
    gl_FragColor = shown(mix(shoulder(colour), colour * (shoulder(vec3(most)).r / most), 0.65) * lit * mix(vec3(1.0, 0.86, 0.74), vec3(1.0), lit), 1.0);
}
)";

}  // namespace beyond
