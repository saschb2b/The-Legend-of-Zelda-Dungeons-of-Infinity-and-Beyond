// The shaders of the tall windows of a hall (tall_windows.h). One opening goes through two walls that stand one behind the other, so an eye that looks down from the
// room sees the glass, the deep sill before it and one of its sides. Every pixel follows its ray in there and finds out which of these it meets.
//
// The glass and the light below it ask the same function (window_shaders.h).
#pragma once

namespace beyond {

constexpr const char* kTallWindowVertex = R"(
attribute vec3 in_Position;     // -1 or 1 to the sides, pixels down from the middle of the glass, and 1 for what belongs to the wall further back
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down, Out;  // of the glass, and the ways of one pixel from there
uniform vec4 Depths;    // so far before the glass are the wall further back and the crown of the other one. Where that crown is, and how much its face comes forward with every pixel below it
uniform float Reach;    // half as wide as all of it
varying vec3 on;        // across, down, and out from the glass
varying vec3 way;       // the ray to there
varying vec3 world;
varying vec3 found;     // how much of the wall the game shows there
#ifndef FULL
varying vec3 light, on_sill;
#endif
void main() {
    float below = max(in_Position.y - Depths.z, 0.0);
    on = vec3(in_Position.x * Reach, in_Position.y, in_Position.z > 0.5 ? Depths.x : Depths.y + Depths.w * below);
    world = Middle + Along * on.x + Down * on.y + Out * on.z;
    found = shown_there(world.xy + Out.xy * 6.0, Out);
    gl_Position = gm_Matrices[4] * vec4(world, 1.0);
    vec3 ray = world - EyeAt;
    way = vec3(dot(ray, Along), dot(ray, Down), dot(ray, Out));
#ifndef FULL
    float key = 0.5 * moonlight(world.xy + Out.xy * 12.0);
    light = limited(dull_light(world + Out * 3.0, Out, 0.8, key, 0.35));
    on_sill = limited(dull_light(world + Out * 3.0, vec3(0.0, 0.0, 1.0), 0.8, key, 0.35));
#endif
}
)";

constexpr const char* kTallWindowFragment = R"(
varying vec3 on;
varying vec3 way;
varying vec3 world;
varying vec3 found;
uniform vec3 Middle, Along, Down, Out;
uniform vec4 Depths;
uniform vec4 Body;      // how wide its frame is, half a pixel of the target, whether the storm stands behind it, and a number of its own
uniform vec3 Frame;     // what that is made of
uniform vec3 Low, High; // the sky behind it, at its foot and at its top
uniform vec4 SunFall;
uniform vec3 Sun;
uniform float Dark;     // how far the game keeps this room dark
uniform float There;    // how much of it is there
uniform float Shed;     // how much light of its panes lies on the stone around it
#ifndef FULL
varying vec3 light, on_sill;
#endif
vec3 lit_at(vec3 colour, vec3 place, vec3 normal, float open) {
    vec3 stone = toned(colour, vec3(0.8, 1.0, 1.0));
#ifdef FULL
    light_up(place, normal, open, 0.5 * moonlight(world.xy + Out.xy * 12.0), vec2(0.0), 0.35, 0.35);
    return finished(warmed(stone, vec4(0.8, 1.0, 1.0, 0.0), dull), normal, 0.25, 0.0);
#else
    vec3 here = mix(light, on_sill, clamp(normal.z, 0.0, 1.0));
    return shoulder(warmed(stone, vec4(0.8, 1.0, 1.0, 0.0), here) * here * open);
#endif
}
float random(vec2 cell) { return fract(sin(dot(cell, vec2(12.9898, 78.233)) + Body.w) * 437.5453); }
// The light of the storm on a stone inside of the opening: back from there to the glass, and through that if something comes in.
float storm_on(vec3 at, float level) {
    if (Body.z < 0.5) return 0.0;
    float aside = dot(SunFall.xy, Along.xy), forward = dot(SunFall.xy, Out.xy), high = max(at.z, 0.0) / max(forward, 0.05), soft = 0.25 + Falling.z * high;
    vec2 pane = vec2(at.x - aside * high, at.y - high);
    return passes(pane, soft) * through_water(vec2(pane.x + Middle.x + Middle.y, pane.y), soft) * level;
}
vec3 sky_in(vec2 at) {
    vec2 pane = vec2(floor(at.x / 8.0 + 0.5), floor((at.y - Pane.z) / 9.5));
    float own = random(pane), up = clamp(0.5 - 0.5 * at.y / Pane.z, 0.0, 1.0);
    // Old glass: every pane is a little uneven.
    float waves = 0.10 * sin(at.x * 0.9 + at.y * 0.7 + own * 9.0) + 0.06 * sin(at.y * 1.9 - at.x * 0.5 + own * 23.0);
    return mix(Low, High, clamp(up + 0.30 * (own - 0.5), 0.0, 1.0)) * (0.88 + 0.24 * fract(own * 7.3) + waves);
}
// In a dark room the panes only take a little of the light that is in there.
vec3 dull_panes(vec2 at) {
    vec2 pane = vec2(floor(at.x / 8.0 + 0.5), floor((at.y - Pane.z) / 9.5));
    float own = random(pane);
    vec2 slope = (vec2(fract(own * 7.3), fract(own * 13.7)) - 0.5) * 1.2;
    return lit_at(vec3(1.15, 1.05, 1.36) * (0.80 + 0.40 * own), world + Out * 2.0, normalize(Out + Along * slope.x + Down * slope.y), 1.0);
}
void main() {
    float edge = outside_of(on.xy), soft = Body.y;
    // The top of the lower wall is level, and has nothing of the opening's round head.
    if (edge > Body.x) {
        float far = edge - Body.x, shade = 0.40 * (1.0 - smoothstep(0.0, 2.2, far));
        vec3 shed = mix(Low, High, clamp(0.5 - 0.5 * on.y / Pane.z, 0.0, 1.0)) * found * (Shed * exp(-0.22 * far) * (1.0 - smoothstep(9.0, 14.0, far)));
        // It goes out before the wall ends. What stands before that on the ledge would be cut in two.
        shed *= smoothstep(0.0, 9.0, Depths.z - on.y);
        gl_FragColor = vec4(shed * 0.8, shade) * There;
        return;
    }
    if (edge > 0.0) {
        // Its edges are worn, and a groove goes along it.
        vec2 rises = vec2(outside_of(on.xy + vec2(0.3, 0.0)) - outside_of(on.xy - vec2(0.3, 0.0)), outside_of(on.xy + vec2(0.0, 0.3)) - outside_of(on.xy - vec2(0.0, 0.3))) / 0.6;
        float part = edge / Body.x, turned = smoothstep(0.62, 1.0, part) - 1.0 + smoothstep(0.0, 0.38, part);
        float groove = 1.0 - smoothstep(0.0, 0.12, abs(part - 0.45));
        vec2 slope = rises * (turned * 0.9);
        vec3 normal = normalize(Out + Along * slope.x + Down * slope.y);
        gl_FragColor = shown(lit_at(Frame * (1.0 - 0.35 * groove), world + Out * 2.0, normal, 1.0 - 0.25 * groove) * found, There);
        return;
    }
    // How far the ray goes on to the glass, to the sill and to one of the sides
    float to_glass = on.z / max(-way.z, 0.001), to_sill = way.y > 0.001 ? (Pane.z - on.y) / way.y : 1000.0;
    float to_side = abs(way.x) > 0.001 ? ((way.x > 0.0 ? Pane.y : -Pane.y) - on.x) / way.x : 1000.0;
    float far = min(to_glass, min(to_sill, to_side));
    vec3 at = on + way * far, place = Middle + Along * at.x + Down * at.y + Out * at.z;
    vec3 sky = mix(Low, High, 0.4), stone = toned(Frame, vec3(0.8, 1.0, 1.0));
    float deep = Depths.y + Depths.w * (Pane.z - Depths.z), near = clamp(1.0 - at.z / deep, 0.0, 1.0);  // 1 at the glass
    if (far < to_glass) {
        bool level = to_sill <= to_side;
        vec3 normal = level ? vec3(0.0, 0.0, 1.0) : Along * (way.x > 0.0 ? -1.0 : 1.0);
        // Where two of them meet it is darker.
        float corner = level ? min(Pane.y - abs(at.x), at.z + 1.0) : min(Pane.z - at.y, at.z + 1.0), open = 0.45 + 0.55 * smoothstep(0.0, 3.5, corner);
        vec3 colour = lit_at(Frame * (level ? 1.0 : 0.86), place + normal * 2.0, normal, open);
        colour += stone * sky * (level ? 0.16 + 0.42 * near : 0.12 + 0.34 * near) * open;
        colour += stone * Sun * (storm_on(at, level ? 1.0 : 0.35) * 0.8);
        gl_FragColor = shown(shoulder(colour) * found, There);
        return;
    }
    if (outside_of(at.xy) > 0.0) {
        gl_FragColor = shown((lit_at(Frame * 0.8, world + Out * 2.0, Out, 0.5) + stone * sky * 0.45) * found, There);
        return;
    }
    float glass = passes(at.xy, soft);
    // Lead and iron, with a little of the light on their edges
    vec3 bars = lit_at(vec3(0.15, 0.14, 0.15), world + Out * 2.0, Out, 0.6) + sky * 0.07;
    // The brightest of it stays cold, or it would be the white of a summer day.
    const vec3 kMost = vec3(1.00, 1.15, 1.27);
    vec3 sky_there = min(sky_in(at.xy) * through_water(vec2(at.x + Middle.x + Middle.y, at.y), soft), kMost) * (0.25 + 0.75 * found);
    vec3 colour = mix(bars * found, brighter(sky_there, 1.5, 1.0), glass);
    if (Dark > 0.0) colour += dull_panes(at.xy) * found * (glass * Dark);
    gl_FragColor = shown(colour, There);
}
)";

}  // namespace beyond
