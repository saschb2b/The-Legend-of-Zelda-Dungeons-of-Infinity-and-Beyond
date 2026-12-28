// The shaders of the water that the storm brings into the sewers (storm_drain.h).
#pragma once

namespace beyond {

constexpr const char* kDrainVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;        // which way it faces, half as wide as its fall, and what it is
attribute vec2 in_TextureCoord;  // of a fall and its foam from the middle, and from the edge or the line where it lands. Of the channel along the wall, and out of it
uniform mat4 gm_Matrices[5];
varying vec2 on;
varying vec4 made;   // where a fall is along its wall, half as wide as that, what it is, and so many steps ago it has left the edge
varying vec2 place;  // Of an inlet it is what one sees through there in the plane of its bars: from their middle, and from the line where its arch begins
varying vec4 light;  // and how much of the day there is, which stands behind the water of an inlet
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    on = in_TextureCoord;
    place = in_Position.xy;
    vec2 faces = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    float wide = in_Colour.b * 255.0 / 6.0;
    made = vec4(abs(faces.x) > abs(faces.y) ? place.y : place.x, wide, in_Colour.a, fallen_for(in_TextureCoord.y));
    vec3 normal = normalize(vec3(faces, 0.45)), room = shown_there(in_Position.xy, vec3(0.0, 0.0, 1.0));
    vec3 all = limited(dull_light(in_Position, normal, 1.0, 0.85, 0.5)) * room;
    if (in_Colour.a < 0.2) {
        vec3 behind = (in_Position - EyeAt) * (4.4 / dot(EyeAt - in_Position, vec3(faces, 0.0)));
        place = vec2(on.x + (abs(faces.x) > abs(faces.y) ? behind.y : behind.x), on.y * 18.0 + behind.z);
    }
    float part = floor(in_Colour.a * 255.0 + 0.5), day = part == 60.0 ? in_Colour.b : part < 60.0 || part == 170.0 || part == 250.0 ? 1.0 : 0.0;
    // It stays grey beside a flame.
    light = vec4(mix(all, vec3(dot(all, vec3(0.30, 0.59, 0.11))), 0.65), day * room.g);
}
)";
// At rest it is as grey and green as the day it comes from, and half as bright as foam would be. In a surge it is as blue as the pools in the room, torn into
// streaks, and white where it bends over its edge and where it lands.
constexpr const char* kDrainFragment = R"(
varying vec2 on;
varying vec4 made;
varying vec2 place;
varying vec4 light;
uniform vec4 Pours;          // the time, how much harder it comes just now, how bright the day is behind the inlets, and how much of all of it is there
const vec3 kWet = vec3(0.094, 0.150, 0.162), kGrey = vec3(0.66, 0.84, 0.82), kBlack = vec3(0.048, 0.088, 0.104), kDay = vec3(0.50, 0.62, 0.61), kIron = vec3(0.050, 0.042, 0.036);
#ifdef SMALL
float strands(float wide, float left) { return 0.5 + 0.24 * sin(made.x * 14.0 / wide + 2.0 * sin(made.x * 3.1 / wide + left * 0.05)) + 0.20 * sin(made.x * 31.0 / wide - left * 0.17); }
float pieces(vec2 at) { return 0.5 + 0.25 * sin(at.x * 1.1 + 2.0 * sin(at.y * 0.7 + Pours.x * 0.05)) + 0.25 * sin(at.y * 1.7 - at.x * 0.6 - Pours.x * 0.11); }
#else
float strands(float wide, float left) { return noise(vec2(made.x / wide, left / (wide * 2.0 + 30.0) + made.x * 0.137)).r; }
float pieces(vec2 at) { return noise(at / vec2(23.0, 19.0) + vec2(0.0, Pours.x * 0.004)).r; }
#endif
// Where it runs over the sill it has the light of the day behind it, and once more where it bends over the edge.
vec4 falling() {
    float left = Pours.x - made.w, much = Pours.y, side = made.y * (0.88 + 0.12 * much) - abs(on.x), low = smoothstep(2.0, 16.0, on.y);
    float thread = 0.62 * strands(47.0, left) + 0.38 * strands(17.0, left), over = smoothstep(-0.4, -3.6, on.y);
    float full = clamp(0.52 + 1.1 * (thread - 0.38) + 0.45 * much + 0.6 * over, 0.30, 1.0) * smoothstep(-0.5, 1.5, side - (1.9 - 1.3 * much) * (1.0 - thread) * (0.3 + low));
    float white = smoothstep(0.30, 0.86, thread + 0.10 * low + 0.12 * much), bends = 1.0 - smoothstep(0.0, 1.7, abs(on.y));
    vec3 calm = kWet * 0.8 + kGrey * (0.04 + 0.12 * white + 0.07 * bends + 0.07 * over), wild = mix(vec3(0.080, 0.104, 0.226), vec3(0.190, 0.238, 0.400), white) + kGrey * (bends * (0.06 + 0.20 * thread) + 0.06 * over);
    return vec4(mix(calm, wild, much), full);
}
vec4 foaming() {
    vec2 way = max(vec2(abs(on.x) - made.y * (0.85 + 0.15 * Pours.y), abs(on.y)), 0.0);
    float far = length(way) / (0.62 + 0.38 * Pours.y), torn = 1.30 - far / 5.4 - pieces(place) * 1.05;
    float foam = smoothstep(0.0, 0.50, torn);
    return vec4(kGrey * (0.30 + 0.44 * Pours.y) * (0.75 + 0.5 * min(torn, 0.6)), foam * smoothstep(7.0, 5.0, length(way)));
}
// Slow and nearly black, with long gleams that go along with it. Beside the kerb lies its shade.
vec4 running() {
    float flow = pieces(vec2(on.x * 0.20 + Pours.x * 0.030, on.y * 1.7)), deep = pieces(vec2(on.x * 0.07 + Pours.x * 0.009, on.y * 0.6 + 40.0));
    return vec4(kBlack * (0.55 + 0.9 * deep) + kGrey * (smoothstep(0.52, 0.90, flow) * (0.10 + 0.12 * Pours.y)), 0.94) * vec4(vec3(1.0 - 0.45 * smoothstep(-1.2, 0.4, on.y)), 1.0);
}
// An inlet: the grey day, lighter above, with the rain that falls in it, and before that its bars, dark iron with light on one edge only. One sees all of it through the
// front of its arch, so at both sides and below there is the stone of that instead.
vec4 coming_in() {
    float aside = on.x / made.y, arch = (sqrt(max(1.0 - aside * aside, 0.0)) - on.y) * 18.0, up = clamp((place.y + 14.0) / 32.0, 0.0, 1.0);
    float inside = smoothstep(0.0, 1.0, arch) * smoothstep(0.0, 0.8, made.y - abs(on.x)) * smoothstep(-0.3, 0.3, made.y - abs(place.x)) * smoothstep(-0.2, 0.6, place.y + 14.0);
    vec3 day = kGrey * ((0.34 + 0.36 * up * up) * Pours.z * (0.4 + 0.6 * Pours.z));  // as in openings.cpp. A flash is all behind them.
#ifndef SMALL
    float drop = place.y + Pours.x * 3.4, rain = smoothstep(0.62, 0.92, noise(vec2((place.x + place.y * 0.12) / 21.0, drop / 260.0 + floor(place.x * 0.9) * 0.37)).r);
    day += kGrey * (rain * (0.06 + 0.07 * Pours.z));
#endif
    float next = place.x - 4.375 * floor(place.x / 4.375 + 0.5), upright = (1.0 - smoothstep(0.42, 0.62, abs(next))) * step(abs(place.x), 15.3), level = 1.0 - smoothstep(0.55, 0.80, abs(place.y));
    float edge = max(upright * (1.0 - smoothstep(-0.36, -0.20, next)), level * smoothstep(0.24, 0.44, place.y));
    return vec4(mix(day, kIron + kGrey * (edge * 0.26 * Pours.z), max(upright, level)), inside);
}
#ifndef SMALL
// The light that its waves throw back at the stone over it, a net as on the bed of any other water. It gets fainter on its way up, and in a surge it is torn.
vec3 thrown_up() {
    float net = net_below(vec2(on.x, on.y * 1.5) / 118.0, Pours.x * 0.7);
    return kGrey * light.rgb * (smoothstep(0.85, 2.60, net) * 0.16 * (1.0 + 0.5 * Pours.y) * (1.0 - smoothstep(2.0, 30.0, on.y)));
}
#endif
void main() {
    if (made.z < 0.2) {
        vec4 seen = coming_in();
        gl_FragColor = shown(shoulder(seen.rgb) * light.a, seen.a) * Pours.w;
        return;
    }
    if (made.z > 0.35 && made.z < 0.5) {
#ifdef SMALL
        gl_FragColor = vec4(0.0);
#else
        gl_FragColor = vec4(thrown_up() * Pours.w, 0.0);
#endif
        return;
    }
    vec4 water = made.z > 0.8 ? falling() : made.z > 0.5 ? foaming() : running();
    gl_FragColor = shown(shoulder(water.rgb * (light.rgb + kDay * (light.a * Pours.z))), water.a) * Pours.w;
}
)";

}  // namespace beyond
