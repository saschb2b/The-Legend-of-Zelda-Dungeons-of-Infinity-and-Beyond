// The shaders of what grows. plants.h says what the corners carry: a leaf is one quad, and its pixels cut out its shape. All movement is in
// the corners, so it costs the same however large the picture is.
//
// A tree leans away from the wind and comes back, each of its boughs a little later than the last one and in its own way, and every leaf
// flutters by itself. That is seen more as light that runs over the crown than as movement.
#pragma once

namespace beyond {

// What trees have in common with the meadow (meadow_shaders.h)
constexpr const char* kGrowing = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec2 Wind;       // time and strength
uniform float Rain;      // 1 while it rains
float high = 0.0;
float take(inout float from, float most) {
    float rest = floor(from / most), part = from - rest * most;
    from = rest;
    return part;
}
)";

constexpr const char* kPlantCorner = R"(
uniform vec3 Stands;     // where a thing stands whose corners start at 0. 0 for scenery
uniform vec4 Tumbled;   // how it is turned (turn.h). 0 for whatever stands
vec3 tumbled(vec3 way) { return Tumbled.xyz == vec3(0.0) ? way : way + 2.0 * cross(Tumbled.xyz, cross(Tumbled.xyz, way) + Tumbled.w * way); }
vec3 normal = vec3(0.0, 0.0, 1.0);
float light = 0.0, shape = 0.0, colours = 0.0, across = 0.0, along = 0.0, own = 0.0, flex = 0.0, bough = 0.0, beside = 0.0, sway = 0.0, form = 0.0;
float turned = 0.0;  // how far the wind turns a leaf over
// From -1 to 1 and back, softly
float wave(float turn) {
    turn = abs(fract(turn) * 2.0 - 1.0);
    return turn * turn * (6.0 - 4.0 * turn) - 1.0;
}
// What a gust has bent swings a little too far, back, and once or twice more.
float swinging(float passed, float steps) {
    float since = fract(passed / steps) * steps;
    return sin(since * 0.0982) * exp(since * -0.011) * min(since * 0.07, 1.0);
}
// Which bark a tree has (BarkSort)
float bark_sort() { return colours - (colours > 6.5 ? 7.0 : 1.0); }
// Its place in the room, moved by the wind, but without the height of its plant.
vec3 place() {
    normal.xy = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.0));
    light = in_Colour.b;
    float numbers = floor(in_Colour.a * 255.0 + 0.5);
    shape = take(numbers, 8.0);
    colours = numbers;
    if (shape > 0.5 && shape < 1.5) {  // No wind moves wood.
        take_wood(normal);
        high = step(6.5, colours) * 50.0;  // that of boughs (WoodCorner::kAloft)
        return in_Position + Stands;
    }
    numbers = in_TextureCoord.x;
    across = take(numbers, 8.0) / 3.0 - 1.0;
    along = take(numbers, 16.0) / 15.0;
    own = take(numbers, 64.0) / 64.0;
    high = numbers;
    numbers = in_TextureCoord.y;
    flex = take(numbers, 32.0) / 31.0;
    bough = take(numbers, 64.0) / 64.0;
    beside = take(numbers, 8.0) / 3.0 - 1.0;
    sway = take(numbers, 16.0) / 15.0;
    form = numbers;

    vec3 at = tumbled(in_Position) + Stands;
    normal = tumbled(normal);
    // In still and dry air nothing of it moves.
    if (sway > 0.0 && (Wind.y > 0.0 || Rain > 0.0)) {
        float time = Wind.x, passed = gust_passed(at.xy, time - bough * 13.0), blow = gust_of(passed) * Wind.y;
        // All of it leans. In a storm it never stands quite upright.
        float rests = 0.75 + 0.45 * wave(time * 0.0061 + at.x * 0.0021 + at.y * 0.0037) + 0.20 * wave(time * 0.0163 + at.x * 0.006);
        float swings = 0.58 * swinging(passed, 400.0) + 0.34 * swinging(passed + 103.0, 278.55);
        at.xy += kDownwind * (sway * sway * (Wind.y * (rests + 1.3 * swings) + 3.2 * blow));
        // The boughs give way, each as stiff as it is and with a time of its own. Those that point away from the wind flap more.
        float soft = flex * flex, lee = dot(normal.xy, kDownwind), stiff = 0.7 + 0.6 * fract(bough * 7.3);
        float beat = 0.6 * wave(time * 0.0191 + bough * 7.0) + 0.4 * wave(time * 0.0307 + bough * 13.0);
        vec2 way = kDownwind + vec2(-kDownwind.y, kDownwind.x) * (fract(bough * 5.7) - 0.5);
        at.xy += way * (soft * stiff * blow * (1.2 + 0.6 * lee));
        at.z += soft * stiff * (beat * (0.35 * Wind.y + 1.2 * blow) * (1.0 + 0.5 * lee) + 0.7 * blow * lee);
        at.z += beside * soft * wave(time * 0.0153 + bough * 23.0) * (0.35 * Wind.y + 0.9 * blow);
        // The strands of a willow (LeafForm::kStrand) swing slowly, each lock of them at its own time.
        if (shape < 0.5 && form > 2.5 && form < 3.5) at.xy += way * (soft * (0.6 + 1.9 * Wind.y) * wave(time * 0.0055 + bough * 11.0));
        // While a gust passes each leaf flutters, and waves of undersides that it turns up run over the crown.
        float gusts = min(0.12 * Wind.y + 0.80 * blow, 1.2), stir = wave(time * (0.050 + 0.030 * own) + own * 17.0) * gusts;
        turned = 0.25 * stir + max(wave(time * 0.026 - dot(at.xy, kDownwind) * 0.017 + own * 0.55 + bough * 0.4), 0.0) * gusts;
        if (shape < 0.5) {
            // Where a drop hits one, it nods.
            float nod = 0.0;
            if (Rain > 0.0) {
                float drops = time / 90.0 + own * 29.0 + bough * 13.0, hit = fract(drops) * 90.0;
                nod = Rain * step(fract(sin(floor(drops) * 12.9898 + own * 78.233) * 437.5453), 0.35) * exp(hit * -0.10) * sin(hit * 0.42);
            }
            at.z += along * (0.55 * stir + 0.60 * turned - 2.0 * nod);
            turned += 0.5 * max(nod, 0.0);
        }
    }
    return at;
}
)";

constexpr const char* kPlantVertex = R"(
uniform vec3 Lean;       // what a pixel of height adds to the place of what stands like a card
uniform vec2 Shaded;     // how much of the main light walls keep from a thing, and how dark the way is that it stands in
uniform vec4 Colours[60]; // and in the first of a plant half the width of a leaf
varying vec4 on;         // across and along a shape, which one it is, and its own number
varying vec4 tint;       // its colour, and half its width in pixels of the game
varying vec3 heart;      // the colour of the middle of a blossom, or of spines
varying vec4 facing;     // its normal, and light from above
#ifdef FULL
uniform float Low;       // whether one looks along the ground
varying vec3 lamps;      // the light of all lamps,
varying vec4 from;       // the way to most of it, and how much of the main light comes through clouds,
varying vec3 toward;     // and that to the eye
#ifdef CORNERS_READ
varying float reach;     // how much of the main light nothing keeps from it
uniform float Floor;     // the height of the one below it
uniform vec4 OnFloor;    // where a place in the room is on the canvas of the shadows
#endif
void add_lamp(vec4 lamp, vec3 colour, vec3 at) {
    vec3 way = lamp.xyz - at;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    vec3 there = colour * (part * part);
    lamps += there;
    from.xyz += way / far * dot(there, vec3(0.35, 0.5, 0.15));
}
#else
varying vec3 shed;       // the light on it
#ifdef AROUND
varying vec3 toward;     // and the way to the eye (around_shaders.h)
uniform vec3 Fresh[2];   // the coldest and the warmest green of a blade
#endif
#endif
void main() {
    vec3 at = place();
    if (wooden.x > 5.5) at = vec3(0.0);  // wood that only throws shadows: all corners in one place
#ifdef FULL
    // A tree is higher than whatever flies there.
    float left = at.z < 26.0 ? 1.0 - 0.6 * mark_above(at.xy) : 1.0;
#endif
    at += Lean * high;
#ifdef FULL
    // An eye below the crowns would see the dark inside of each as a smooth ball under its leaves. So that is flat then, and black. Only its lower
    // edge moves: the upper one of a bush on the ground would stand out over the leaves.
    float under = shape > 1.5 && shape < 2.5 ? along * Low * (1.0 - smoothstep(80.0, 160.0, EyeAt.z)) : 0.0;
    at.z += under * 0.8 * max(40.0 - at.z, 0.0) * smoothstep(12.0, 20.0, at.z);
#endif
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = vec4(across, along, shape + form * 0.09, own);
    int first = int(colours + 0.5) * 4;
    float bright = clamp(own * 0.92 + 0.20 * light, 0.0, 1.0);
    tint = Colours[first];
    heart = Colours[first + 3].rgb;
    if (shape < 0.5) {
        on.xy *= vec2(1.25, 1.06);
        // Its underside is pale.
        tint.rgb = mix(mix(tint.rgb, Colours[first + 1].rgb, bright), Colours[first + 2].rgb, along * (0.16 + 0.36 * own));
        tint.rgb = mix(tint.rgb, Colours[first + 3].rgb, smoothstep(0.15, 1.0, turned) * (0.20 + 0.45 * along));
    } else if (shape < 1.5) {
        // Wood has its colours from its picture (kWood).
        on = vec4(bark.xy, shape + wooden.x * 0.1 + bark_sort() * 0.01, wooden.w);
        tint = vec4(bark.zw, wooden.yz);
        heart = grows;
        if (wooden.x > 4.5) heart = mix(vec3(0.24, 0.63, 0.36), vec3(0.67, 0.90, 0.36), bark.w * 0.7);  // a blade of grass, as on the meadow (colour_of)
#ifdef FULL
        if (wooden.x > 4.5) heart = toned(heart, vec3(1.0));
#endif
#ifdef AROUND
        if (wooden.x > 4.5) heart = mix(Fresh[0], Fresh[1], bark.w * 0.7);
#endif
    } else {
        on.y = along * 2.0 - 1.0;
        if (shape < 2.5) tint = vec4(tint.rgb * 0.45, tint.a * 8.0);
        else if (shape < 6.5) tint.rgb = mix(mix(tint.rgb, Colours[first + 1].rgb, min(bright * 2.0, 1.0)), Colours[first + 2].rgb, max(bright * 2.0 - 1.0, 0.0));
        else tint.rgb = mix(tint.rgb, Colours[first + 1].rgb, own);
        // Straw keeps the colour of the cactus spines even when the last leaf palette
        // changes to the bare branches of autumn.
        if (shape == 6.0 && colours == 14.0) tint.rgb = Colours[31].rgb * (0.24 + own * 0.66);
    }
#ifdef FULL
    // Blossoms keep more of their own colours.
    vec3 family = vec3(shape > 2.5 && shape < 5.5 ? 0.5 : 0.65, 1.15, 1.0);
    if (shape < 0.5 || shape > 1.5) {
        tint.rgb = toned(tint.rgb, family) * left;
        heart = toned(heart, family) * left;
        left = 1.0;
    }
#endif
    normal = normalize(normal + vec3(kDownwind, 0.0) * (turned * 0.35));
    float open = mix(light, 1.0, 0.24 * Night.z);  // boughs and trunks are told apart in the dark, too
#ifdef FULL
    // Then crowns are light at their tops and nearly black below, so that each stands before the next one. Bushes are lower.
#ifdef AMONG
    float under_it = max(high - 45.0, 14.0);  // Each hangs at a height of its own around Link.
#else
    const float under_it = 42.0;
#endif
    if (shape < 0.5) open *= mix(1.0, mix(0.90, 0.06 + (1.40 - 0.30 * clamp(Night.x - 4.0, 0.0, 1.0)) * smoothstep(under_it, under_it + 42.0, at.z), smoothstep(20.0, 30.0, at.z)), Low);
    else if (shape < 1.5) open *= 1.0 - 0.30 * Low;
    open *= (1.0 - 0.9 * under) * left;
#endif
    facing = vec4(normal, open);
#ifdef FULL
    toward = EyeAt - at;
#ifdef CORNERS_READ
    reach = still_at(at.xy, max(at.z - Floor, 0.0) + 14.0).x;  // as in kPlantFull
    find_kept(OnFloor.xy + at.xy * OnFloor.zw, max(at.z - Floor, 0.0));
#endif
    lamps = vec3(0.0);
    from = vec4(0.0, 0.0, 0.01, moonlight(at.xy));
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i], LampColour[i].rgb * (1.0 - kept_first[i]), at);
    for (int i = 0; i < 4; i++) add_lamp(LampAt[i + 4], LampColour[i + 4].rgb * (1.0 - kept_second[i]), at);
    vec3 sunny = sun_on(at) * (1.0 - Shaded.x);
#ifdef CORNERS_READ
    if (sunny.g > 0.0) sunny *= comes_in(at.xy, max(at.z - Floor, 0.0) + 4.0);
#endif
    lamps += sunny;
    from.xyz += SunWay * dot(sunny, vec3(0.35, 0.5, 0.15));
#else
    leveled = 0.72;  // as in kPlantFull
    // In a dark room there is only the light of lamps, as in the game's own pictures.
    vec3 comes = dull_light(at, normal, open * Strength.z, mix(open, 1.0, 0.3) * (1.0 - 0.75 * Shaded.x) * moonlight(at.xy), 0.35) + least_on(normal);
#ifdef AROUND
    comes = (comes + sun_on(at)) * (at.z < 26.0 ? 1.0 - 0.6 * mark_above(at.xy) : 1.0);
    toward = EyeAt - at;
#endif
    shed = limited(comes) * (1.0 - Shaded.y);
#endif
}
)";

// How far inside its shape a pixel lies, in halves of its width, and how much light the shape itself lets there.
constexpr const char* kPlantShape = R"(
varying vec4 on;
varying vec4 tint;
varying vec4 facing;
uniform vec4 Canvas;     // the last two: how many pixels of the target show one of the game
float shade = 1.0;
float spot = 0.0;        // how much of the colour of its heart is there
// A round leaf around `middle`, whose outer end is higher: 1 in its middle and 0 at its edge
float leaflet(vec2 at, vec2 middle, vec2 size, float rises) {
    at -= middle;
    at.y -= at.x * rises;
    return 1.0 - length(at / size);
}
// Leaves that are not simply pointed (LeafForm), seen from their middle to one side
float inside_other(vec2 at) {
    if (on.z < 0.15) {
        // Two pairs along a twig and one at its end. Each is round, and dark where the next one covers it.
        float low = leaflet(at, vec2(0.52, 0.34), vec2(0.46, 0.18), 0.15), next = leaflet(at, vec2(0.36, 0.59), vec2(0.34, 0.17), 0.30);
        float end = leaflet(at, vec2(0.0, 0.80), vec2(0.30, 0.20), 0.0), seen = end > 0.0 ? end : next > 0.0 ? next : low;
        shade = (0.50 + 0.56 * smoothstep(0.0, 0.50, seen)) * (0.80 + 0.26 * at.y);
#ifndef FULL
#ifndef AROUND
        shade = 0.3 + 0.7 * shade;  // less of it is left in a small picture
#endif
#endif
        return max(max(low, next), end) * 0.40;
    }
    // Three points, each with a vein
    float beyond = (at.y - 0.42 - (at.x - 0.50) * 0.30) / 0.17, away = (at.x - 0.46) / 0.54, up = (at.y - 0.58) / 0.46;
    float tip = 1.0 - up * up - at.x / 0.46, side = 1.0 - away * away - abs(beyond), body = leaflet(at, vec2(0.0, 0.34), vec2(0.44, 0.22), 0.0);
    float vein = min(at.x * 1.6, abs(beyond) * 0.35 + step(0.95, at.x));
    shade = (0.66 + 0.36 * smoothstep(0.10, 0.80, at.y)) * (1.0 + 0.26 * (1.0 - smoothstep(0.03, 0.12, vein)));
    return max(max(tip * 0.44, side * 0.34), body * 0.44);
}
// Those of the other trees in the forest
// Small leaves shine less: each of them would be a white dot.
float slick() { return on.z > 0.25 && on.z < 0.5 ? 0.42 : 1.0; }
float inside_forest(vec2 at) {
    float aside = abs(at.x);
    if (on.z < 0.32) {
        // Narrow leaves hang along a twig on both sides of it, each over the next one.
        float turn = fract(at.y * 3.4 + 0.5 * step(0.0, at.x)), left = 0.09 - aside;
        shade = 0.62;
        for (int i = 0; i < 2; i++) {
            float part = (turn + 1.0 - float(i)) / 1.75, leaf = 0.30 * min(part * 5.0, 1.0) * sqrt(max(1.0 - part, 0.0)) - abs(aside - 0.10 - (0.86 - 0.24 * part) * part);
            if (leaf > left || (i > 0 && leaf > 0.0)) shade = 0.62 + 0.46 * part;
            left = max(left, leaf);
        }
        return left;
    }
    if (on.z < 0.41) {
        // Needles on a twig. On a small screen it is whole.
        float outline = min(0.50 + 2.2 * at.y, 1.0) * pow(max(1.02 - at.y, 0.0), 0.62), gap = clamp(tint.a * Canvas.z * 0.5 - 0.6, 0.0, 1.0) * (1.0 - 2.0 * abs(fract(at.y * 7.0 - aside * 1.7) - 0.5));
        shade = (0.60 + 0.42 * smoothstep(0.1, 0.9, at.y)) * (1.0 - 0.34 * gap * smoothstep(0.08, 0.30, aside)) * (0.86 + 0.20 * smoothstep(0.0, 0.6, aside / max(outline, 0.05)));
        return outline * (1.0 - 0.30 * gap) - aside;
    }
    // Round lobes, and a vein
    float lobe = 0.5 + 0.5 * cos(6.2832 * (at.y * 3.4 - 0.05 - aside * 0.45)), up = max(at.y - 0.56, 0.0) / 0.46;
    shade = (0.56 + 0.46 * smoothstep(0.15, 0.85, at.y)) * (1.20 - 0.20 * smoothstep(0.02, 0.10, aside)) * (0.88 + 0.16 * lobe);
    return 0.70 * smoothstep(-0.10, 0.52, at.y) * sqrt(max(1.0 - up * up, 0.0)) * (0.62 + 0.38 * lobe) - aside;
}
// What winter puts in the place of blossoms (LeafForm)
float of_winter(float far) {
    if (on.z < 4.31) {
        // Snow, as round as the clumps around it leave it, with a soft edge
        shade = 1.0 - 0.035 * smoothstep(0.35, 1.0, far) - 0.03 * on.y;
        return 0.96 - far - 0.07 * sin(atan(on.y, on.x + 0.0001) * 3.0 + on.w * 40.0);
    }
    // Three berries that touch each other, each with a light on it
    float best = -1.0, turn = on.w * 6.0;
    vec2 at = vec2(0.0);
    for (int i = 0; i < 3; i++) {
        vec2 to = on.xy - 0.50 * vec2(cos(turn), sin(turn));
        float left = 0.48 - length(to);
        if (left > best) {
            best = left;
            at = to;
        }
        turn += 2.094;
    }
    shade = 0.45 + 0.62 * smoothstep(0.0, 0.30, best);
    spot = 0.85 * smoothstep(0.17, 0.06, length(at + vec2(0.13, 0.15)));
    return best;
}
float inside() {
    shade = 1.0;
    spot = 0.0;
    if (on.z > 0.05 && on.z < 0.25) return inside_other(vec2(abs(on.x), on.y));
    if (on.z > 0.25 && on.z < 0.5) return inside_forest(on.xy);
    if (on.z < 0.5) {
        // Broad above its middle, pointed at its tip, and dark where others hang over it
        float after = clamp((on.y - 0.40) / 0.60, 0.0, 1.0), aside = abs(on.x);
        float left = min((1.0 - after) * (1.0 + 0.8 * after), on.y * 2.75) - aside;
        shade = 0.52 + 0.50 * smoothstep(0.20, 0.80, on.y);
        shade *= 1.0 - 0.16 * (1.0 - smoothstep(0.03, 0.12, aside));
#ifdef FULL
        // Veins that run to the tip
        shade *= 0.95 + 0.07 * smoothstep(0.10, 0.45, abs(fract((on.y - aside * 0.30) * 6.0) - 0.5));
#endif
        shade += 0.16 * smoothstep(0.30, 0.10, left) * smoothstep(0.45, 0.75, on.y);
        return left;
    }
    if (on.z < 1.5) return 1.0;
    float far = length(on.xy);
    if (on.z < 2.5) return 1.0 - far;
    if (on.z > 4.25 && on.z < 4.5) return of_winter(far);
    if (on.z < 5.5) {
        // Petals are darker towards the heart, and where one of them meets the next.
        float five = step(on.z, 4.5), petal = abs(cos(atan(on.y, on.x + 0.0001) * mix(4.0, 2.5, five) + on.w * 9.0));
        spot = 1.0 - smoothstep(0.20, 0.32, far);
        shade = mix((0.60 + 0.46 * smoothstep(0.20, 0.85, far)) * (0.66 + 0.34 * smoothstep(0.0, 0.55, petal)), 1.0, spot);
        return mix(0.42, 0.66, five) + mix(0.58, 0.34, five) * sqrt(petal) - far;
    }
    if (on.z < 6.75) {
        if (on.z > 6.25) return 1.0;  // a thorn, petal or stone
        // At 3, 8 and 13 of the fifteen steps along the rib, where the long thorns begin.
        vec2 star = vec2(on.x * 2.05, (fract(on.y * 1.5 + 0.4) - 0.5) * 5.2);
        float rays = abs(cos(atan(star.y, star.x + 0.0001) * 2.5 + 0.8));
        spot = smoothstep(0.0, 0.45, 0.35 + 1.25 * rays * rays * rays * rays - length(star));
        shade = mix(1.0 - 0.62 * on.x * on.x, 1.0, spot);
        return 1.0;
    }
    // A stave is round, with fibres along it.
    float fibre = sin(on.x * 6.0 + sin(on.y * 2.5 + on.w * 30.0) * 1.1 + on.w * 19.0);
    shade = (1.06 - 0.34 * on.x * on.x) * (0.88 + 0.16 * fibre);
    return 1.0 - abs(on.x);
}
)";

constexpr const char* kPlantFull = R"(
varying vec3 heart;
varying vec3 lamps;
varying vec4 from;
varying vec3 toward;
uniform vec2 Shaded;
uniform vec4 SunFall;    // the last: how much a shadow takes of the main light
#ifdef CORNERS_READ
varying float reach;
#else
uniform float Floor;     // the height of the one below it
#endif
uniform float There;     // less than 1 while one tree takes the place of another (grove.h)
)";
constexpr const char* kPlantFullMain = R"(
void main() {
    if (on.z > 0.95 && on.z < 1.55) {
        show_wood();
        return;
    }
    float there = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 normal = normalize(facing.xyz), way = normalize(from.xyz), eye = normalize(toward), back = reflect(-eye, normal), colour = mix(tint.rgb, heart, spot) * shade;
    // On the flight to the hero some leaves come right before the lens. There they hardly shine, and those on edge are not there, or they would
    // be long light blades across the picture. The game's own camera is never so close.
    float apart = smoothstep(50.0, 200.0, length(toward));
    if (on.z < 5.5) there *= max(smoothstep(0.16, 0.44, abs(dot(eye, normal))), apart);
    float open = facing.w * shade, key = mix(open, 1.0, 0.2) * from.w;
#ifndef CORNERS_READ
    // Most of its own leaves do not count, or it would be dark on all sides but one.
    vec3 at = EyeAt - toward;
    float reach = still_at(at.xy, max(at.z - Floor, 0.0) + 14.0).x;
#endif
    sunned = 1.0 - SunFall.w * (1.0 - reach * (1.0 - Shaded.x));
    find_sky(0.8, 1.0);
    float wet = on.z < 0.5 ? 0.55 : on.z < 2.5 ? 0.0 : on.z < 5.5 ? 0.12 : on.z < 6.5 ? 0.45 : 0.20;
    dull = Ambient * (skyed * open * Strength.z) + key_there() * (by_key(normal) * key) + lamps * ((max((dot(normal, way) + 0.35) / 1.35, 0.0) * 0.8 + 0.2) * mix(open, 1.0, 0.4)) + least_on(normal);
    shine = Key * (narrow(dot(back, KeyShine), 26.0) * key * sunned) + lamps * narrow(dot(back, way), 16.0);
    if (Night.z + Soaked.x > 0.0 && on.z < 0.5) {
        // Water stands on it: a second, small and hard light in the first one.
        shine += (Key * (narrow(dot(back, KeyShine), 240.0) * key) + lamps * narrow(dot(back, way), 160.0)) * (slick() * (Night.z > 0.0 ? 2.5 : 4.0 * Soaked.x));
        // It shows the clouds as well, most of them where one looks along the leaf.
        float along = 1.0 - max(dot(eye, normal), 0.0);
        shine += Ambient * ((Night.z * Night.y + 0.8 * Soaked.x) * open * slick() * (0.08 + 1.1 * along * along));
        colour *= 1.0 - 0.22 * (Night.z + Soaked.x) * open;
    }
    shine *= 0.3 + 0.7 * apart;
    vec3 lit = finished(colour, normal, wet * open, 0.0);
    gl_FragColor = shown(lit * (1.0 - Shaded.y), there * There);
}
)";

// For their pictures (plant_page.h). They have the colours of their area already, so that the scene need not find them for every pixel.
// The page has no wind, rain, lamps or shadows of its own, so its corners and pixels leave all of those out.
constexpr const char* kPlantPageVertex = R"(
uniform vec3 Ambient;
uniform vec4 Strength;
uniform vec4 Colours[60]; // and in the first of a plant half the width of a leaf
varying vec4 on;         // across and along a shape, which one it is, and its own number
varying vec4 tint;       // its colour, and half its width in pixels of the game
varying vec3 heart;      // the colour of the middle of a blossom, or of spines
varying vec4 facing;     // its normal, and light from above
varying vec3 shed;       // the light on it
void main() {
    vec3 normal;
    normal.xy = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.0));
    float open = in_Colour.b;
    float numbers = floor(in_Colour.a * 255.0 + 0.5);
    float shape = take(numbers, 8.0), colours = numbers;
    float across = 0.0, along = 0.0, own = 0.0, form = 0.0;
    if (shape > 0.5 && shape < 1.5) {
        take_wood(normal);
    } else {
        numbers = in_TextureCoord.x;
        across = take(numbers, 8.0) / 3.0 - 1.0;
        along = take(numbers, 16.0) / 15.0;
        own = take(numbers, 64.0) / 64.0;
        numbers = in_TextureCoord.y;
        take(numbers, 32.0);
        take(numbers, 64.0);
        take(numbers, 8.0);
        take(numbers, 16.0);
        form = numbers;
    }
    vec3 at = wooden.x > 5.5 ? vec3(0.0) : in_Position;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = vec4(across, along, shape + form * 0.09, own);
    int first = int(colours + 0.5) * 4;
    float bright = clamp(own * 0.92 + 0.20 * open, 0.0, 1.0);
    tint = Colours[first];
    heart = Colours[first + 3].rgb;
    if (shape < 0.5) {
        on.xy *= vec2(1.25, 1.06);
        tint.rgb = mix(mix(tint.rgb, Colours[first + 1].rgb, bright), Colours[first + 2].rgb, along * (0.16 + 0.36 * own));
    } else if (shape < 1.5) {
        float sort = colours - (colours > 6.5 ? 7.0 : 1.0);
        on = vec4(bark.xy, shape + wooden.x * 0.1 + sort * 0.01, wooden.w);
        tint = vec4(bark.zw, wooden.yz);
        heart = grows;
        if (wooden.x > 4.5) heart = mix(vec3(0.24, 0.63, 0.36), vec3(0.67, 0.90, 0.36), bark.w * 0.7);
    } else {
        on.y = along * 2.0 - 1.0;
        if (shape < 2.5) tint = vec4(tint.rgb * 0.45, tint.a * 8.0);
        else if (shape < 6.5) tint.rgb = mix(mix(tint.rgb, Colours[first + 1].rgb, min(bright * 2.0, 1.0)), Colours[first + 2].rgb, max(bright * 2.0 - 1.0, 0.0));
        else tint.rgb = mix(tint.rgb, Colours[first + 1].rgb, own);
        if (shape == 6.0 && colours == 14.0) tint.rgb = Colours[31].rgb * (0.24 + own * 0.66);
    }
    facing = vec4(normalize(normal), open);
    vec3 comes = Ambient * open;
    float most = max(comes.r, max(comes.g, comes.b));
    shed = comes * (Strength.x / (1.0 + 0.72 * max(most - 1.0, 0.0)));
}
)";
constexpr const char* kPlantPageLight = R"(
uniform vec3 Ambient, Key, KeyFrom, KeyShine;
uniform vec4 Strength;
float narrow(float turned, float power) { turned = clamp(turned, 0.0, 1.0); return turned / (power - power * turned + turned); }
)";
constexpr const char* kPlantPlain = R"(
varying vec3 heart;
varying vec3 shed;
uniform vec3 Wet;        // how wet they are, and from where one sees them: the cosine and the sine of the angle
uniform vec3 Gleam;      // what shines on dry ones
)";
constexpr const char* kPlantPlainMain = R"(
void main() {
    if (on.z > 0.95 && on.z < 1.55) {
        show_wood();
        return;
    }
    float there = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    // By day the light gets between the leaves.
    vec3 lit = toned(mix(tint.rgb, heart, spot) * shed * (shade * (Wet.x > 0.0 || on.z > 5.5 ? shade : 1.0)), vec3(0.65, 1.15, 1.0));
    vec3 normal = normalize(facing.xyz), eye = vec3(0.0, Wet.zy), back = reflect(-eye, normal);
    float open = facing.w * shade, sun = dot(back, KeyShine), bright = narrow(sun, 26.0);
    if (Wet.x > 0.0 && on.z < 0.5) {
        // They show the sky, most of it where one looks along a leaf, and the moon.
        float along = 1.0 - max(dot(eye, normal), 0.0);
        float seen = Ambient.r * 0.7 * (0.08 + 1.1 * along * along) + Key.r * (bright + 2.5 * narrow(sun, 240.0));
        lit = lit * (1.0 - 0.22 * Wet.x * open) + seen * 0.6 * slick() * open * open * Wet.x * Strength.x;
    }
    // The same gloss as in kPlantFull
    float gloss = on.z < 0.5 ? 0.55 : on.z < 2.5 ? 0.0 : on.z < 5.5 ? 0.12 : on.z < 6.5 ? 0.45 : 0.20;
    lit += (1.0 - 0.5 * lit) * (1.0 - exp(-bright * gloss * open * mix(open, 1.0, 0.2) * Gleam));
    gl_FragColor = shown(shoulder(lit), there);
}
)";

// Its shadow on a floor, away from the main light or from a lamp. For that it stands upright.
constexpr const char* kPlantShadeVertex = R"(
uniform vec4 From;      // of the main light the way of the shadow for one pixel of height. Of a lamp its place, height over the floor, 1 / its reach
uniform float Floor;    // its height
uniform vec4 Shade;
varying vec4 on;
varying vec4 tint;
varying vec4 facing;
varying vec4 dark;
void main() {
    vec3 at = place();
    float tall = at.z - Floor + high * 1.15;
    on = vec4(across, along, shape + form * 0.09, own);
    if (shape < 0.5) on.xy *= vec2(1.25, 1.06);
    if (shape > 1.5) on.y = along * 2.0 - 1.0;
    tint = vec4(shape > 1.5 ? 20.0 : 3.0);
    facing = vec4(1.0);
    dark = Shade;
    if (wooden.x > 1.5 && wooden.x < 2.5) at = vec3(0.0);  // the ground at its foot: all corners in one place
    if (From.z <= 0.0) {
        at.xy += From.xy * tall;
    } else {
        vec2 way = at.xy - From.xy;
        float far = max(length(way), 1.0), part = max(1.0 - far * far * From.w * From.w, 0.0);
        dark *= min(part * part * 1.6, 1.0) * smoothstep(8.0, 14.0, far);
        at.xy += way / far * (tall * clamp(far / From.z * 0.55, 0.3, 1.5));
    }
    gl_Position = gm_Matrices[4] * vec4(at.xy, 0.0, 1.0);
}
)";
constexpr const char* kPlantShadeFragment = R"(
varying vec4 dark;
void main() { gl_FragColor = dark * clamp(inside() * tint.a + 0.5, 0.0, 1.0); }
)";

// Upside down below its feet, for floors that mirror.
constexpr const char* kPlantMirroredVertex = R"(
uniform vec3 Lean;
uniform float Floor;
uniform float Capped;   // the row of colours that is snow, which lies on top and is not seen from below, or -1
uniform vec4 Colours[60];
varying vec4 on;
varying vec4 tint;
varying vec4 facing;
void main() {
    vec3 at = place();
    at.z = Floor * 2.0 - at.z;
    at -= Lean * high;
    if (abs(colours - Capped) < 0.5 || (wooden.x > 1.5 && wooden.x < 2.5)) at = vec3(0.0);  // all corners in one place
    on = vec4(across, along, shape + form * 0.09, own);
    if (shape < 0.5) on.xy *= vec2(1.25, 1.06);
    if (shape > 1.5) on.y = along * 2.0 - 1.0;
    int first = int(colours + 0.5) * 4;
    bool hollow = shape > 1.5 && shape < 2.5;
    tint = vec4(mix(Colours[first].rgb, Colours[first + 1].rgb, own) * (hollow ? 0.5 : 1.0), Colours[first].a * (hollow ? 8.0 : 1.0));
    facing = vec4(normal, light);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
}
)";
constexpr const char* kPlantMirroredFragment = R"(
void main() { gl_FragColor = vec4(tint.rgb * facing.w, 1.0) * clamp(inside() * tint.a * 2.0 + 0.5, 0.0, 1.0); }
)";

}  // namespace beyond
