// The shaders of wood (wood.h): of the bark on roots, trunks and posts, of the damp ground that creeps up at them, of cut ends and of fungus. They are parts of those
// of plants (plant_shaders.h), and only pixels of wood come here.
//
// The picture of the bark (bark_picture.h) is read twice: as large as it is, for its plates and furrows, and three times as fine, for the cracks and fibres on
// them. Where moss grows that one is pressed together along the wood, too, until its plates are small round cushions. Both know their slopes, so that the light
// that falls on wood wanders over them. On a small screen the finer one is even, and nothing flickers. What does not show itself reads nothing.
#pragma once

namespace beyond {

// What the corners say, in the order of WoodCorner::packed.
constexpr const char* kWoodCorner = R"(
vec4 bark = vec4(0.0);    // where on the picture it lies, around the wood and along it in pixels of the game, how far the next fold is, and how deep
vec4 wooden = vec4(0.0);  // what it is (WoodKind), how much of it is there, how much moss it has, and how high over the ground it is
vec3 grows = vec3(0.0, 0.0, 1.0);  // the way along the wood
void take_wood(inout vec3 normal) {
    float numbers = in_TextureCoord.x;
    bark.x = take(numbers, 1024.0) * 0.125;
    bark.y = take(numbers, 1024.0) * 0.125;
    wooden.z = numbers / 15.0;
    numbers = in_TextureCoord.y;
    float turn = take(numbers, 128.0) * 0.04908739;
    wooden.x = take(numbers, 8.0);
    if (wooden.x > 6.5) {  // It faces the ground.
        wooden.x = 0.0;
        normal.z = -normal.z;
    }
    wooden.y = take(numbers, 8.0) / 7.0;
    wooden.w = take(numbers, 16.0) * 0.25;
    bark.z = (take(numbers, 16.0) / 7.0 - 1.0) * 1.6;
    bark.w = numbers / 7.0;
    float part = 1.0 / max(1.0 + normal.z, 0.001), both = -normal.x * normal.y * part;
    grows = vec3(1.0 - normal.x * normal.x * part, both, -normal.x) * cos(turn) + vec3(both, 1.0 - normal.y * normal.y * part, -normal.y) * sin(turn);
}
)";

// Everything about a pixel but the light on it.
constexpr const char* kWood = R"(
uniform sampler2D Bark;
uniform vec3 Wood[6];     // the colours of its furrows, its plates and their edges, of moss, of the ground and of lichen
vec3 grain = vec3(0.0);   // how its surface faces,
vec3 hue = vec3(0.0);     // its colour,
float cleft = 1.0;        // how much of the light from above gets there,
float polish = 0.0;       // how much it shines,
float whole = 1.0;        // and how much of it is there
const vec2 kPiece = vec2(1.0 / 32.0, 1.0 / 64.0);
const vec4 kEven = vec4(0.5, 0.5, 0.46, 0.5), kFar = vec4(0.5, 0.5, 0.39, 0.5);  // The picture in the mean, and what is as light as all of it from far away
// `size`: so many pixels of the target show one of the game there. `shows`: how much of its picture one can see
void find_wood(vec3 even, vec3 eye, float wet, float size, float shows) {
    float kind = floor((on.z - 1.0) * 10.0 + 0.5), high = on.w, moss = tint.w;
    float sort = floor((on.z - 1.0) * 100.0 - kind * 10.0 + 0.5);  // of bark (BarkSort)
    bool pale = sort > 0.5 && sort < 1.5, red = sort > 1.5 && sort < 2.5, bare = sort > 2.5 && sort < 3.5, deep = sort > 3.5 && sort < 4.5, olive = sort > 4.5;
    bool smoothed = pale, scaly = red, ridged = olive;
    // Where a root is only ten pixels wide, its light side and its dark one tell it from the next. So bark is calm there, and moss is thin.
    float large = clamp((size - 1.6) * 2.0, 0.0, 1.0);
    grain = even;
    if (kind > 3.5) {
        cleft = 0.0;
        if (kind < 4.5) return;
        // A blade of grass: broad at its root, dark between the others there, and bent to one side.
        float wide = high * 0.25 * (1.0 - moss * moss);
        whole = clamp((wide - abs(on.x - 64.0 + tint.x * moss * (1.0 - moss))) * Canvas.z + 0.5, 0.0, min(wide * Canvas.z * 2.0, 1.0));
        hue = heart;
#ifndef FULL
#ifndef AROUND
        hue = toned(hue, vec3(1.0));
#endif
#endif
        // As on the meadow (colour_of), which gets less light from above than wood.
        hue *= mix(vec3(0.20, 0.38, 0.38), vec3(1.0), moss * (0.45 + 0.55 * moss)) * (1.0 + 0.13 * clamp((64.0 - on.x) * 6.0, -1.0, 1.0));
        cleft = 0.46;
        polish = 0.03 + 0.15 * wet * moss;
        return;
    }
    vec3 along = normalize(heart - even * dot(heart, even)), side = cross(along, even);
    vec2 at = on.xy, ring = at - 64.0;
    if (kind > 1.5 && kind < 2.5) {
        // The ground at its foot: dark, damp and uneven, and moss begins there. The plates of bark, laid across and pressed together, are clods of earth.
        vec4 seen = kFar;
        if (large * shows > 0.0) seen = mix(seen, texture2D(Bark, ((at.yx - 64.0) * vec2(1.1, 3.1) + vec2(9.0, 23.0)) * kPiece), large * shows);
        float height = seen.z, rough = (seen.w - 0.5) * 1.3, green = smoothstep(0.40, 0.70, 1.0 - tint.z + rough * 1.3 + 0.12);
        whole = 0.50 * smoothstep(0.16, 0.80, tint.z + rough * 0.40 + (height - kFar.z) * 0.20) + 0.18 * smoothstep(0.78, 1.0, tint.z);
        grain = normalize(even - vec3((seen.yx * 2.0 - 1.0) * vec2(0.72, 0.53), 0.0));
        // In winter that moss is snow, and no lighter than what lies around it.
        hue = mix(Wood[4] * (0.65 + 0.60 * seen.w), min(Wood[3], 0.45) * (0.42 + 0.68 * height), green) * (1.0 - 0.25 * wet);
        cleft = 0.60 + 0.40 * smoothstep(0.05, 0.60, height);
        polish = 0.03 + 0.04 * wet;
        return;
    }
    // Its outline is as soft as a pixel is large, however much the wood leans to the eye, and so is what another strand lies over.
    // A tall trunk (WoodCorner::is_closed) is whole a little further, or what is behind the tree would shine through between two of its ribs.
    float outline = smoothstep(0.0, 0.70 / sqrt(Canvas.z), dot(even, eye) / max(length(eye - along * dot(along, eye)), 0.3) + 0.30 * clamp(high * 4.0 - 14.0, 0.0, 1.0));
    whole = outline * smoothstep(0.38, 0.62, tint.z);
    // Around the heart of sawn wood, around a knot and around the middle of a fungus the furrows of the picture are rings.
    float far = length(ring), fold = tint.x, folded = tint.y;
    if (fold > 1.7) {
        // A crack goes from its hollow to its edge, where both ends of the rings meet.
        at = vec2(far * 2.6, atan(ring.y, ring.x + 0.0001) * 7.8) + folded * vec2(23.0, 41.0);
        fold = min(max(far - 0.5, 0.0), ring.x < 0.0 ? abs(ring.y) * 2.6 + 0.12 * far : 9.0);
        folded = 1.0;
    } else if (kind > 0.5) {
        at = vec2(far * 5.5, atan(ring.y, ring.x + 0.0001) * (kind > 2.5 ? 5.093 : 10.186));
    }
    // Around a trunk its picture comes back after 32 pixels and along it after 64 or 128 (WoodMaker::lay), so every bark has to begin again there as well.
    vec2 spot = at;
    bool knotted = tint.x > 1.7;
    if (knotted) scaly = ridged = false;                               // It has closed over a wound with rings, whatever the bark around it does.
    else if (bare) at *= vec2(2.0, 0.5);                                // Dead wood has long fine cracks along it,
    else if (smoothed) at = vec2(2.4 * sin(at.x * 0.19635), at.y);      // a smooth bark only fine lines across,
    else if (deep) at.y *= 0.5;                                         // and an old oak long plates with deep clefts between them.
    vec4 seen = kFar, fine = kEven;
    if (shows > 0.0) seen = mix(seen, texture2D(Bark, at * kPiece), shows);
    float height = seen.z, damp = moss * 1.05 - (height - 0.45) * 0.50 - 0.40 - 0.28 * (1.0 - large), pressed = step(-0.12, damp);
    if (large * shows > 0.0) fine = mix(fine, texture2D(Bark, at * kPiece * vec2(3.0, 3.0 + 5.0 * pressed) + vec2(0.37, 0.11), pressed * clamp(Canvas.z * 0.06 - 0.5, 0.0, 0.8)), large * shows);
    if (whole < 0.004) return;  // No sooner: the pixels beside it compare their places with its own to find how fine they may read.
    vec2 slope = (seen.xy * 2.0 - 1.0) * 2.4, fuzz = (fine.xy * 2.0 - 1.0) * 2.4, tufts = fuzz * vec2(1.0, 2.1);
    float tone = seen.w + (fine.w - 0.5) * 0.5, rough = (fine.z - 0.5) * 0.7 + (seen.w - 0.5) * 0.8;
    float crease = exp(fold * fold * -6.5) * smoothstep(0.08, 0.80, folded) * mix(0.55, 1.0, large);
    if (bare) {
        slope *= vec2(0.62, 0.40);
        height = mix(0.58, height, 0.62);
        tone = mix(0.56, tone, 0.55);
    } else if (smoothed) {
        slope *= vec2(0.10, 0.34);
        height = mix(0.60, height, 0.22);
        tone = mix(0.60, tone, 0.42);
    } else if (deep) {
        slope *= 1.45;
        height = smoothstep(0.12, 0.92, height);
    } else if (ridged) {
        // Two families of ridges run up at a slant. Where they cross they are one, and between them lie long diamonds of shade.
        vec2 way = vec2(spot.x * 0.1875) + vec2(0.046875, -0.046875) * spot.y + (seen.xy - 0.5) * vec2(0.55, 0.40) + vec2(0.0, 0.31), part = fract(way) - 0.5;
        vec2 up = smoothstep(0.30, 0.92, abs(part) * 2.0), falls = sign(part) * up * (1.0 - up);
        float first = step(up.y, up.x), ridge = max(up.x, up.y);
        slope = slope * 0.30 + vec2(mix(falls.y, falls.x, first), mix(-falls.y, falls.x, first) * 0.25) * 4.6;
        height = ridge * 0.72 + 0.28 * height;
        tone = mix(tone, 0.34 + 0.42 * ridge, 0.6);
    } else if (scaly) {
        // Thin scales in rows, each round and loose at its lower end
        float row = spot.y * 0.21875 + 0.55 * (seen.z - 0.4), line = floor(row), below = row - line, column = spot.x * 0.25 + 0.5 * mod(line, 2.0) + 0.45 * (seen.w - 0.5), aside = fract(column) - 0.5;
        float inside = min(below - 0.62 * aside * aside, 0.52 - abs(aside)), one = fract(sin(fract(line / 14.0) * 181.857 + fract(floor(column) * 0.125) * 625.864) * 437.585);
        height = smoothstep(0.0, 0.17, inside);
        slope = slope * 0.25 + vec2(aside * -1.6, -1.5 * (1.0 - smoothstep(0.0, 0.40, below))) * height;
        tone = 0.28 + 0.40 * one + 0.24 * (fine.w - 0.5) + 0.12 * below;
    }
    // Moss fills the furrows first. Where it ends it is a soft edge of single cushions.
    float grown = clamp((damp + (fine.z - 0.5) * 0.62) / 0.30, 0.0, 1.0), thick = grown * grown * (3.0 - 2.0 * grown) * mix(0.7, 1.0, large);
    vec2 cushion = (tufts * 1.5 - slope * 1.2) * (grown * (1.0 - grown));
    float lichen = smoothstep(0.80, 0.88, seen.w) * (1.0 - thick);
    // Soil creeps up on it.
    float soil = 1.0 - smoothstep(0.10, 1.15, high + rough * 1.5);
    slope = (mix(slope * 0.85 + fuzz * 0.34, slope * 0.22 + tufts * 0.60, thick) + cushion) * ((1.0 - 0.6 * soil) * mix(0.55, 1.0, large));
    slope.y += crease * fold * 3.2;
    grain = normalize(even - side * slope.x - along * slope.y);
    float furrow = mix(1.0, smoothstep(0.04, 0.62, height), mix(0.50, 1.0, large));
    cleft = mix(mix(0.32, 1.0, furrow) * (0.80 + 0.28 * fine.z), 0.45 + 0.68 * fine.z, thick) * (1.0 - 0.55 * crease);
    hue = tone < 0.5 ? mix(Wood[0], Wood[1], clamp(tone * 2.0, 0.0, 1.0)) : mix(Wood[1], Wood[2], clamp(tone * 2.0 - 1.0, 0.0, 1.0));
    hue *= mix(0.62, 1.0, furrow);
    float grey = dot(hue, vec3(0.30, 0.59, 0.11));
    if (bare) hue = mix(hue, grey * vec3(1.55, 1.57, 1.56), 0.93);
    else if (pale) hue = grey * vec3(1.42, 1.44, 1.30);
    else if (red) hue = grey * vec3(1.62, 0.86, 0.60);
    else if (deep) hue = mix(hue, vec3(grey), 0.35) * vec3(0.72, 0.66, 0.62);
    else if (olive) hue = grey * vec3(1.12, 1.06, 0.72);
#ifndef FULL
    if (bare) hue *= 0.58;  // On the page of plants pale wood would shine later, when the light of the room comes to that of its picture.
#endif
    hue = mix(hue, Wood[5] * (0.80 + 0.4 * fine.z), lichen * 0.75);
    // Moss is yellow green where light falls on it, blue green in the shade, and brown between its cushions.
    vec3 green = Wood[3] * mix(vec3(0.48, 0.64, 1.25), vec3(1.0), clamp(facing.w * (0.25 + 0.95 * fine.z), 0.0, 1.0)) * (0.80 + 0.70 * (fine.w - 0.5) + 0.40 * (seen.w - 0.5));
    hue = mix(hue, mix(Wood[4] * 1.3, green * 1.18, smoothstep(0.10, 0.62, fine.z + 0.25 * thick)), thick);
    hue = mix(hue, Wood[4] * (0.75 + 0.5 * tone), soil * 0.85);
    polish = mix(0.10, 0.03, thick) + wet * mix(0.20, 0.08, thick);
    whole *= smoothstep(-0.05, 0.30, high + rough * 0.4);
    if (kind > 0.5) {
        // Sawn wood is paler than its bark, until it is old, and dark at its edge. A small screen only shows how light it is, instead of rings that flicker.
        float year = 0.5 + 0.5 * sin(far * 6.5 + 2.2 * (tone - 0.5)) * clamp(Canvas.z * 0.36 - 0.70, 0.0, 1.0);
        float rim = 1.0 - smoothstep(0.08, 0.36, fold + 0.25 * (fine.z - 0.5));
        hue = mix(Wood[2], Wood[1] * 0.86, year * 0.70) * (0.74 + 0.36 * height);
        hue = mix(hue, Wood[1] * (0.24 + 0.57 * year * height + 0.20 * fine.z), moss);
        hue = mix(hue, Wood[0], rim * 0.85);
        cleft = (0.75 + 0.25 * height) * (1.0 - 0.45 * rim);
        if (kind > 2.5) {
            // Zones of a shelf of fungus: nearly black at the wood, rust further out, and only its edge is pale.
            float zone = moss + 0.16 * (tone - 0.5) + 0.10 * (height - 0.5);
            hue = mix(mix(vec3(0.17, 0.11, 0.08), vec3(0.50, 0.31, 0.17), smoothstep(0.12, 0.66, zone)), vec3(0.80, 0.68, 0.48), smoothstep(0.76, 0.94, zone)) * (0.66 + 0.46 * height);
            cleft = 0.70 + 0.30 * height;
        }
        hue = mix(hue, Wood[4] * (0.75 + 0.5 * tone), soil * 0.7);
        grain = normalize(even - side * (fuzz.x * 0.25) - along * (fuzz.y * 0.15));
        polish = 0.08 + 0.30 * wet;
        whole = outline;
    }
    // Water stands in what is level and low.
    float pool = wet * smoothstep(0.90, 0.97, even.z) * (1.0 - smoothstep(0.30, 0.50, height)) * (1.0 - thick);
    grain = normalize(mix(grain, even, pool));
    polish = mix(polish, 1.6, pool);
    hue *= 1.0 - (0.28 * wet * (1.0 - 0.5 * thick)) * (1.0 - 0.3 * pool);
}
)";

constexpr const char* kWoodFull = R"(
uniform float Low;        // whether one looks along the ground, as in kPlantVertex
void show_wood() {
    vec3 even = normalize(facing.xyz), eye = normalize(toward);
    // The game's own camera is 460 pixels away. On the way down to the hero most wood is further away, or in the dark of a crown. Nobody sees its plates
    // there, so they fade, and nothing is read for them.
    float size = Canvas.z * 460.0 / length(toward), far = min(Low * 4.0, 1.0) * clamp(4.0 - size, 0.0, 1.0);
    float shows = clamp((size - 0.9 - 0.8 * far) * 3.0, 0.0, 1.0) * clamp(1.0 - far * (3.4 - 8.0 * facing.w), 0.0, 1.0);
    float soaked = Night.z + Soaked.x;  // in the storm, or by a shower of the village
    find_wood(even, eye, soaked, size - 1.4 * far, shows);
    if (whole < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 way = normalize(from.xyz), back = reflect(-eye, grain), warm = mix(lamps, vec3(dot(lamps, vec3(0.30, 0.59, 0.11))), 0.50);  // Bark is brown by itself, and would be orange beside a lamp.
    float open = facing.w * cleft, key = mix(open, 1.0, 0.12) * from.w;
#ifndef CORNERS_READ
    vec3 at = EyeAt - toward;
    float reach = still_at(at.xy, max(at.z - Floor, 0.0) + 14.0).x;
#endif
    sunned = 1.0 - SunFall.w * (1.0 - reach * (1.0 - Shaded.x));
    find_sky(0.8, 1.0);
    find_whole(even);
    // What is turned up has most of the light of the sky, so that each root stands out from the dark between two of them.
    dull = around(open * Strength.z * (0.62 + 0.62 * grain.z + 0.96 * max(even.z, 0.0))) + key_there() * (by_key(grain) * key) + warm * ((max((dot(grain, way) + 0.12) / 1.12, 0.0) * 0.94 + 0.06) * mix(open, 1.0, 0.30)) + Least.a * cleft;
    // Wet bark glints in small spots. A broad light on it would make it brass.
    shine = Key * (narrow(dot(back, KeyShine), 22.0) * key * sunned * on_whole()) + warm * (mix(0.6, 0.22, soaked) * narrow(dot(back, way), 14.0) * mix(open, 1.0, 0.3));
    if (soaked > 0.0) shine += (Key * (2.2 * narrow(dot(back, KeyShine), 200.0) * key) + warm * (1.7 * narrow(dot(back, way), 140.0))) * (soaked * cleft);
    vec3 lit = finished(hue, grain, polish, 0.0);
    gl_FragColor = shown(lit * (1.0 - Shaded.y), whole * There);
}
)";

// For the pictures of plants. What the corners know of the light is that on even wood.
constexpr const char* kWoodPlain = R"(
void show_wood() {
    vec3 even = normalize(facing.xyz), eye = vec3(0.0, Wet.zy);
    find_wood(even, eye, Wet.x, Canvas.z, 1.0);
    vec3 back = reflect(-eye, grain);
    float open = facing.w * cleft, level = Ambient.r + Key.r * max(dot(even, KeyFrom), 0.0), turned = Ambient.r * (0.54 + 0.60 * grain.z + 1.72 * max(even.z, 0.0)) + Key.r * max(dot(grain, KeyFrom), 0.0) * 1.30;
    vec3 lit = hue * shed * (cleft * turned / level);
    float sun = dot(back, KeyShine), seen = Key.r * (narrow(sun, 22.0) + 2.2 * Wet.x * narrow(sun, 200.0));
    lit += (1.0 - 0.5 * lit) * (seen * polish * open * 0.8 * Strength.x);
    gl_FragColor = shown(shoulder(lit), whole);
}
)";

}  // namespace beyond
