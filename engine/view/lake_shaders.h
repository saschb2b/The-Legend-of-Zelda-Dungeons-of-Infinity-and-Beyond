// The shaders of the glass over the walls of the temple (lake_panes.h): what one sees of the lake behind it. Every pixel follows its ray through its pane to the bed
// of the lake, past the weed that stands there in rows, and the more water there is on the way the less is left of it.
#pragma once

namespace beyond {

constexpr const char* kLakeVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;        // which way the glass faces, half its width in quarters, a number of its arch and which wall that is in
attribute vec2 in_TextureCoord;  // from the middle of its arch to the right, and up from its sill
uniform mat4 gm_Matrices[5];
uniform float LargeAt;           // the wall behind which the large one swims just now, or none
varying vec4 on;
varying vec3 ray;                // from the eye to there: to the right, up, and into the lake
varying vec4 made;               // where it is along its wall, the number of its arch, how much of the large one one may see there, and how much light the glass takes from the room
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    float x = floor(in_Colour.r * 2.008 + 0.5) - 1.0;
    vec2 faces = vec2(x, 1.0 - abs(x)), right = vec2(faces.y, -faces.x);
    // One share of daylight for the whole arch, as in LakeLife::clear and lake_rows.
    float along = dot(in_Position.xy, right), day = 0.675 + 0.325 * sin(abs(along - in_TextureCoord.x) * 0.072 + 0.35);
    on = vec4(in_TextureCoord, in_TextureCoord.x * 8.0 / (in_Colour.g * 255.0), day);
    vec3 way = in_Position - EyeAt;
    ray = vec3(dot(way.xy, right), way.z, -dot(way.xy, faces));
    vec3 all = dull_light(in_Position, vec3(faces, 0.0), 0.0, 0.0, 0.2);
    made = vec4(along, in_Colour.b, 1.0 - step(0.5, abs(in_Colour.a * 255.0 - LargeAt)), dot(all, vec3(0.30, 0.59, 0.11)));
}
)";
// All of it but the light of the room. `at` is a place on the glass: across from the middle of its arch, and up from the sill. `ray` goes on from there, to the right,
// up and into the lake. `along` is that place along the wall, and `own` a number of the arch.
constexpr const char* kLakeGlass = R"(
varying vec4 on;
varying vec3 ray;
varying vec4 made;
uniform vec4 Lake;    // the time, how open the room is, how much of the room is there, and whether fish live here
uniform vec4 Large;   // of the large one: where it is along its wall, which way it swims, 0 while it is away, how high, and how far the bend has got that runs through it
#define LakeTime Lake.x
// A fish seen from its side, from 0 to 1. `at` is measured from its middle, in halves of its length.
float fish_in(vec2 at, float beat) {
    float bent = at.y - 0.10 * sin(at.x * 2.4 - beat) * (0.4 - at.x * 0.6);
    float body = 1.0 - smoothstep(0.80, 1.0, length(vec2(at.x - 0.1, bent * 3.1)) * 1.12);
    float back = -at.x - 0.62, tail = step(0.0, back) * (1.0 - smoothstep(0.75, 1.0, abs(bent) / (0.07 + back * 0.62))) * step(back, 0.40);
    return max(body, tail);
}
float flank = 0.0;  // how much light of the room a fish throws back there
// A flash of silver when it turns. Even behind the weed its flank can catch the light of a lamp in the room.
float little_fish(vec3 sight, float place, float up, float axis, float own) {
    float to_it = 26.0 / max(sight.z, 0.05), lane = place + sight.x * to_it, height = up - max(-sight.y, 0.05) * to_it;
    float turn = LakeTime * 0.0016 + own * 5.0, way = cos(turn) < 0.0 ? -1.0 : 1.0, since = mod(LakeTime, 4300.0) - 9.0 * own;
    float middle = axis + sin(turn) * 30.0 + way * 52.0 * (1.0 - exp(-0.050 * max(since, 0.0))) * exp(-0.006 * max(since, 0.0));
    vec2 from = vec2((lane - middle) * way / 6.5, (height - 17.0 - 5.0 * sin(turn * 1.7 + own * 9.0)) / 6.5);
    float there_it_is = fish_in(from, LakeTime * 0.16);
    flank = there_it_is * max(smoothstep(0.955, 0.995, abs(sin(turn))), smoothstep(0.0, 5.0, since) * (1.0 - smoothstep(12.0, 40.0, since))) * (0.55 + 0.45 * smoothstep(-0.30, 0.25, from.y));
    return there_it_is;
}
)";

// In a dark room the weed lies against the glass. The only glimpses of the lake are between its leaves.
// Nothing of the bed can be seen, so there is no need to follow rays that far.
constexpr const char* kLakeSilt = R"(
void main() {
    float x = made.x, y = on.y, own = made.y;
    float wave = sin(0.17 * y + 0.14 * x + 0.009 * LakeTime);
    float bent = x - y * (0.18 + 0.13 * sin(x * 0.097 + LakeTime * 0.007)) + 0.85 * wave;
    // Broad ribbons in front of a tangle of narrower leaves, with a little light catching one edge.
    float fold = sin(1.23 * bent + 0.91 * sin(0.46 * bent));
    float behind = sin(1.77 * x + 0.34 * y + 1.2 * wave);
    float blade = smoothstep(-0.74, -0.28, fold);
    vec3 weed = mix(vec3(0.014, 0.153, 0.117) * (0.78 + 0.22 * behind),
                    vec3(0.008, 0.065, 0.051) + vec3(0.019, 0.061, 0.012) * (1.0 - fold), blade);
    // Fine seams of day where two stalks pull apart. Silt has settled in drifts along the sill.
    float seam = (1.0 - smoothstep(-1.0, -0.71, fold)) * smoothstep(0.02, 0.94, sin(bent * 0.41 + own * 14.0));
    float gap = smoothstep(-0.4, 0.7, sin(0.22 * y + x * 0.36 + wave));
    float silt = 5.3 + 2.3 * sin(x * 0.32) + 1.4 * sin(x * 0.77) + 0.6 * sin(x * 2.12);
    float clear = smoothstep(silt - 1.8, silt + 2.6, y);
    // Loose tips of the nearest leaves cross the upright ones. A lamp picks out the lip of the drift.
    float strand = x + 0.24 * y + 0.9 * wave;
    float tip = 0.65 * sin(0.57 * strand) + 0.35 * sin(1.7 * strand) - 0.014 * y;
    float cover = smoothstep(0.28, 0.48, tip);
    vec3 drift = vec3(0.038, 0.068, 0.043) * (0.8 + 0.2 * behind);
    drift += vec3(0.34, 0.22, 0.11) * (made.w * clear);
    vec3 colour = mix(drift, mix(weed + vec3(0.18, 0.41, 0.34) * (seam * gap), vec3(0.007, 0.047, 0.038), cover), clear);
    if (Lake.w > 0.5) little_fish(normalize(ray), x, y, x - on.x, own);
    colour += (vec3(0.110, 0.090, 0.070) + vec3(0.62, 0.66, 0.56) * (flank * (1.0 - blade) * (1.0 - cover) * clear)) * made.w;
    gl_FragColor = shown(shoulder(colour) * Lake.z, 1.0);
}
)";

constexpr const char* kLakeLook = R"(
#ifdef SMALL
#define LAKE_ROWS 2
float lake_net(vec2 at) { return max(sin(at.x * 0.19 + 1.7 * sin(at.y * 0.11 + LakeTime * 0.01)) * sin(at.y * 0.23 - at.x * 0.07 + LakeTime * 0.013), 0.0) * 0.3; }
#else
#define LAKE_ROWS 3
float lake_net(vec2 at) { return smoothstep(0.85, 2.6, net_below(at / 96.0, LakeTime)) * 0.42; }
#endif
const float LAKE_LONG = 170.0;
float lake_random(float of) { return fract(sin(of * 12.9898) * 437.5453); }
// Weed that stands in a row, so far behind the glass: long leaves in clumps, which all bend the way that the water goes. How much of it there is where a ray crosses
// that row
float weed_in(float across, float high, float apart, float tallest, float row) {
    float bends = high * high / tallest * 0.30, sways = bends * (0.26 + 0.15 * sin(LakeTime * 0.016 + across * 0.045 + row * 2.0)) + 0.5 * sin(high * 0.17 + across * 0.05 + row * 3.0);
    float place = (across - sways) / apart, cell = floor(place), own = lake_random(cell + row * 17.0), other = fract(own * 7.3);
    float clump = smoothstep(-0.35, 0.65, sin(cell * 0.83 * apart / 5.0 + row * 2.1) + 0.6 * sin(cell * 0.31 + row * 1.3));
    float height = tallest * clump * (0.63 + 0.37 * own);
    if (height < 1.2) return 0.0;
    float left = 1.0 - high / height;
    if (left <= 0.0) return 0.0;
    float half_wide = (0.35 + 1.05 * other * other) * min(sqrt(left) * 2.4, 1.0), aside = abs(place - cell - 0.5 - 0.5 * (other - 0.5)) * apart;
    return 1.0 - smoothstep(half_wide - 0.3, half_wide + 0.3, aside);
}
// A catfish in profile. Measure back from the nose in game pixels. The head barely moves.
// The bend grows along the spine and reaches the tips of the tail last.
float large_in(vec2 at, float bend, out float light) {
    light = 0.0;
    float back = LAKE_LONG * 0.5 - at.x;
    if (back < 0.0 || back > LAKE_LONG) return 0.0;
    float part = back / LAKE_LONG, fan = smoothstep(138.0, LAKE_LONG, back);
    float wave = (part * 0.78 + 0.17 * fan - bend) * 6.2832;
    float y = at.y - (1.0 + 8.0 * part * part) * sin(wave);
    // Flat muzzle, full gills, narrow wrist. A notch separates the two lobes of the tail.
    float nose = clamp(1.0 - back / 18.0, 0.0, 1.0);
    float half_high = sqrt(1.0 - nose * nose) * (3.1 + 10.4 * (1.0 - smoothstep(26.0, 142.0, back)));
    float edge = half_high + 12.5 * fan - abs(y + 1.4 * nose);
    // One swept dorsal fin and the fin under the gill.
    float dorsal = max(0.0, min((back - 40.0) * 0.65, (80.0 - back) * 0.30));
    float lower = max(0.0, min((back - 32.0) * 0.42, (60.0 - back) * 0.88));
    edge = max(edge, half_high + (y > 0.0 ? dorsal : lower) - abs(y));
    edge = min(edge, LAKE_LONG - back - 12.0 * (1.0 - smoothstep(0.0, 14.0, abs(y))));
    // Both barbels are rooted in the lip. The tips trail at different depths.
    float sway = sin(back * 0.065 - bend * 6.2832) * part;
    float short_one = at.y + 6.0 + 17.0 * (1.0 - exp(-back * 0.060)) + 7.0 * sway;
    float long_one = at.y + 4.0 + 13.0 * (1.0 - exp(-back * 0.080)) - 4.0 * sway;
    float fine = 1.35 - 0.012 * back;
    float feelers = max(min(58.0 - back, fine - abs(short_one)), min(86.0 - back, fine - abs(long_one)));
    // Light from the surface catches the back. Water softens the thin parts more than the broad head.
    light = smoothstep(0.0, 17.0, y);
    float thin = max(fan, smoothstep(10.0, 17.0, abs(y)));
    float soft = 1.35 + 1.9 * thin + 0.8 * part;
    return max(smoothstep(-soft, soft, edge), 0.84 * smoothstep(-1.3, 1.3, feelers));
}
vec3 lake_look(vec2 at, vec3 ray, float along, float own, float is_here) {
    // Each pane is a little uneven, so what is behind it goes on beside a lead a little higher or lower.
    float pane = lake_random(floor(on.z + 0.01) + 7.0 * floor(at.y / 22.0) + own * 31.0);
    float up = at.y + (pane - 0.5) * 1.6, place = along + (lake_random(pane * 7.0) - 0.5) * 1.6;
    float falls = max(-ray.y, 0.05), ahead = max(ray.z, 0.05);
    // Even the lowest room has water behind its windows. The bed lies far below the sill.
    const float depth = 64.0;
    float far = (up + depth) / falls, deep = far * ahead, across = place + far * ray.x;
    float seen = exp(-far * 0.029);
    float ripples = sin(deep * 0.95 + 1.6 * sin(across * 0.09) + 0.6 * sin(across * 0.31));
    vec3 bed = vec3(0.23, 0.43, 0.45) * (0.77 + 0.14 * ripples + lake_net(vec2(across, deep)));
    // Broken shafts of noon light run aslant. Below the fish they fade into the blue.
    float high = smoothstep(-8.0, 64.0, up);
    float slant = place * 0.9 + up * 0.42;
    float rays = max(sin(slant * 0.105 + LakeTime * 0.0021) * 0.6 + sin(slant * 0.043 - LakeTime * 0.0014) * 0.5 + 0.12, 0.0);
    vec3 water = mix(vec3(0.012, 0.105, 0.165), vec3(0.26, 0.91, 1.07), high);
    water += vec3(0.31, 0.51, 0.49) * rays * rays * high;
    water *= mix(0.44, 1.0, Lake.y);
    vec3 colour = mix(water, bed, seen);
    float large = 0.0;
    vec3 hide = vec3(0.0);
    if (is_here > 0.5 && Large.y != 0.0) {
        float to_large = 7.0 / ahead;
        vec2 fish = vec2((place + ray.x * to_large - Large.x) * sign(Large.y), up - falls * to_large - Large.z);
        float light;
        large = abs(Large.y) * large_in(fish, Large.w, light);
        hide = mix(vec3(0.013, 0.063, 0.100), water, 0.16 + 0.10 * light);
        colour *= 1.0 - 0.19 * abs(Large.y) * seen * (1.0 - smoothstep(36.0, 100.0, abs(across - Large.x)));
    }
    float clear = on.w;
    // The weed, the row that is furthest first
    for (int i = 0; i < LAKE_ROWS; i++) {
        float row = float(LAKE_ROWS - 1 - i), behind = 5.0 + row * 13.0, to = behind / ahead, there = up - falls * to;
        // One sees only the swaying tops of the weed. Its roots are lost in the deep.
        float much = weed_in(place + ray.x * to, there + depth, 3.4 - row * 0.4, depth + 38.0 - row * 3.0 + 43.0 * (1.0 - clear), row);
        vec3 leaf = mix(vec3(0.004, 0.043, 0.059), vec3(0.037, 0.31, 0.20), smoothstep(-6.0, 38.0, there));
        colour = mix(colour, mix(water, leaf, exp(-to * 0.019)), much * 0.93);
        if (i == LAKE_ROWS - 2) colour = mix(colour, hide, large);
        // Between two rows somebody swims now and then. While it turns one sees its flank, and once in more than a minute all of them dart away at the same moment.
        if (i == 0 && Lake.w > 0.5) {
            float there_it_is = little_fish(ray, place, up, along - at.x, own);
            colour = mix(colour, mix(water, vec3(0.020, 0.070, 0.095), 0.75), there_it_is * 0.8);
        }
    }
    // Light from above lies in the uppermost panes, and each has a pale line where its lead ends.
    // Where the leaves grow thick, silt dulls the bottom panes first.
    colour *= (0.90 + 0.20 * pane) * mix(clear, 1.0, 0.26 + 0.54 * high);
    return colour;
}
void main() {
    // What light there is in the room lies on the glass and on whoever turns behind it.
    vec3 colour = lake_look(on.xy, normalize(ray), made.x, made.y, made.z) * mix(0.10, 1.0, Lake.y) + (vec3(0.110, 0.090, 0.070) + vec3(0.62, 0.66, 0.56) * (flank * (1.0 - Lake.y))) * made.w;
    gl_FragColor = shown(shoulder(colour) * Lake.z, 1.0);
}
)";

// One batch of projected bays on the shadow canvas of the lighter qualities. Only the two swells of the lake, no rain.
constexpr const char* kLakePatchFragment = R"(
varying vec2 place;
varying vec4 tint;
void main() {
    // The light map is filtered twice before it reaches the floor. Keep the peaks of the ripples bright enough to survive both.
    float wet = 2.25 * water_light(place) - 0.69;
    gl_FragColor = vec4(0.0, past_lead(place, tint.a * 64.0) * wet * (1.0 - 0.896 * tint.r) / 1.5, 0.0, 0.0);
}
)";

}  // namespace beyond
