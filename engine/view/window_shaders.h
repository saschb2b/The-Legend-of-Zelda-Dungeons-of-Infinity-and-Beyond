// The shaders of windows (windows.h): what gets through their bars and panes, where that falls in a room (sunlight.h), and the windows themselves.
//
// The light and the glass ask the same function, so the pattern on the floor is that of the window that one sees.
#pragma once

namespace beyond {

// Places are pixels from the middle of an opening: across it, and down it.
constexpr const char* kPanes = R"(
uniform vec4 Pane;      // which kind it is (RoomWindow::Style), half its width and half its height, and how many of them the sun stands behind
uniform float Stir;     // how far the leaves have swayed that hang into a broken roof
float box_of(vec2 at, float corner) {
    vec2 over = abs(at) - Pane.yz;
    return max(max(over.x, over.y), (over.x + over.y + corner) * 0.7071);
}
// It is `wide` to both sides up to where its arch begins. That is round, or with a second number it has a point.
float arch_of(vec2 at, vec2 wide, float begins, float foot) {
    float aside = abs(at.x);
    return max(at.y < begins ? length(vec2(aside + wide.y, at.y - begins)) - wide.x - wide.y : aside - wide.x, at.y - foot);
}
// How far outside of the opening a place is. Below 0: inside
float outside_of(vec2 at) {
    if (Pane.x > 9.5) return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
    if (Pane.x < 1.5) return box_of(at, 3.4);
    if (Pane.x < 2.5) return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
    if (Pane.x < 3.5) return box_of(at, 2.4);
    if (Pane.x < 4.5) return box_of(at, 5.0);
    if (Pane.x < 5.5) return arch_of(at, Pane.yy, Pane.y * 1.732 - Pane.z, Pane.z);
    if (Pane.x < 6.5) return arch_of(at, vec2(Pane.y, 0.0), Pane.y - Pane.z, Pane.z);
    return length(at) - Pane.y;
}
// Between leaves the sun falls in round spots, because it is round. In the middle of a hole they run together, further out there are single ones.
float between_leaves(vec2 at, float soft) {
    vec2 here = floor(at / 7.5);
    float all = 0.0;
    for (int i = 0; i < 9; i++) {
        float row = floor((float(i) + 0.5) / 3.0);
        vec2 cell = here + vec2(float(i) - row * 3.0 - 1.0, row - 1.0);
        vec4 dice = fract(sin(vec4(dot(cell, vec2(12.9, 78.2)), dot(cell, vec2(39.3, 11.1)), dot(cell, vec2(73.1, 52.2)), dot(cell, vec2(27.1, 61.7))) + 1.0) * 437.5);
        vec2 middle = (cell + 0.2 + 0.6 * dice.xy) * 7.5;
        float far = length(middle / Pane.yz), large = mix(6.4, 2.4, min(far, 1.0)) * (0.65 + 0.70 * dice.z);
        middle += sin(vec2(1.0, 0.83) * Stir + dice.zw * 6.28);
        all += step(far, 0.25 + 1.05 * dice.w) * (0.45 + 0.75 * fract(dice.x * 7.3)) * smoothstep(-soft, soft, large - length(at - middle));
    }
    return 1.0 - exp(-all);
}
// How much gets past an edge and past a bar, `wide` to both sides, if everything is drawn out by `soft` to both sides
float past_edge(float outside, float soft) { return clamp(0.5 - outside / (2.0 * soft), 0.0, 1.0); }
float past_bar(float away, float wide, float soft) { return 1.0 - clamp(wide + soft - abs(away), 0.0, 2.0 * min(wide, soft)) / (2.0 * soft); }
float past_bars(float at, float apart, float wide, float soft) { return past_bar((fract(at / apart + 0.5) - 0.5) * apart, wide, soft); }
float passes(vec2 at, float soft) {
    if (Pane.x > 9.5) {
        // Three lights side by side below one round head, with small panes. On a floor its bars are a little wider, or nobody would see them there.
        float wide = 1.0 + 0.6 * clamp(2.5 * soft - 0.4, 0.0, 1.0);
        return past_edge(outside_of(at) + 0.5, soft) * past_bar(abs(at.x) - 4.0, 0.7 * wide, soft) * past_bars(at.y - Pane.z, 9.5, 0.38 * wide, soft);
    }
    if (Pane.x > 7.5) return between_leaves(at, max(soft, 2.2));
    if (Pane.x > 1.5 && Pane.x < 2.5) {
        // Two lights below a round one
        float lights = min(arch_of(vec2(abs(at.x) - 3.5, at.y), vec2(2.8, 0.0), -2.2, Pane.z - 0.9), length(at + vec2(0.0, 7.6)) - 2.9);
        return past_edge(lights, soft) * past_bars(at.y - 1.4, 4.6, 0.28, soft);
    }
    float much = past_edge(outside_of(at), soft);
    if (Pane.x < 1.5) {
        // Small panes in lead, and a cross of wood. In the light on a floor both are a little wider, or nobody would see them there.
        float wide = 1.0 + 0.6 * min(soft * 2.0, 1.0);
        much *= past_bars(at.x + at.y * 0.771, 5.4, 0.37 * wide, soft * 1.26) * past_bars(at.x - at.y * 0.771, 5.4, 0.37 * wide, soft * 1.26);
        return much * past_bar(at.x, 0.78 * wide, soft) * past_bar(at.y, 0.62 * wide, soft);
    }
    if (Pane.x < 3.5) return much * past_bars(at.x, 4.2, 0.75, soft) * past_bar(at.y, 0.65, soft);
    if (Pane.x < 4.5) {
        float far = length(at), turn = atan(at.y, at.x + 0.0001);
        much *= past_bar(far - 2.6, 0.30, soft) * past_bar(far - 6.9, 0.35, soft);
        return much * mix(1.0, past_bar(sin(turn * 4.0) * far * 0.25, 0.25, soft), clamp((far - 2.6) / soft, 0.0, 1.0));
    }
    if (Pane.x < 5.5) return much * past_bar(at.x, 0.36, soft) * past_bars(at.y - 1.0, 5.2, 0.32, soft);
    if (Pane.x < 6.5) return much * past_bar(at.y - 1.0, 0.5, soft);
    return much * past_bars(at.x, 5.6, 0.95, soft) * past_bars(at.y - 5.6, 11.2, 0.80, soft);
}
// What stained glass makes of white light: the game's drawing of it, an orange blossom with red and green leaves on violet.
vec3 stained(vec2 at) {
    if (Pane.x < 3.5 || Pane.x > 4.5) return vec3(1.0);
    float far = length(at), leaf = smoothstep(-0.30, 0.30, cos(atan(at.y, at.x + 0.0001) * 4.0));
    vec3 colour = mix(vec3(0.26, 0.92, 0.66), vec3(1.15, 0.52, 0.40), leaf);
    colour = mix(vec3(1.15, 0.78, 0.34), colour, smoothstep(2.0, 3.0, far));
    return mix(colour, vec3(0.34, 0.62, 1.15), smoothstep(6.4, 7.4, far));
}
)";

// Its light in the room: from a place the line back to the sun goes through a window or it does not.
// It needs kWetGlass (wet_glass.h) as well: how it gets softer and weaker on its way, and the water on the panes.
constexpr const char* kSunlight = R"(
uniform vec4 PaneAt[6];     // of every window: where the light of its middle meets the level of the upper floor, how high it is, and what a pixel down it adds to that
uniform vec4 PaneTurn[6];   // from a way over that level to one across it, and to one down it
uniform vec4 SunFall;       // so far the light falls to the right and down for every pixel of height. How much of all other light a thing keeps in its shadow
uniform vec3 Sun;           // how bright it is where it falls on something level
// On what stands upright a pattern would be nothing but splinters.
float sharp_on(vec3 normal) { return mix(3.4, 0.25, smoothstep(0.30, 0.75, normal.z)); }
// The further it falls the softer it gets. It is never sharper than `least`.
vec3 sun_at(vec3 at, float least) {
    vec3 all = vec3(0.0);
    vec2 on = at.xy + SunFall.xy * at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 way = on - PaneAt[i].xy, place = vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw));
        float fallen = PaneAt[i].z + place.y * PaneAt[i].w - at.z, soft = least + Falling.z * fallen;
        vec2 over = abs(place) - Pane.yz * (Pane.x > 7.5 && Pane.x < 9.5 ? 1.35 : 1.0), middle = PaneAt[i].xy - SunFall.xy * PaneAt[i].z;
        if (fallen > 0.5 && max(over.x, over.y) < soft) all += stained(place) * passes(place, soft) * (1.0 - Falling.w * fallen) * (Falling.w > 0.0 ? clamp(0.12 * fallen - 1.0, 0.0, 1.0) : 1.0) * (least < 2.0 ? through_water(vec2(place.x + middle.x + middle.y, place.y), soft) : 1.0);
    }
    return all * Sun;
}
)";

// That light on something of this colour (WindowLight::on_warm).
constexpr const char* kOnWarm = R"(
uniform vec3 OnWarm;
vec3 on_warm(vec3 sun, vec3 colour) { return sun + sun * OnWarm * smoothstep(0.22, 0.50, 1.0 - colour.b / max(colour.r, 0.01)); }
)";

// The same without its pattern, for corners.
constexpr const char* kSunlightAtCorners = R"(
uniform vec4 Pane, PaneAt[6], PaneTurn[6], SunFall;
uniform vec3 Sun, SunWay;
vec3 sun_on(vec3 at) {
    float all = 0.0;
    vec2 on = at.xy + SunFall.xy * at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 way = on - PaneAt[i].xy, place = abs(vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw)));
        vec2 inside = clamp((Pane.yz - place) * 0.25 + 0.5, 0.0, 1.0);
        all += 0.8 * (Pane.x > 6.5 && Pane.x < 9.5 ? clamp((1.0 - length(place / Pane.yz)) * 4.0 + 0.5, 0.0, 1.0) : inside.x * inside.y);
    }
    return Sun * all;
}
)";

// That canvas of the lighter qualities, which comes next, knows only the floor. So a corner of a wall that stands behind such a light on its way
// is told from one that is no lower than its window: 1 or 0
constexpr const char* kBehindWindows = R"(
uniform vec4 Pane, PaneAt[6], PaneTurn[6], SunFall;
float behind_windows(vec3 at) {
    float much = 1.0;
    vec2 on = at.xy + SunFall.xy * at.z;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w) break;
        vec2 way = on - PaneAt[i].xy, place = vec2(dot(way, PaneTurn[i].xy), dot(way, PaneTurn[i].zw)), over = abs(place) - Pane.yz;
        float fallen = PaneAt[i].z + place.y * PaneAt[i].w - at.z;
        if (max(over.x, over.y) < 12.0) much = min(much, clamp(fallen * 0.5, 0.0, 1.0));
    }
    return much;
}
)";

// The lighter qualities have it on the canvas of the shadows, in green, and in blue how much of its red a pane has kept. Water gathers more light than dry glass lets
// through, so behind that the canvas has two thirds of it.
constexpr const char* kSunlightOnCanvas = R"(
uniform vec4 Pane, SunFall;
uniform vec3 Sun;
vec3 sun_of(vec4 dark) {
    vec3 much = Sun * (dark.g * (Pane.x > 9.5 ? 1.5 : 1.0) * (1.0 - 0.92 * dark.a));
    return Pane.x > 3.5 && Pane.x < 4.5 ? much * mix(vec3(1.35, 0.62, 0.35), vec3(0.42, 0.85, 1.20), dark.b) : much;
}
)";
constexpr const char* kSunlightFragment = R"(
varying vec2 place;
varying vec4 tint;      // how far it has fallen, in quarters of 256 pixels, and in alpha how soft it is, in quarters of a pixel
uniform float Beside;   // where the middle of this window is along its wall
void main() {
    vec3 colour = stained(place);
    float soft = tint.a * 64.0, much = passes(place, soft) * (1.0 - Falling.w * tint.r * 256.0) * through_water(vec2(place.x + Beside, place.y), soft);
    gl_FragColor = vec4(0.0, Pane.x > 9.5 ? much / 1.5 : much, colour.b / (colour.r + colour.b), 0.0);
}
)";

// A sheet of light below a window (sunbeams.h), which gets softer and weaker on its way down.
constexpr const char* kSunbeamFragment = R"(
varying vec2 place;     // across the window, and from its glass on from 0 to 1, with the number of the sheet before the point
varying vec4 tint;      // and in alpha how strong it is
uniform vec2 Sheets;    // where the first of them begins down the window, and how far the next one is from there
void main() {
    float along = fract(place.y);
    vec2 at = vec2(place.x, Sheets.x + Sheets.y * floor(place.y));
    float much = passes(at, 0.8 + 2.2 * along) * (0.28 + 0.72 * (1.0 - along) * (1.0 - along)) * smoothstep(0.0, 0.05, along) * (1.0 - smoothstep(0.90, 0.99, along));
    gl_FragColor = vec4(tint.rgb * stained(at) * (tint.a * much), 1.0);
}
)";

// --- The window ------------------------------------------------------------------------------------------------------

// A plane lies on the wall, and for each of its pixels this follows the eye's ray into the recess.
constexpr const char* kWindowVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down, Out;  // of the opening, and the ways of one pixel from there
uniform vec2 Reach;     // half the size of the plane
varying vec2 on;        // the place in the window
varying vec3 way;       // the ray to there: across, down and into the wall
varying vec3 world;
varying vec3 found;     // how much of the wall the game shows there: a dark room hides our windows as well
#ifndef FULL
varying vec3 light;
#endif
void main() {
    on = in_Position.xy * Reach;
    world = Middle + Along * on.x + Down * on.y;
    found = shown_there(world.xy + Out.xy * 6.0, Out);
    gl_Position = gm_Matrices[4] * vec4(world, 1.0);
    vec3 ray = world - EyeAt;
    way = vec3(dot(ray, Along), dot(ray, Down), -dot(ray, Out));
#ifndef FULL
    light = limited(dull_light(world + Out * 3.0, Out, 0.8, 0.5 * moonlight(world.xy + Out.xy * 12.0), 0.35));
#endif
}
)";
constexpr const char* kWindowFragment = R"(
varying vec2 on;
varying vec3 way;
varying vec3 world;
varying vec3 found;
uniform vec3 Along, Down, Out;
uniform vec4 Body;      // how wide the frame is, how deep the glass lies, half a pixel of the target, and a number of its own
uniform vec3 Frame;     // what it is made of
uniform vec3 Low, High; // the sky behind it, at its foot and at its top
uniform float Snow;     // the time while snow falls there, or below 0
uniform float Dark;     // how far the game keeps this room dark
#ifdef FULL
#define STEPS 6
#else
varying vec3 light;
#define STEPS 3
#endif
vec3 lit_there(vec3 colour, vec2 slope, float open) {
#ifdef FULL
    vec3 normal = normalize(Out + Along * slope.x + Down * slope.y);
    light_up(world + Out * 2.0, normal, open, 0.5 * moonlight(world.xy + Out.xy * 12.0), vec2(0.0), 0.35, 0.35);
    return finished(warmed(toned(colour, vec3(0.8, 1.0, 1.0)), vec4(0.8, 1.0, 1.0, 0.0), dull), normal, 0.25, 0.0);
#else
    return shoulder(warmed(toned(colour, vec3(0.8, 1.0, 1.0)), vec4(0.8, 1.0, 1.0, 0.0), light) * light * (open * (1.0 - 0.35 * dot(slope, vec2(0.45, 0.80)))));
#endif
}
float random(vec2 cell) { return fract(sin(dot(cell, vec2(12.9898, 78.233)) + Body.w) * 437.5453); }
// Every small pane has its own angle and thickness, so the sky is another one in each.
vec3 sky_in(vec2 at) {
    float up = clamp(0.5 - 0.5 * at.y / Pane.z, 0.0, 1.0);
    vec2 cell = Pane.x < 1.5 ? floor(vec2(at.x + at.y * 0.771, at.x - at.y * 0.771) / 5.4 + 0.0) : floor(vec2(at.x / 7.0, (at.y - 1.0) / 5.2) + 0.5);
    float own = random(cell);
    vec3 sky = mix(Low, High, clamp(up + 0.35 * (own - 0.5), 0.0, 1.0));
    return sky * stained(at) * (0.86 + 0.28 * fract(own * 7.3) + 0.10 * sin(at.x * 0.9 + at.y * 1.7 + own * 9.0));
}
// No sky shines into a room that is dark. There one sees the panes, which take a little of the light that the room has, each at its own angle.
// Without them a window beside a lamp would be a hole in the wall, or a way out.
vec3 dull_panes(vec2 at) {
    vec2 pane = vec2(step(0.0, at.x), floor((at.y - 1.0) / (Pane.x < 5.5 ? 5.2 : 13.0)));
    if (Pane.x < 1.5) pane = floor(vec2(at.x + at.y * 0.771, at.x - at.y * 0.771) / 5.4);
    else if (Pane.x < 2.5) pane.y = floor((at.y - 1.4) / 4.6);
    else if (Pane.x < 3.5) pane = vec2(floor(at.x / 4.2), step(0.0, at.y));
    float own = random(pane);
    // Brighter than glass is: with less one does not see its bars on a small screen, and it is a hole again. But beside a fire it would be the brightest thing of the
    // wall, as if it were day outside, so it has less than a third of what is more than a dim light.
    vec3 taken = lit_there(vec3(1.15, 1.05, 1.36) * (0.80 + 0.40 * own), (vec2(fract(own * 7.3), fract(own * 13.7)) - 0.5) * 1.2, 1.0);
    return taken * min(0.30 + 0.07 / max(max(taken.r, max(taken.g, taken.b)), 0.01), 1.0);
}
// Flakes that sink past it, a few near ones and more behind them
float flakes_in(vec2 at) {
    float much = 0.0;
    for (int i = 0; i < 2; i++) {
        float far = float(i), wide = 3.4 - 1.3 * far, column = floor(at.x / wide), own = random(vec2(column, 3.0 + far));
        float down = at.y / wide - Snow * (0.021 - 0.006 * far) * (0.8 + 0.4 * own) - own * 9.0, row = floor(down);
        vec2 dice = vec2(random(vec2(column + far * 17.0, row)), random(vec2(row, column - far * 5.0)));
        vec2 away = vec2(fract(at.x / wide), down - row) - vec2(0.28 + 0.44 * dice.x, 0.5);
        much += step(0.58, dice.y) * (1.0 - smoothstep(0.10, 0.24, length(away))) * (1.0 - 0.45 * far);
    }
    return min(much, 1.0);
}
// Stones with round edges in dark metal. Light comes through them, and some falls on them.
vec3 jewels_in(vec2 at) {
    vec4 stone = jewel_at(at);
    vec2 slope = vec2(0.0);
#ifdef FULL
    float rim = 1.0 - clamp(stone.w / -0.9, 0.0, 1.0);
    slope = (vec2(jewel_at(at + vec2(0.2, 0.0)).w, jewel_at(at + vec2(0.0, 0.2)).w) - stone.w) * (4.0 * rim);
#endif
    vec3 sky = mix(Low, High, clamp(0.5 - 0.5 * at.y / Pane.z, 0.0, 1.0));
    vec3 through = sky * (0.25 + 0.75 * found) * (0.80 - 0.35 * dot(slope, vec2(0.45, 0.80)));
    vec3 metal = lit_there(vec3(0.11, 0.13, 0.37), vec2(0.0), 0.7) * found;
    return mix(metal, brighter(stone.rgb * through, 2.2, 1.0) + lit_there(stone.rgb * 0.5, slope, 0.9) * found, past_edge(stone.w, 1.6 * Body.z));
}
void main() {
    float edge = edge_of(on), soft = Body.z;
    if (edge > Body.x) {
        // The wall around it lies in its shade.
        float shade = 0.42 * (1.0 - smoothstep(0.0, 1.8, edge - Body.x)) * smoothstep(-Pane.z, Pane.z, on.y + 3.0);
        gl_FragColor = vec4(0.0, 0.0, 0.0, shade);
        return;
    }
    vec2 rises = vec2(edge_of(on + vec2(0.3, 0.0)) - edge_of(on - vec2(0.3, 0.0)), edge_of(on + vec2(0.0, 0.3)) - edge_of(on - vec2(0.0, 0.3))) / 0.6;
    if (edge > 0.0) {
        // Its edges are round, and there is a groove along it.
        float part = edge / Body.x, turned = smoothstep(0.62, 1.0, part) - 1.0 + smoothstep(0.0, 0.38, part);
        float groove = 1.0 - smoothstep(0.0, 0.10, abs(part - 0.42));
        // That of the temple has a golden sill.
        bool sill = has_jewels() && edge < 0.95 && on.y > Pane.z && abs(on.x) < Pane.y - 5.0;
        gl_FragColor = shown(lit_there((sill ? vec3(0.80, 0.54, 0.14) : Frame) * (1.0 - 0.35 * groove), rises * (turned * 0.9), 1.0 - 0.25 * groove) * found, 1.0);
        return;
    }
    vec2 goes = way.xy / max(way.z, 0.15);
    float side = Body.y, deep = Body.y;
    for (int i = 1; i <= STEPS; i++) {
        float here = Body.y * float(i) / float(STEPS), out_there = edge_of(on + goes * here);
        if (out_there > 0.0) {
            // A little back to where the ray has met it
            side = here - Body.y / float(STEPS) * clamp(out_there / max(dot(abs(goes), vec2(1.0)) * Body.y / float(STEPS), 0.05), 0.0, 1.0);
            deep = -1.0;
            break;
        }
    }
    vec2 at = on + goes * side;
    vec3 sky = mix(Low, High, 0.4);
    if (deep < 0.0) {
        // Its sides have the light of the glass, and the more of it the further in they are.
        vec2 inward = -vec2(edge_of(at + vec2(0.3, 0.0)) - edge_of(at - vec2(0.3, 0.0)), edge_of(at + vec2(0.0, 0.3)) - edge_of(at - vec2(0.0, 0.3))) / 0.6;
        vec3 there = lit_there(Frame * 0.92, inward, 0.55);
        gl_FragColor = shown((there + toned(Frame, vec3(0.8, 1.0, 1.0)) * sky * (0.30 + 0.55 * side / max(Body.y, 0.1))) * found, 1.0);
        return;
    }
    if (has_jewels()) {
        gl_FragColor = shown(jewels_in(at), 1.0);
        return;
    }
    float glass = passes(at, soft);
    vec3 seen = sky_in(at);
    if (Snow >= 0.0) seen = mix(seen, max(High, Low) * 1.35 + 0.12, 0.85 * flakes_in(at));
    vec3 bars = lit_there(vec3(0.16, 0.14, 0.14), vec2(0.0), 0.6) + sky * 0.05;
    vec3 colour = mix(bars * found, brighter(seen * (0.25 + 0.75 * found), 1.5, 1.0), glass);
    if (Dark > 0.0) colour += dull_panes(at) * found * (glass * Dark);
    gl_FragColor = shown(colour, 1.0);
}
)";

}  // namespace beyond
