// The shaders of the pool table as one sees it from near (pool_drawing.h): one for all that lies flat on it, from its cloth to a stroke of chalk, and one for what is round, the balls and the cues.
//
// They paint from numbers alone, so that every edge is as sharp as a pixel of the screen however near the picture goes. Over the table hangs a lamp of its own. What that gives is worked out
// here for each pixel, and the room only adds what is left of its light.
#pragma once

namespace beyond {

// What a corner is of: four times this number, and which corner. The first ones lie flat.
struct PoolPart {
    enum Flat : int { kCloth, kShade, kLongShade, kGlowBelow, kAim, kAimRing, kHole, kHollow, kInlay, kChalk, kRack, kRackShade, kBoard, kPlate };
    enum Round : int { kBall, kCueStick = 6, kStar = 10 };  // six kinds of balls (PoolGame::Ball::looks), and four of cues
};

constexpr const char* kPoolLight = R"(
uniform vec4 Cloth;  // the middle of the cloth in the room, and how high the lamp hangs over that
uniform vec3 Lamp;   // its light
vec3 lamps = vec3(0.0);
void add_lamp(vec4 lamp, vec4 colour, vec3 at) {
    vec2 off = lamp.xy - Cloth.xy;
    if (colour.a <= 0.0 || dot(off, off) < 9.0) return;  // The one over the table is worked out by itself.
    float near = length(lamp.xyz - at) * lamp.w, part = max(1.0 - near * near, 0.0);
    lamps += colour.rgb * (part * part);
}
vec3 of_the_room(vec3 at) {
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i], LampColour[i], at);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i + 4], LampColour[i + 4], at);
    vec3 of_key = room_is_lit() > 0.0 ? key_there() * (0.9 * by_key(vec3(0.0, 0.0, 1.0))) : vec3(0.0);
    return limited(with_lamps(around(0.92) + of_key, lamps * 0.8, lamps));
}
)";

constexpr const char* kPoolFlatVertex = R"(
attribute vec3 in_Position;      // in the room
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;  // PoolPart, and a number of its own
uniform mat4 gm_Matrices[5];
varying vec4 on;     // where in it, from -1 to 1 to the east and to the south, its own number, and what it is
varying vec4 paint;
varying vec2 place;  // from the middle of the cloth
varying vec3 room;   // the light of the room there
void main() {
    float which = floor(in_TextureCoord.x * 0.25 + 0.01), corner = in_TextureCoord.x - 4.0 * which;
    on = vec4(corner > 0.5 && corner < 2.5 ? 1.0 : -1.0, corner > 1.5 ? 1.0 : -1.0, in_TextureCoord.y, which);
    paint = in_Colour;
    place = in_Position.xy - Cloth.xy;
    room = of_the_room(in_Position);
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
}
)";

// Where a pixel of it shows the lamp, and what the lamp gives there. `Seen` is as wide as a pixel of the scene, in pixels of the game.
constexpr const char* kPoolShine = R"(
uniform vec4 Cloth;
uniform vec3 Lamp;
uniform float Seen;
const vec3 kEye = vec3(0.0, 0.559, 0.829);
float edge(float far, float pixel) { return clamp(far / pixel + 0.5, 0.0, 1.0); }
float lamp_in(vec3 normal, vec3 to_lamp) { return dot(2.0 * dot(normal, kEye) * normal - kEye, to_lamp); }
// Polished metal is as dark as what it shows beside the lamp, and has its own colour in all of that.
vec3 as_metal(vec3 colour, vec3 normal, vec3 to_lamp, vec3 light, vec3 room) {
    float shows = lamp_in(normal, to_lamp);
    return colour * (room * (0.35 + 0.35 * normal.z) + light * (0.16 + 0.34 * max(dot(normal, to_lamp), 0.0) + 0.75 * smoothstep(0.30, 0.90, shows))) + (0.35 + 0.65 * colour) * light * (0.75 * smoothstep(0.90, 0.96, shows));
}
)";

constexpr const char* kPoolFlatFragment = R"(
varying vec4 on;
varying vec4 paint;
varying vec2 place;
varying vec3 room;
void main() {
    float kind = on.w, far = length(on.xy), there = paint.a;
    float beside = dot(place, place) / (Cloth.w * Cloth.w), falls = 1.0 / (1.0 + beside);
    vec3 to_lamp = normalize(vec3(-place, Cloth.w)), lit = room + Lamp * (1.12 * falls * falls * falls), colour = paint.rgb;
    if (kind < 0.5) {
        // Its nap lies in one direction, and where hands have gone over it a little is brushed the other way.
        vec2 off = vec2(9.5, 14.5) - abs(place);
#ifndef SMALL
        vec2 fine = noise(place * vec2(0.62, 0.21)).rg, broad = noise(place * 0.021 + 0.37).rg;
        colour *= 0.95 + 0.15 * (fine.r - 0.5) + 0.07 * (fine.g - 0.5) + 0.20 * (broad.g - 0.5);
#endif
        // Below the cushions there is a line of shade, and in their corners a little more of it.
        vec2 shade = exp(-max(off, 0.0) * 1.35);
        colour *= (1.0 - 0.50 * shade.x) * (1.0 - 0.50 * shade.y);
        // The spot on which the first ball of the rack stands
        vec2 spot = place - vec2(0.0, -4.9);
        colour = mix(colour, vec3(0.34, 0.42, 0.34), 0.55 * edge(0.24 - length(spot), Seen));
    } else if (kind < 1.5) {
        colour = vec3(0.0);
        there *= 1.0 - smoothstep(0.25, 1.0, far);
    } else if (kind < 2.5) {
        // Of a cue: the higher over the cloth it is the softer
        float soft = mix(0.25, 1.0, clamp(on.z, 0.0, 1.0)), across = abs(on.y);
        colour = vec3(0.0);
        there *= (1.0 - smoothstep(0.55 - 0.5 * soft, 0.55 + 0.45 * soft, across)) * (1.0 - 0.65 * on.z) * smoothstep(-0.02, 0.03, on.z) * (1.0 - smoothstep(0.85, 1.0, on.z));
    } else if (kind < 3.5) {
        // It adds light, so the cloth shows through.
        float ring = 1.0 - smoothstep(0.0, 0.34, abs(far - 0.60)), glow = 1.0 - smoothstep(0.35, 1.0, far), much = there * (0.17 * ring * ring + 0.15 * glow);
        gl_FragColor = vec4(colour * (much * (1.0 + 0.7 * on.z)), 2.4 * much * on.z);  // what is not green takes some of that away
        return;
    } else if (kind < 4.5) {
        there *= (1.0 - smoothstep(0.35, 1.0, abs(on.y))) * (0.45 + 0.55 * step(0.42, fract(on.z * 0.55)));
        lit = vec3(1.0);
    } else if (kind < 5.5) {
        there *= edge(0.075 - abs(far - 0.84), Seen / 1.25);
        lit = vec3(1.0);
    } else if (kind < 6.5) {
        // A hole, its lining of leather, and a ring of brass around it that is open to the cloth. `paint` has the way that it opens.
        const float kHole = 1.85, kRing = 0.29;
        vec2 from = on.xy * 3.0, opens = paint.rg * 2.0 - 1.0;
        float out_there = length(from), across = (out_there - kHole - kRing) / kRing;
        vec2 way = from / max(out_there, 0.01);
        float mouth = dot(way, opens), closed = edge((on.z - mouth) * out_there, Seen);
        // One sees the wall of it on the far side from the eye, and light only comes in from over the table.
        float wall = smoothstep(0.45, 1.0, out_there / kHole) * max(dot(way, vec2(0.0, -0.8) - opens * 0.6), 0.0);
        vec3 inside = vec3(0.012, 0.009, 0.010) + vec3(0.23, 0.125, 0.075) * wall * wall * lit;
        vec3 normal = normalize(vec3(way * across, sqrt(max(1.0 - across * across, 0.0)) + 0.05));
        vec3 brass = as_metal(vec3(0.86, 0.60, 0.24), normal, to_lamp, Lamp * falls, room);
        // The ring lies on its shade, and in the ring is the hole.
        float shade = (1.0 - smoothstep(0.0, 0.55, out_there - kHole - 2.0 * kRing)) * closed * 0.45;
        vec4 all = mix(vec4(0.0, 0.0, 0.0, shade), shown(shoulder(inside), 1.0), edge(kHole - out_there + 0.12, Seen));
        gl_FragColor = mix(all, shown(shoulder(brass), 1.0), edge((1.0 - abs(across)) * kRing, Seen) * closed);
        return;
    } else if (kind < 7.5) {
        // A hollow in the wood for one ball, with a rim in the colour of whose it is
        float rim = edge(0.10 - abs(far - 0.86), Seen / 1.35), deep = edge(0.80 - far, Seen / 1.35);
        colour = mix(vec3(0.045, 0.022, 0.015) * (0.6 + 0.8 * smoothstep(-0.5, 0.8, on.y)), colour, rim);
        there *= max(rim, deep);
    } else if (kind < 8.5) {
        // Mother-of-pearl, let into the wood
        float far_off = abs(on.x) * 1.5 + abs(on.y);
        colour = mix(colour, vec3(0.62, 0.86, 0.80), 0.35 * smoothstep(-0.8, 0.9, on.x + on.y));
        there *= edge((0.95 - far_off) * 0.55, Seen);
    } else if (kind > 12.5) {
        // Steel around a hole up to the edge of the table, brushed, with a rivet in each corner. `paint` has the way to the cloth, and `at` is below 0 towards the edge.
        const float kEdge = 0.32, kRivet = 0.38;
        vec2 from = on.xy * 3.9, way = sign(floor(paint.rg * 4.0 - 1.5));
        bool is_middle = way.y == 0.0;
        if (is_middle) way.y = sign(from.y);
        vec2 at = from * way, first = at + (is_middle ? vec2(3.15, 9.0) : vec2(3.65)), last = (is_middle ? vec2(0.0, 3.3) : vec2(2.4)) - at;
        float inside = min(min(first.x, last.x), min(first.y, last.y));
        if (!is_middle) inside = min(inside, max(-at.x, -at.y));
        vec2 lean = smoothstep(vec2(0.0), vec2(kEdge), first) - smoothstep(vec2(0.0), vec2(kEdge), last);
        vec2 along = is_middle ? vec2(0.0, 1.0) : vec2(way.x, -way.y) * 0.7071;
        float streaks = noise(vec2(dot(from, along) * 0.024, dot(from, vec2(along.y, -along.x)) * 0.62) + way * 0.29).r - 0.5;
        vec2 off = (at - (is_middle ? vec2(-2.52, 2.68) : at.x + at.y < -2.2 ? vec2(-2.98) : at.x > at.y ? vec2(1.74, -2.98) : vec2(-2.98, 1.74))) / kRivet;
        float rivet = length(off), is_rivet = edge((1.0 - rivet) * kRivet, Seen);
        vec3 normal = normalize(vec3(mix(lean, off * 1.1, is_rivet) * way, 1.0)), light = Lamp * falls;
        colour = vec3(0.50, 0.545, 0.64) * (1.0 + 0.26 * streaks * (1.0 - is_rivet)) * (1.0 - 0.5 * (1.0 - is_rivet) * (1.0 - smoothstep(1.0, 1.6, rivet)));
        colour = colour * (room * (0.40 + 0.35 * normal.z) + light * (0.22 + 0.66 * max(dot(normal, to_lamp), 0.0))) + light * (0.26 * smoothstep(0.40, 1.0, lamp_in(normal, to_lamp) + 0.25 * streaks));
        lit = vec3(1.0);
        there *= edge(inside, Seen);
    } else if (kind > 11.5) {
        // The wood around the cloth, planed, stained and polished. Its outer edge is rounded, so that shows the lamp somewhere else. `on.z` is 1 for what runs from north to south.
        bool is_side = on.z > 0.5;
        float outwards = is_side ? sign(place.x) : sign(place.y), across = (is_side ? on.x : on.y) * outwards, bow = 1.1 * smoothstep(0.55, 1.0, across) - 0.45 * (1.0 - smoothstep(-1.0, -0.84, across));
        vec3 normal = normalize(vec3((is_side ? vec2(outwards, 0.0) : vec2(0.0, outwards)) * bow, 1.0)), light = Lamp * falls;
#ifndef SMALL
        vec2 at = is_side ? place.yx : place;
        colour *= 1.0 + 1.7 * (grain_at(at / 30.0).g - 0.5) + 0.5 * (noise(at * vec2(0.022, 0.55)).r - 0.5);
#endif
        float shows = lamp_in(normal, to_lamp);
        colour = colour * (room * (0.50 + 0.40 * normal.z) + light * (0.16 + 0.84 * max(dot(normal, to_lamp), 0.0))) + light * (0.05 * smoothstep(0.50, 0.95, shows) + 0.13 * smoothstep(0.93, 0.99, shows));
        lit = vec3(1.0);
    } else if (kind > 9.5) {
        // The rack: three sides with their corners cut round, half as thick as `kThick` (PoolDrawing::add_rack). `on.z` is how far its sides are from its middle.
        const float kThick = 0.40;
        vec2 at = on.xy * (1.62 * on.z + 1.6);
        float away = length(at), back = -at.y, side = abs(at.x) * 0.8660 + at.y * 0.5, straight = max(back, side) - on.z, bow = away - 1.62 * on.z, out_there = max(straight, bow);
        float across = (out_there + kThick) / kThick;
        if (kind > 10.5) {
            // Its shade, the softer the higher it is over the cloth
            float soft = 0.25 + (1.0 - there) * 1.6;
            gl_FragColor = vec4(0.0, 0.0, 0.0, (0.25 + 0.45 * there) * (1.0 - smoothstep(-soft, soft, abs(out_there + kThick) - kThick)));
            return;
        }
        vec2 way = bow > straight ? at / max(away, 0.01) : back > side ? vec2(0.0, -1.0) : vec2(at.x < 0.0 ? -0.8660 : 0.8660, 0.5);
        vec3 normal = normalize(vec3(way * across, sqrt(max(1.0 - across * across, 0.0)) + 0.05));
        colour = colour * (room * (0.55 + 0.35 * normal.z) + Lamp * falls * (0.14 + 0.86 * max(dot(normal, to_lamp), 0.0))) + Lamp * falls * (0.30 * smoothstep(0.80, 0.97, lamp_in(normal, to_lamp)));
        lit = vec3(1.0);
        there *= edge((1.0 - abs(across)) * kThick, Seen);
    } else {
        // Chalk is rough, and has the grain of the wood in it.
        float rough = noise(place * 0.61).r;
        there *= (1.0 - smoothstep(0.70, 1.0, abs(on.y) + 0.35 * (rough - 0.5))) * (1.0 - smoothstep(0.90, 1.0, abs(on.x))) * smoothstep(0.0, 0.35, rough + 0.1);
        lit = max(lit, vec3(0.75));
    }
    gl_FragColor = shown(shoulder(colour * lit), there);
}
)";

constexpr const char* kPoolRoundVertex = R"(
attribute vec3 in_Position;      // the middle of a ball, or the corner of a stick
attribute vec4 in_Colour;        // how a ball is turned. Of a stick: the way to its side, and how much of it is there
attribute vec2 in_TextureCoord;  // PoolPart, and a number of its own: how deep a ball has fallen or, below 0, how much smaller it is, and how far along a stick this is
uniform mat4 gm_Matrices[5];
uniform vec2 Round;              // half of a ball, and as much around it as its edge needs
varying vec4 on;                 // where in it, from -1 to 1 to the east and up in the picture, that number, and what it is
varying vec4 turn;
varying vec3 to_lamp;
varying vec3 room;
varying float gives;             // how much of the light of its lamp comes there
void main() {
    float which = floor(in_TextureCoord.x * 0.25 + 0.01), corner = in_TextureCoord.x - 4.0 * which, own = in_TextureCoord.y;
    vec2 side = vec2(corner > 0.5 && corner < 2.5 ? 1.0 : -1.0, corner > 1.5 ? -1.0 : 1.0);
    vec3 at = in_Position;
    to_lamp = Cloth.xyz + vec3(0.0, 0.0, Cloth.w) - at;
    gives = 1.0 / (1.0 + dot(to_lamp.xy, to_lamp.xy) / (Cloth.w * Cloth.w));
    if (which < 5.5) {
        float half_wide = Round.x * (1.0 + min(own, 0.0)) + Round.y;
        at += vec3(side.x, 0.0, 0.0) * half_wide + vec3(0.0, -0.829, 0.559) * (side.y * half_wide);
        side *= half_wide / max(half_wide - Round.y, 0.01);
        to_lamp = normalize(to_lamp);
    }
    on = vec4(side, own, which);
    turn = in_Colour * 2.0 - 1.0;
    room = of_the_room(in_Position);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
}
)";

constexpr const char* kPoolRoundFragment = R"(
varying vec4 on;
varying vec4 turn;
varying vec3 to_lamp;
varying vec3 room;
varying float gives;
uniform vec2 Round;
const vec3 kIvory = vec3(0.84, 0.77, 0.63), kFelt = vec3(0.052, 0.21, 0.145), kGold = vec3(0.98, 0.68, 0.20), kBrass = vec3(0.86, 0.60, 0.24);
// The stone of each place, as NovaPartyLook_Colour has it
vec3 stone_of(float place) { return place < 0.5 ? vec3(0.055, 0.40, 0.14) : place < 1.5 ? vec3(0.66, 0.060, 0.055) : place < 2.5 ? vec3(0.075, 0.19, 0.68) : vec3(0.42, 0.11, 0.58); }
// How far it is to the middle of the nearest of so many small stones
float to_middle(vec2 at) { return 0.80 * (abs(at.x) + abs(at.y)); }  // They are cut as those over the heads of the heroes.
float to_stone(vec2 at, float many) {
    if (many < 1.5) return to_middle(at);
    if (many < 2.5) return to_middle(vec2(at.x, abs(at.y) - 0.22));
    if (many > 3.5) return to_middle(abs(at) - 0.19);
    return min(to_middle(at + vec2(0.0, 0.25)), to_middle(vec2(abs(at.x) - 0.22, at.y - 0.13)));
}
// How far inside a star with five points
float in_star(vec2 at, float wide) {
    float around_it = mod(atan(at.x, at.y) + 0.6283185, 1.2566371) - 0.6283185;
    vec2 from = length(at) * vec2(cos(around_it), abs(sin(around_it))) - vec2(wide, 0.0);
    return -dot(from, vec2(0.588, 0.809));
}
void main() {
    float kind = on.w, there, polish = 1.0;
    if (kind > 9.5) {
        // The golden one gleams: a star of light with four points, which only adds to what is there
        vec2 at = abs(on.xy);
        float far = max(1.0 - length(on.xy), 0.0), rays = max(1.0 - at.x, 0.0) * exp(at.y * -26.0) + max(1.0 - at.y, 0.0) * exp(at.x * -26.0);
        gl_FragColor = vec4(vec3(1.0, 0.86, 0.52) * (on.z * far * (0.85 * rays + 0.35 * far * far * far)), 0.0);
        return;
    }
    vec3 colour, normal, light = Lamp * gives, way = normalize(to_lamp), lit, shines;
    if (kind < 5.5) {
        float half_wide = Round.x * (1.0 + min(on.z, 0.0)), far = length(on.xy), pixel = Seen / half_wide, fallen = max(on.z, 0.0);
        vec2 at = on.xy / max(far, 1.0);
        float up = sqrt(max(1.0 - dot(at, at), 0.0)), fine = pixel / max(up, 0.3);
        there = edge(1.0 - far, pixel);
        normal = vec3(at.x, -0.829 * at.y + 0.559 * up, 0.559 * at.y + 0.829 * up);
        // The place on it before it has turned, and which of its six sides that is on
        vec4 back = vec4(-turn.xyz, turn.w) / length(turn);
        vec3 own = normal + 2.0 * cross(back.xyz, cross(back.xyz, normal) + back.w * normal), size = abs(own);
        vec2 side = size.z >= max(size.x, size.y) ? own.xy : size.x >= size.y ? own.yz : own.zx;
        float from = length(side);
        if (kind < 0.5) {
            colour = mix(vec3(0.84, 0.81, 0.73), vec3(0.66, 0.07, 0.055), edge(0.20 - from, fine));
        } else if (kind < 1.5) {
            // In it lies a star of pale gold, with a fine line around that.
            float star = in_star(side, 0.56);
            colour = mix(kGold, vec3(1.0, 0.92, 0.66), edge(star, fine)) * (1.0 - 0.6 * edge(0.04 - abs(star), fine));
        } else {
            vec3 stone = stone_of(kind - 2.0);
            colour = stone;
#ifndef SMALL
            // Thin veins, as polished stone has them
            float vein = abs(sin(own.x * 4.3 + 2.1 * sin(own.y * 3.1 + own.z * 2.3) + 1.7 * own.z));
            colour *= 0.86 + 0.42 * (1.0 - smoothstep(0.0, 0.17, vein)) + 0.12 * vein;
#endif
            float field = edge(0.61 - from, fine);
            colour = mix(colour, kIvory, field);
            colour = mix(colour, stone * 0.8, field * edge(0.145 - to_stone(side, kind - 1.0), fine));
        }
        // The cloth throws its green back at it from below, and where it lies on that there is little light.
        lit = room * (0.52 + 0.46 * normal.z) + light * (0.10 + 0.98 * max(dot(normal, way), 0.0)) + kFelt * light * (1.5 * max(0.35 - normal.z, 0.0));
        lit *= 1.0 - 0.55 * smoothstep(0.05, -0.75, normal.z);
        // It shows the lamp, and at its rim what is around the table.
        float shows = lamp_in(normal, way), grazes = 1.0 - max(dot(normal, kEye), 0.0);
        shines = light * (1.15 * smoothstep(0.905, 0.935, shows) + 0.08 * smoothstep(0.45, 0.9, shows)) + (room * vec3(0.55, 0.45, 0.36) + kFelt * light) * (0.55 * grazes * grazes * grazes * grazes);
        if (kind > 0.5 && kind < 1.5) {
            colour = as_metal(colour, normal, way, light, room) + colour * light * (0.30 * max(dot(normal, way), 0.0));
            lit = vec3(1.0);
            shines *= 0.35;
        }
        // Down in a hole it is dark, and the ring around that hides its lower part more and more.
        float dark = 1.0 - 0.94 * smoothstep(0.1, 3.0, fallen), wide = 1.85 + max(1.7 - fallen * 1.3, 0.0);
        vec2 in_hole = vec2(at.x * half_wide, 0.39 - at.y * half_wide + 0.559 * fallen) / vec2(wide, wide * 0.829);
        if (fallen > 0.0 && in_hole.y > 0.0) there *= edge((1.0 - length(in_hole)) * wide, Seen);
        lit *= dark;
        shines *= dark;
        if (kind > 0.5 && kind < 1.5) colour *= dark;
    } else {
        float along = on.z, half_wide = mix(0.33, 0.66, along / 30.0), across = on.y * (half_wide + Round.y) / half_wide;
        there = edge((1.0 - abs(across)) * half_wide, Seen) * (turn.w * 0.5 + 0.5);
        across = clamp(across, -1.0, 1.0);
        normal = normalize(turn.xyz * across + kEye * sqrt(1.0 - across * across));
        there *= edge(along, Seen) * edge(30.0 - along, Seen);
        // The points of dark wood that are let into the light one
        float points = edge(along - 18.6 - 3.4 * abs(fract(across * 1.5 + 0.25) - 0.5) * 2.0, 0.25);
        colour = mix(vec3(0.78, 0.55, 0.29), vec3(0.20, 0.062, 0.042), points);
        colour = mix(vec3(0.13, 0.33, 0.62), mix(kIvory, colour, edge(along - 1.7, Seen)), edge(along - 0.55, Seen));
        colour = mix(colour, stone_of(kind - 6.0), edge(0.85 - abs(along - 24.4), Seen));
        colour = mix(colour, vec3(0.03), edge(along - 29.2, Seen));
        polish = edge(along - 0.55, Seen) * edge(29.2 - along, Seen);
        float rings = max(edge(0.32 - abs(along - 17.2), Seen), max(edge(0.22 - abs(along - 23.3), Seen), edge(0.22 - abs(along - 25.5), Seen)));
        colour = mix(colour, kBrass, rings);
        lit = room * (0.55 + 0.35 * normal.z) + light * (0.14 + 0.86 * max(dot(normal, way), 0.0));
        shines = light * (0.55 * polish * smoothstep(0.80, 0.96, lamp_in(normal, way)));
    }
    gl_FragColor = shown(shoulder(colour * lit + shines), there);
}
)";

}  // namespace beyond
