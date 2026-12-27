// The shaders of the meadow. meadow.h says what its cards carry: all corners of one lie at its root, and the shader unfolds it there, as the
// wind and whoever walks through the grass have bent it. Its pixels then find the blades on it, so that a tuft costs four corners.
//
// A blade is as long as before when it bends, so its tip comes down. Gusts run over the fields as lighter waves, because blades that lean
// show the sky on their backs. Where the player has walked they lie along his way, and get up again slowly.
//
// That is what the better qualities do. The others show pictures of cards (meadow_pictures.h), with the shader of plants (plant_page_shaders.h).
#pragma once

namespace beyond {

// After kGrowing
constexpr const char* kMeadowCorner = R"(
uniform vec3 Walker;     // where the player walks
#ifdef FULL
uniform vec3 Steps[12];  // where he has walked, the last place first, and how much the grass still lies there (trail.h)
#endif
vec4 spread = vec4(0.0); // across a card and up, both in its own measure, and its colour from 0 to 1 and number
vec4 sizes = vec4(0.0);  // half its width and its length in pixels, how far its tip is aside, and its kind with its count of blades
float kind = 0.0, count = 0.0, number = 0.0, sheen = 0.0;
vec2 corner = vec2(0.0); // from -1 to 1 across, and from 0 to 1 up
// How far its tip is from the place above its root
vec2 bent(float lean) {
    vec2 root = in_Position.xy, way = root - Walker.xy;
    float time = Wind.x, tall = high / 9.0, blow = gust(root, time) * Wind.y;
    float beat = sin(time * 0.085 + root.x * 0.12 + number * 4.0);
    vec2 to = kDownwind * (tall * sqrt(tall) * (Wind.y * 0.5 + 2.2 * blow + 0.8 * beat * (0.3 * Wind.y + blow)));
    to.x += lean;
    sheen = blow;
#ifdef FULL
    float lies = 0.0;
    vec2 along = vec2(0.0);
    for (int i = 0; i < 11; i++) {
        vec2 step = Steps[i].xy - Steps[i + 1].xy, from = root - Steps[i + 1].xy;
        float part = clamp(dot(from, step) / max(dot(step, step), 0.01), 0.0, 1.0);
        float here = mix(Steps[i + 1].z, Steps[i].z, part) * (1.0 - smoothstep(3.5, 9.0, length((from - step * part) * vec2(1.0, 1.3))));
        if (here > lies) {
            lies = here;
            along = step / max(length(step), 0.01);
        }
    }
    to = mix(to, (along + vec2((number - 0.5) * 0.9, 0.0)) * high * 0.85, lies * 0.9);
    sheen += lies * 1.2;
#endif
    // Those beside him give way.
    float near = (1.0 - smoothstep(5.0, 13.0, length(way * vec2(1.0, 1.7)))) * Walker.z;
    to += vec2(clamp(way.x * 0.4, -1.0, 1.0) * 0.5, 0.17) * (high * near);
    float far = length(to), most = high * 0.93;
    return far > most ? to * (most / far) : to;
}
// The place of this corner. `up` is what a pixel of height adds to it.
vec3 unfold(vec3 up) {
    float shape = floor(in_Colour.a * 255.0 + 0.5), size = in_TextureCoord.x;
    kind = take(shape, 8.0);
    float turn = take(shape, 4.0);
    count = shape + 1.0;
    float wide = take(size, 64.0) / 8.0;
    high = take(size, 128.0) / 8.0;
    number = size / 63.0;
    corner = vec2(turn > 0.5 && turn < 2.5 ? 1.0 : -1.0, turn > 1.5 ? 1.0 : 0.0);
    spread = vec4(corner, in_Colour.r, number);
    // Dry grass has the shape of fresh grass, and colours of its own.
    if (kind > 6.5) {
        kind = 0.0;
        spread.z += 2.0;
    }
    sizes = vec4(wide, high, 0.0, kind * 8.0 + shape);
    vec3 at = in_Position;
    if (kind > 4.5 && kind < 5.5) {
        // It lies on the ground.
        sheen = 0.0;
        spread.y = corner.y * 2.0 - 1.0;
        // Stones and moss keep their light side where it is.
        float way = shape > 3.5 ? 0.0 : number * 6.28;
        vec2 there = vec2(spread.x * wide, spread.y * high * 0.5);
        return at + vec3(there.x * cos(way) - there.y * sin(way), there.x * sin(way) + there.y * cos(way), 0.2);
    }
    if (kind > 3.5) {
        sheen = 0.0;
        // Whoever steps on a stump comes after it.
        return at + vec3(corner.x * wide, kind > 5.5 ? 7.0 : 0.0, 0.0) + up * (corner.y * high);
    }
    float lean = (floor(in_Colour.b * 255.0 + 0.5) - 128.0) / 16.0;
    vec2 to = bent(lean);
    float stands = sqrt(max(high * high - dot(to, to), 0.0));
    if (kind > 0.5 && kind < 2.5) {
        // On top of its stem
        spread.y = corner.y * 2.0 - 1.0;
        return at + vec3(to.x + corner.x * wide, to.y, 0.0) + up * (stands + spread.y * wide);
    }
    sizes.z = to.x;
#ifdef FULL
    lean = to.x;
#endif
    spread.x *= wide * (count > 1.5 ? 1.25 : 1.0) + abs(lean) * 0.25 + 0.7;
    return at + vec3(to * corner.y, 0.0) + vec3(spread.x, 0.0, 0.0) + up * (stands * corner.y);
}
)";

constexpr const char* kMeadowVertex = R"(
uniform vec3 Lean;       // what a pixel of height adds to the place of what stands like a card
uniform vec4 OnFloor;    // a place in the room times the last two plus the first two is its place on a canvas of both floors, from 0 to 1
uniform float Low;       // whether one looks along the ground
varying vec4 on;         // those two of kMeadowCorner,
varying vec4 card;
varying vec4 ground;     // its root on that canvas, and how much of the lamps' light is that of the ones in each channel of the shadows,
varying vec4 shed;       // the light of the lamps, and how much of the main light it gets,
varying vec4 air;        // and light from above, how much it shows its back, and its place in the room
#ifdef CORNERS_READ
varying vec2 reach;      // what still_at says of its root
uniform float Level;
#endif
const vec3 kUp = vec3(0.0, 0.30, 0.954);  // as blades have it, more or less
float comes(vec4 lamp, vec3 root) {
    vec3 way = lamp.xyz - root;
    float far = max(length(way), 1.0), near = far * lamp.w, part = max(1.0 - near * near, 0.0);
    return part * part * (max((dot(kUp, way) / far + 0.35) / 1.35, 0.0) * 0.8 + 0.2);
}
void main() {
    vec3 at = unfold(Lean);
    // Whoever looks along the ground from low down sees the tufts behind the player around his head, dark before the light path. They are short then.
    float behind = 1.0 - smoothstep(20.0, 36.0, length((in_Position.xy - Walker.xy) * vec2(1.0, 0.7) + vec2(0.0, 42.0)));
    at = mix(at, in_Position, vec3(0.25, 0.62, 0.62) * (behind * Low * Walker.z * (1.0 - smoothstep(130.0, 230.0, EyeAt.z))));
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = spread;
    card = sizes;
    vec3 root = in_Position + vec3(at.x - in_Position.x, 0.0, 2.0);
    float open = in_Colour.g;
    air = vec4(open * Strength.z, sheen, root.xy);  // in a dark room there is only the light of lamps
#ifdef CORNERS_READ
    reach = still_at(root.xy, 34.0 - 34.0 * Level);
#endif
    ground = vec4(OnFloor.xy + root.xy * OnFloor.zw, 0.0, 0.0);
    find_kept(ground.xy, 0.0);
    vec3 sum = vec3(0.0);
    vec2 share = vec2(0.0);
    for (int i = 0; i < 4; i++) {
        vec3 there = LampColour[i].rgb * (comes(LampAt[i], root) * (1.0 - kept_first[i]));
        sum += there;
        // In the storm two lamps share a channel of the shadows.
        float much = dot(there, vec3(0.35, 0.5, 0.15));
        if (i == 0 || i == 2) share.x += much;
        else share.y += much;
    }
    for (int i = 0; i < 4; i++) sum += LampColour[i + 4].rgb * (comes(LampAt[i + 4], root) * (1.0 - kept_second[i]));
    ground.zw = share / max(dot(sum, vec3(0.35, 0.5, 0.15)), 0.001);
    sum += sun_on(root) * mix(open, 1.0, 0.6);
    shed = vec4(sum, mix(KeyFrom.z * 1.03, dot(kUp, KeyFrom), Rain) * mix(open, 1.0, 0.4));  // by day as much as the ground
}
)";

// What a card shows at a pixel: the colour without any light, and how much of the pixel is covered.
constexpr const char* kMeadowShape = R"(
varying vec4 on;
varying vec4 card;
uniform vec4 Canvas;     // the last two: how many pixels of the target show one of the game
uniform float Rain;
float glint = 0.0;       // where a wet blade shows the sky
float glows = 0.0;       // light of its own
float keeps = 0.0;       // how much of its colour it keeps in any light
float random(float which) { return fract(sin(which * 12.9898 + on.w * 78.233) * 437.5453); }
// One of the blades of a card. `seen` says where on it that is: along it, across it from -1 to 1, and its own number.
float blade(float which, float count, out vec3 seen) {
    float own = random(which), other = fract(own * 57.31), many = step(1.5, count), up = on.y;
    float base = ((which + 0.2 + 0.6 * own) / count * 2.0 - 1.0) * card.x * many;
    // They begin in different rows, and their roots are lost in the dark between them.
    float below = 0.16 * fract(own * 23.7) * many, along = (up - below) / (mix(1.0, (0.62 + 0.38 * other) * (1.0 - 0.25 * abs(base) / card.x), many) - below);
    float middle = base + (base * 0.28 + (other - 0.5) * 1.3) * along * along * many + card.z * (up * up - up);
    float thick = mix(card.x, 0.40 + 0.045 * card.y, many) * (1.0 - along * along) * (0.8 + 0.2 * along);
    seen = vec3(along, (on.x - middle) / max(thick, 0.05), own);
    if (along <= 0.0 || along >= 1.0) return 0.0;
    return clamp((thick - abs(on.x - middle)) * Canvas.z + 0.5, 0.0, min(thick * Canvas.z * 2.0, 1.0)) * smoothstep(0.0, 0.24, along);
}
vec3 colour_of(vec3 seen, float hue) {
    vec3 root = mix(vec3(0.05, 0.24, 0.15), vec3(0.12, 0.33, 0.11), hue), tip = mix(vec3(0.24, 0.63, 0.36), vec3(0.67, 0.90, 0.36), hue);
    if (hue > 1.5) {
        root = mix(vec3(0.24, 0.19, 0.09), vec3(0.30, 0.27, 0.11), hue - 2.0);
        tip = mix(vec3(0.80, 0.66, 0.36), vec3(0.78, 0.78, 0.40), hue - 2.0);
    }
    float up = seen.x;
    // It is folded along its middle, and one half lies in the light.
    return mix(root, tip, up * (0.45 + 0.55 * up)) * ((0.86 + 0.26 * seen.z) * (1.0 + 0.13 * clamp(seen.y * -4.0, -1.0, 1.0)));
}
vec4 blades(float count) {
    float up = on.y, hue = on.z > 1.5 ? on.z : clamp(on.z, 0.0, 1.0);
    vec3 first, second;
    float place = ((on.x - card.z * (up * up - up)) / (card.x * (1.0 + 0.28 * up * up)) * 0.5 + 0.5) * count, number = clamp(floor(place), 0.0, count - 1.0);
    float there = blade(number, count, first);
    glint = smoothstep(0.35, 0.65, first.x) * (1.0 - smoothstep(0.75, 1.0, first.x)) * (1.0 - smoothstep(0.1, 0.6, abs(first.y))) * step(0.72, first.z);
    if (count < 1.5) return vec4(colour_of(first, hue), there);
    number += fract(place) > 0.5 ? 1.0 : -1.0;
    if (number < 0.0 || number > count - 0.5) return vec4(colour_of(first, hue), there);
    float beside = blade(number, count, second);
    vec3 front = colour_of(first, hue), back = colour_of(second, hue);
    // The one behind lies in the shade of the other.
    if (second.z > first.z) {
        front *= 0.70 + 0.30 * smoothstep(1.0, 2.2, abs(second.y));
        return vec4(mix(front, back, beside), max(there, beside));
    }
    back *= 0.70 + 0.30 * smoothstep(1.0, 2.2, abs(first.y));
    return vec4(mix(back, front, there), max(there, beside));
}
vec4 petals() {
    // Five of them. In the rain they are half closed.
    float own = on.z, close = 0.42 * Rain;
    vec2 at = vec2(on.x / (1.0 - close * (0.9 - 0.5 * on.y)), on.y - close * 0.35);
    float far = length(at), turn = atan(at.y, at.x) * 5.0 + on.w * 6.0 * (1.0 - Rain) - 1.57 * Rain, middle = abs(cos(turn * 0.5));
    // When it is dry they are round, with a fold along the middle of each and dark gaps between them.
    float petal = mix(0.44 + 0.54 * sqrt(middle), 0.70 + 0.28 * cos(turn), Rain);
    vec3 colour = own < 0.6 ? vec3(0.98, 0.97, 0.92) : own < 0.82 ? vec3(0.98, 0.66, 0.74) : vec3(0.60, 0.74, 0.98);
    colour *= mix((0.66 + 0.34 * smoothstep(0.15, 0.6, middle)) * (0.92 + 0.10 * on.y - 0.10 * smoothstep(0.90, 1.0, middle)), 1.0, Rain);
    colour = mix(colour * (0.70 + 0.36 * far), vec3(0.98, 0.78, 0.24), 1.0 - smoothstep(0.22, 0.32, length(at + vec2(0.0, close * 0.5))));
    return vec4(colour, clamp((petal - far) * card.x * Canvas.z + 0.5, 0.0, 1.0));
}
vec4 clover() {
    float far = length(on.xy), turn = atan(on.y, on.x), size = card.x * Canvas.z;
    if (on.z > 0.91) {
        // It blooms.
        vec3 colour = mix(vec3(0.95, 0.90, 0.93), vec3(0.86, 0.58, 0.72), smoothstep(-0.2, -0.8, on.y));
        return vec4(colour * (0.80 + 0.20 * cos(turn * 9.0) * smoothstep(0.2, 0.7, far)), clamp((0.74 + 0.08 * cos(turn * 9.0) - far) * size + 0.5, 0.0, 1.0));
    }
    float lobe = abs(cos(turn * 1.5 + on.w * 6.0)), edge = 0.42 + 0.58 * sqrt(lobe) - 0.12 * smoothstep(0.90, 1.0, lobe);
    vec3 colour = mix(vec3(0.14, 0.44, 0.22), vec3(0.36, 0.72, 0.34), far * lobe);
    // Every leaf has a pale mark.
    colour = mix(colour, vec3(0.64, 0.86, 0.58), 0.7 * smoothstep(0.10, 0.0, abs(far - 0.42 * edge - 0.08)) * smoothstep(0.35, 0.7, lobe));
    return vec4(colour, clamp((edge - far) * size + 0.5, 0.0, 1.0));
}
vec4 frond() {
    float up = on.y, aside = on.x - card.z * (up * up - up), wide = card.x * sin(3.14 * pow(up * 0.9 + 0.1, 0.75));
    float tooth = abs(fract(up * 7.0 - abs(aside) * 0.55) - 0.5) * 2.0;
    vec3 colour = mix(mix(vec3(0.05, 0.24, 0.14), vec3(0.10, 0.34, 0.14), on.z), mix(vec3(0.22, 0.56, 0.28), vec3(0.42, 0.70, 0.28), on.z), up);
    colour *= (0.72 + 0.36 * tooth) * (1.0 + 0.35 * (1.0 - smoothstep(0.1, 0.35, abs(aside))));
    return vec4(colour, clamp((max(wide * (0.30 + 0.75 * tooth), 0.22 * (1.0 - up)) - abs(aside)) * Canvas.z + 0.5, 0.0, 1.0));
}
// A cap on its stem. Those of the mines keep their colours in any light and shine a little by themselves, as the only cool things on brown rock.
vec4 mushroom() {
    float size = card.x * Canvas.z, which = card.w - 32.0;
    if (which < 0.5) {
        vec2 cap = vec2(on.x, (on.y - 0.52) / 0.48);
        float there = clamp(min(1.0 - length(cap), cap.y + 0.16) * size + 0.5, 0.0, 1.0);
        vec3 top = mix(vec3(0.44, 0.27, 0.17), vec3(0.74, 0.58, 0.40), on.z);
        vec3 colour = top * (0.70 + 0.45 * smoothstep(1.2, 0.0, length(cap - vec2(-0.30, 0.65))));
        float stalk = clamp((0.30 - 0.06 * on.y - abs(on.x)) * size + 0.5, 0.0, 1.0);
        vec3 stem = vec3(0.78, 0.72, 0.60) * (0.62 + 0.38 * smoothstep(0.55, 0.0, on.y)) * (1.0 - 0.35 * smoothstep(-0.2, 0.3, on.x));
        return vec4(mix(stem, colour, there), max(there, stalk));
    }
    vec3 below = which < 1.5 ? vec3(0.34, 0.16, 0.25) : which < 2.5 ? vec3(0.48, 0.19, 0.27) : which < 3.5 ? vec3(0.30, 0.24, 0.14) : vec3(0.04, 0.37, 0.40);
    vec3 dark = which < 1.5 ? vec3(0.55, 0.28, 0.33) : which < 2.5 ? vec3(0.64, 0.28, 0.22) : which < 3.5 ? vec3(0.42, 0.42, 0.18) : vec3(0.04, 0.54, 0.56);
    vec3 body = which < 1.5 ? vec3(0.79, 0.46, 0.38) : which < 2.5 ? vec3(0.86, 0.47, 0.26) : which < 3.5 ? vec3(0.78, 0.81, 0.29) : vec3(0.15, 0.84, 0.70);
    vec3 light = which < 1.5 ? vec3(0.89, 0.64, 0.46) : which < 2.5 ? vec3(0.98, 0.73, 0.33) : which < 3.5 ? vec3(0.98, 1.00, 0.53) : vec3(0.56, 0.97, 0.89);
    // Low and stout: a dome on a broad brim that hangs down in the middle, its dark underside, and a stem nearly as wide.
    float round = sqrt(max(1.0 - on.x * on.x, 0.0)), up = max(on.y - 0.50, 0.0) * 2.0, tall = card.y * Canvas.z;
    float dome = 1.0 - length(vec2(on.x / 0.78, up)), brim = 1.0 - length(vec2(on.x, (up - 0.20) / 0.36));
    float there = clamp(min(max(dome * 0.78, brim * 0.36) * size, (on.y - 0.50 + 0.08 * round) * tall) + 0.5, 0.0, 1.0);
    float away = length(vec2(on.x + 0.16, (up - 0.56) * 0.94));
    vec3 colour = mix(mix(light, body, smoothstep(0.16, 0.50, away)), dark, max(smoothstep(0.50, 0.98, away), 0.62 * smoothstep(0.03, -0.05, dome)));
    // The brim has light on its edge.
    colour += (body - dark) * 0.42 * smoothstep(0.12, 0.0, abs(up - 0.34 * round - 0.08)) * smoothstep(0.0, -0.08, dome);
    colour *= 1.0 - 0.26 * smoothstep(0.11, 0.0, on.y - 0.50 + 0.08 * round);
    float under = clamp((1.0 - length(vec2(on.x / 0.84, (on.y - 0.46) / 0.15))) * 0.15 * tall + 0.5, 0.0, 1.0);
    vec2 aside = max(vec2(abs(on.x) * card.x - 0.68 * card.x + 1.5, 1.5 - on.y * card.y), 0.0);
    float stalk = clamp((1.5 - length(aside)) * Canvas.z + 0.5, 0.0, 1.0) * step(on.y, 0.55);
    vec3 stem = vec3(0.62, 0.47, 0.53) * (1.12 - 0.42 * smoothstep(-0.55, 0.60, on.x)) * (0.74 + 0.26 * smoothstep(0.34, 0.12, on.y));
    // The cap's light runs down its middle.
    stem = mix(stem, mix(below, body, smoothstep(0.26, 0.10, abs(on.x))), 0.75 * smoothstep(0.16, 0.30, on.y) * smoothstep(0.52, 0.30, abs(on.x)));
    stem = mix(stem, below * (0.86 + 0.22 * sin(on.x * 24.0)), under);
    glows = 0.17 * there;
    keeps = max(there, 0.8);
    return vec4(mix(stem, colour, there), max(there, max(under, stalk)));
}
// A stone, lit from the upper left like all drawings, and its shade on the ground
vec4 pebble() {
    float size = card.x * Canvas.z, turn = atan(on.y, on.x + 0.0001), tone = on.z * 4.0, light = fract(tone);
    float edge = 0.74 * (1.0 + 0.07 * sin(turn * 2.0 + on.w * 23.0) + 0.05 * sin(turn * 3.0 + on.w * 41.0) + 0.03 * sin(turn * 5.0 + on.w * 67.0));
    vec2 at = on.xy / edge;
    float far = length(at), there = clamp((1.0 - far) * edge * size + 0.5, 0.0, 1.0);
    // Large ones have a few faces.
    float faces = smoothstep(2.5, 5.0, card.x) * (0.5 - abs(fract(on.x * 0.9 + on.y * 1.3 + 0.35 * sin(on.y * 4.0 + on.w * 30.0)) - 0.5)), round = sqrt(max(1.0 - far * far, 0.0));
    float lit = clamp(0.34 + 0.34 * round - dot(at, vec2(0.30, 0.44)) + 0.5 * faces - 0.12 * smoothstep(0.2, 0.9, at.y), 0.0, 1.0);
    vec3 dark = tone < 1.0 ? vec3(0.23, 0.17, 0.09) : tone < 2.0 ? vec3(0.21, 0.18, 0.17) : tone < 3.0 ? vec3(0.13, 0.27, 0.25) : vec3(0.15, 0.16, 0.24);
    vec3 bright = tone < 1.0 ? vec3(0.60, 0.49, 0.29) : tone < 2.0 ? vec3(0.66, 0.60, 0.52) : tone < 3.0 ? vec3(0.62, 0.82, 0.68) : vec3(0.58, 0.60, 0.72);
    vec3 colour = mix(dark, bright, lit) * (0.86 + 0.24 * light);
    float shade = 0.55 * (1.0 - smoothstep(0.55, 1.0, length(on.xy - vec2(0.16, 0.20))));
    return vec4(mix(vec3(0.05, 0.03, 0.05), colour, there), max(there, shade));
}
// A cushion of moss: fresh, deep green, slimy, dry, from the sea or pale (MeadowCard::Moss)
vec4 moss() {
    float size = card.x * Canvas.z, turn = atan(on.y, on.x + 0.0001), far = length(on.xy), tone = on.z * 6.0, light = fract(tone), slimy = step(2.0, tone) * step(tone, 3.0);
    float edge = 0.76 + 0.11 * sin(turn * 3.0 + on.w * 31.0) + 0.07 * sin(turn * 5.0 + on.w * 17.0) + 0.05 * sin(turn * 9.0 + on.w * 53.0);
    vec2 at = on.xy * card.x;
    float tufts = sin(at.x * 5.3 + 1.7 * sin(at.y * 2.9 + on.w * 11.0)) * sin(at.y * 6.1 + 1.9 * sin(at.x * 2.3 + on.w * 29.0));
    tufts *= 1.0 - 0.8 * slimy;
    float lit = clamp(0.46 + 0.26 * tufts - 0.55 * dot(on.xy, vec2(0.45, 0.60)), 0.0, 1.0);
    vec3 dark = tone < 1.0 ? vec3(0.09, 0.17, 0.07) : tone < 2.0 ? vec3(0.06, 0.11, 0.06) : tone < 3.0 ? vec3(0.06, 0.17, 0.08) : tone < 4.0 ? vec3(0.21, 0.17, 0.08) : tone < 5.0 ? vec3(0.02, 0.16, 0.16) : vec3(0.22, 0.20, 0.15);
    vec3 cool = tone < 1.0 ? vec3(0.32, 0.50, 0.18) : tone < 2.0 ? vec3(0.21, 0.33, 0.15) : tone < 3.0 ? vec3(0.17, 0.32, 0.15) : tone < 4.0 ? vec3(0.48, 0.42, 0.20) : tone < 5.0 ? vec3(0.13, 0.46, 0.42) : vec3(0.50, 0.48, 0.37);
    vec3 warm = tone < 1.0 ? vec3(0.55, 0.58, 0.22) : tone < 2.0 ? vec3(0.33, 0.42, 0.20) : tone < 3.0 ? vec3(0.31, 0.46, 0.20) : tone < 4.0 ? vec3(0.65, 0.56, 0.28) : tone < 5.0 ? vec3(0.34, 0.62, 0.50) : vec3(0.66, 0.63, 0.50);
    vec3 colour = mix(dark, mix(cool, warm, light * light), lit);
    colour += vec3(0.22, 0.28, 0.20) * (slimy * smoothstep(0.24, 0.10, length((on.xy - vec2(-0.24, -0.30)) * vec2(0.8, 1.6))));
    return vec4(colour, clamp((edge - far + 0.10 * tufts) * size + 0.5, 0.0, 1.0));
}
vec4 lying() {
    float size = card.x * Canvas.z, along = on.y;
    if (card.w > 44.5) return moss();
    if (card.w > 43.5) return pebble();
    if (card.w > 41.5) {
        // A leaf of a bush, or a petal
        float green = step(card.w, 42.5), beside = mix(sqrt(max(1.0 - along * along, 0.0)) * (0.80 - 0.20 * along), (1.0 - along * along) * (0.92 - 0.25 * along), green);
        vec3 petal = on.z < 0.5 ? mix(vec3(0.54, 0.41, 0.70), vec3(0.74, 0.72, 0.95), on.z * 2.0) : on.z < 0.8 ? mix(vec3(0.74, 0.25, 0.20), vec3(0.94, 0.62, 0.56), on.z * 3.33 - 1.66) : vec3(0.88, 0.62, 0.20);
        vec3 tint = mix(petal, mix(vec3(0.10, 0.38, 0.13), vec3(0.34, 0.66, 0.26), on.z), green);
        return vec4(tint * (0.80 + 0.26 * smoothstep(0.02, 0.16, abs(on.x)) + 0.14 * along), clamp((beside - abs(on.x)) * size + 0.5, 0.0, 1.0));
    }
    if (card.w > 40.5) {
        // A twig with a fork
        float aside = min(abs(on.x - 0.25 * sin(along * 3.0)), max(abs(on.x - 0.1 - 0.9 * along), -along * 4.0));
        return vec4(vec3(0.26, 0.17, 0.12) * (1.0 + 0.5 * on.z), clamp((0.24 * (1.1 - along * along) - aside) * size + 0.5, 0.0, 1.0));
    }
    float edge = (1.0 - along * along) * (0.92 - 0.25 * along) - abs(on.x);
    vec3 colour = on.z < 0.4 ? vec3(0.48, 0.30, 0.14) : on.z < 0.7 ? vec3(0.66, 0.47, 0.18) : vec3(0.40, 0.45, 0.16);
    return vec4(colour * (0.82 + 0.24 * smoothstep(0.02, 0.14, abs(on.x)) + 0.12 * along), clamp(edge * size + 0.5, 0.0, 1.0));
}
// What is left of a bush: a cut with rings, and bark below it
vec4 stump() {
    float size = card.x * Canvas.z, aside = on.x / 0.94;
    vec2 cut = vec2(aside, (on.y - 0.62) / 0.36);
    float far = length(cut), there = clamp((1.0 - far) * 0.60 * size + 0.5, 0.0, 1.0), wobble = 0.05 * sin(atan(cut.y, cut.x + 0.0001) * 3.0 + on.w * 6.0);
    vec3 wood = mix(vec3(0.52, 0.40, 0.24), vec3(0.72, 0.60, 0.40), smoothstep(-0.5, 0.5, sin((far + wobble) * 17.0)));
    wood = mix(wood, vec3(0.34, 0.25, 0.14), smoothstep(0.76, 0.88, far));
    vec3 bark = vec3(0.36, 0.26, 0.15) * (0.55 + 0.35 * sin(aside * 11.0 + on.w * 9.0) * sin(aside * 5.0)) * (1.05 - 0.45 * aside);
    float round = sqrt(max(1.0 - aside * aside, 0.0)), side = min(on.y - (0.26 - 0.24 * round), 0.62 - on.y);
    side = clamp(min(side * card.y, (1.0 - abs(aside)) * card.x) * Canvas.z + 0.5, 0.0, 1.0);
    return vec4(mix(bark, wood, there), max(there, side));
}
vec4 drawn() {
    float kind = floor(card.w / 8.0 + 0.01), count = card.w - kind * 8.0 + 1.0;
    glint = 0.0;
    glows = 0.0;
    keeps = 0.0;
    if (kind < 0.5) return blades(floor(count + 0.5));
    if (kind < 1.5) return petals();
    if (kind < 2.5) return clover();
    if (kind < 3.5) return frond();
    if (kind < 4.5) return mushroom();
    if (kind < 5.5) return lying();
    return stump();
}
)";

constexpr const char* kMeadowFragment = R"(
varying vec4 ground;
varying vec4 shed;
varying vec4 air;
uniform float Level;     // whether it grows on a level floor, and not on top of a wall
uniform vec4 SunFall;    // the last: how much a shadow takes of the main light
uniform sampler2D Shadow;
uniform sampler2D Noise;
uniform float Time;
#ifdef CORNERS_READ
varying vec2 reach;
#endif
vec4 noise(vec2 at) { return texture2D(Noise, at); }
)";
constexpr const char* kMeadowMain = R"(
void main() {
    vec4 seen = drawn();
    if (seen.a < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    float up = clamp(on.y, 0.0, 1.0);
    vec3 colour = toned(seen.rgb, vec3(1.0 - 0.75 * keeps, 1.0, 1.0)) * (1.0 + 0.20 * air.y * up);
    vec4 dark = texture2D(Shadow, ground.xy) * Level;
#ifndef CORNERS_READ
    vec2 reach = still_at(air.zw, 34.0 - 34.0 * Level);
#endif
    dark.a = 1.0 - reach.x * (1.0 - dark.a);
    sunned = 1.0 - SunFall.w * dark.a;
    find_sky(1.0, reach.y);
    vec3 key = Key * (let_through(shed.a, air.zw, Time) * moonlight(air.zw)), sky = Ambient * (air.x * (1.0 - 0.30 * Rain * dark.a)), lamps = shed.rgb * (1.0 - dot(ground.zw, dark.gb));
    vec3 much = limited(as_dark(sky * (skyed * reach.y) + key * sunned + lamps, sky + key + lamps)) * (1.0 - 0.45 * dark.r);
    much = mix(much, vec3(dot(much, vec3(0.30, 0.59, 0.11))), 0.8 * keeps);
    // Wet blades show the sky, most of all while they lean.
    colour += (vec3(0.34, 0.48, 0.56) * 0.5 + colour * 0.5) * (glint * Rain * min(0.35 + 0.5 * air.y, 1.0));
    gl_FragColor = shown(shoulder(colour * (much + glows)), seen.a);
}
)";

// Upside down below its root, for puddles and water. It gets its light with the floor.
constexpr const char* kMeadowMirroredVertex = R"(
uniform vec3 Lean;
uniform float Floor;
varying vec4 on;
varying vec4 card;
void main() {
    vec3 at = unfold(-Lean);
    on = spread;
    card = sizes;
    // Only blades beside a path are seen in its puddles.
    if (mod(in_TextureCoord.y, 2.0) > 0.5 || kind > 0.5) at = in_Position;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
}
)";
constexpr const char* kMeadowMirroredFragment = R"(
void main() {
    vec4 seen = drawn();
    gl_FragColor = vec4(seen.rgb, 1.0) * seen.a;
}
)";

}  // namespace beyond
