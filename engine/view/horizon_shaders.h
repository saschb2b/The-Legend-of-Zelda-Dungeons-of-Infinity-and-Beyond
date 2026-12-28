// The shaders of what lies around the rooms under the open sky (horizon.h): of the pictures of its trees, of the cards that show them, of the land on which
// they stand and of the sky. As everywhere the canvas holds four fifths of a colour. The air before all of it comes from the lens, which knows how far away
// everything is.
#pragma once

namespace beyond {

// Each leaf of a tree as one sees it from the side, after kGrovePageVertex and kPlantShape. Red is light from everywhere, green is light from above at the
// left, and blue from above at the right. A card mixes these by where the sun stands for who looks at it.
constexpr const char* kSidePageFragment = R"(
varying vec2 there;
uniform vec4 Others[4];  // the other crowns of this tree: the middle, 1 / the size, and how much light it takes away
uniform vec3 LightLeft, LightRight, Eye;
uniform sampler2D Bark;  // bark_picture.h
void main() {
    float cover = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    vec3 normal = normalize(facing.xyz);
    if (on.z > 0.95 && on.z < 1.45) {
        // Wood, as kGrovePageFragment has it
        vec4 seen = texture2D(Bark, on.xy * vec2(0.03125, 0.015625));
        shade = (0.42 + 0.72 * smoothstep(0.08, 0.70, seen.z)) * (0.60 + 0.80 * seen.w);
        cover = smoothstep(0.0, 0.30, dot(normal, Eye)) * smoothstep(0.0, 0.5, on.w);
    }
    float open = facing.w * shade;
    for (int i = 0; i < 4; i++) open *= 1.0 - Others[i].w * (1.0 - smoothstep(0.55, 1.25, length((there - Others[i].xy) * Others[i].z)));
    open = mix(open, 1.0, 0.10);
    float edge = 1.0 - max(dot(normal, Eye), 0.0), much = mix(open, 1.0, 0.18);
    vec3 light = vec3(open * (0.45 + 0.55 * normal.z), (max(dot(normal, LightLeft), 0.0) + 0.10 * edge) * much, (max(dot(normal, LightRight), 0.0) + 0.10 * edge) * much);
    gl_FragColor = vec4(light * (0.62 * tint.r * mix(shade, 1.0, 0.12)), 1.0) * cover;
}
)";

// A tree: one picture that always turns to the eye. Its corners all lie at its foot. Their colour says where in the picture each is, how light the tree is and
// how large, and the place of the picture which one it shows, and which leaves it has with a number of its own. It is no larger than what is painted there, so
// all that changes from its foot to its top does so evenly.
constexpr const char* kSideTreeVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec3 EyeAt, SunFrom, Around, Main;
uniform vec4 Cell;       // a picture on the page, across and down, and how large it is in pixels of the game
uniform vec2 Wind;       // the time and how hard it blows
uniform vec4 Leaves[4];  // their colours, and how much each differs from tree to tree
uniform float Mixed;     // so many of the first two kinds have one of the other two colours in this season
varying vec2 on;
varying vec3 around, from_left, from_right;
varying float there;
void main() {
    float look = floor(in_TextureCoord.x + 0.5), kind = floor(in_TextureCoord.y), own = fract(in_TextureCoord.y), tone = in_Colour.b * 2.0 - 1.0, size = in_Colour.a * 5.0;
    float across = in_Colour.r, up = in_Colour.g;
    vec2 to = EyeAt.xy - in_Position.xy;
    float away = max(length(to), 1.0);
    to /= away;
    vec2 right = vec2(to.y, -to.x);
    vec3 at = in_Position;
    at.xy += right * ((across - 0.5) * Cell.z * size + up * Wind.y * size * (0.7 * sin(Wind.x * 0.0173 + own * 40.0) + 0.5 * sin(Wind.x * 0.0411 + own * 90.0) + 0.5));
    at.z += (up * Cell.w - 18.0) * size;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    float turned = step(0.5, fract(own * 7.31));
    on = vec2((mod(look, 7.0) + mix(across, 1.0 - across, turned)) * Cell.x, (floor(look / 7.0) + 1.0 - up) * Cell.y);
    float beside = dot(SunFrom.xy, right), front = dot(SunFrom.xy, to);
    float left_part = max(-beside, 0.0) + 0.60 * max(front, 0.0) + 0.25 * SunFrom.z, right_part = max(beside, 0.0) + 0.60 * max(front, 0.0) + 0.25 * SunFrom.z;
    if (kind < 1.5 && fract(own * 17.13) < Mixed) kind = 2.0 + step(0.45, fract(own * 5.71));
    vec4 colours = kind < 0.5 ? Leaves[0] : kind < 1.5 ? Leaves[1] : kind < 2.5 ? Leaves[2] : Leaves[3];
    vec3 leaves = colours.rgb * (1.0 + colours.a * tone * vec3(1.25, 1.0, 0.6));
    // Light at its top and dark at its foot, so that it stands before the next one, and bark below.
    vec3 foot = vec3(0.42, 0.30, 0.22), top = leaves * 1.45;
    around = mix(foot * Around, top * (Around + Main * (0.34 * max(-front, 0.0))), up) * 2.3;
    vec3 sun = Main * mix(foot, top, up) * 2.1;
    from_left = sun * mix(left_part, right_part, turned);
    from_right = sun * mix(right_part, left_part, turned);
    there = smoothstep(60.0, 170.0, away);
}
)";
constexpr const char* kSideTreeFragment = R"(
varying vec2 on;
varying vec3 around, from_left, from_right;
varying float there;
uniform sampler2D gm_BaseTexture;
uniform float Least;     // what is less of a pixel than this is none
void main() {
    vec4 seen = texture2D(gm_BaseTexture, on);
    if (seen.a * there <= Least) discard;
    gl_FragColor = vec4((seen.r * around + seen.g * from_left + seen.b * from_right) * 0.8, seen.a) * there;
}
)";

// The land: grass near the rooms, and woods on the hills. The colour of a corner says how it falls, how much of it is wood, and how much light gets there, and
// its place in a picture how far it lies over a room, where it gets thin, and how near one is. Below 0 it lies under one, where it is dark.
constexpr const char* kLandVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec3 at, normal;
varying vec4 kind;
void main() {
    at = in_Position;
    normal.xy = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.0));
    kind = vec4(in_Colour.ba, in_TextureCoord);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
}
)";
constexpr const char* kLandFragment = R"(
varying vec3 at, normal;
varying vec4 kind;       // how much of it is wood, how much light gets there, how far over a room it is and how near that is
uniform vec4 LampAt[8], LampColour[8];  // the place and 1 / its reach, and the colour and whether it is there
uniform float Near;      // how much lighter it is beside the rooms
uniform vec3 EyeAt, SunFrom, Around, Main;
uniform vec3 Grass, Meadow, Wood;
uniform sampler2D Noise;
void main() {
    float away = length(at - EyeAt), close = 1.0 - smoothstep(120.0, 700.0, away);
    vec4 broad = texture2D(Noise, at.xy * 0.0013), mid = texture2D(Noise, at.xy * 0.0083 + broad.rg * 0.04), fine = texture2D(Noise, at.xy * 0.043);
    float tuft = texture2D(Noise, at.xy * vec2(0.19, 0.11)).g;
    if (kind.z > 0.04 && kind.z > 0.30 + 1.7 * (0.55 * fine.g + 0.45 * tuft - 0.36)) discard;
    vec3 grass = mix(Grass, Meadow, smoothstep(0.25, 0.75, broad.r * 0.65 + mid.g * 0.35)) * (0.84 + 0.32 * mid.r);
    grass *= 1.0 + close * (0.60 * (fine.g - 0.5) + 0.55 * (tuft - 0.5));
    // From afar a forest is one crown beside the other.
    float crowns = texture2D(Noise, at.xy * 0.0190).g * 0.6 + mid.r * 0.4;
    vec3 wood = Wood * (0.50 + 1.05 * crowns);
    float much = smoothstep(0.36, 0.64, kind.x + (mid.g - 0.5) * 0.45);
    vec3 colour = mix(grass * (1.0 + Near * kind.w), wood, much);
    vec3 up = normalize(normal + vec3(mid.rg - 0.5, 0.0) * (0.25 + 0.5 * much));
    // The trees throw their shade on it, and against the light one sees the shaded side of the grass.
    vec2 ahead = normalize(at.xy - EyeAt.xy + 0.001);
    float dapple = smoothstep(0.40, 0.60, 0.65 * mid.g + 0.35 * fine.r), against = max(dot(ahead, SunFrom.xy), 0.0);
    float sun = max(dot(up, SunFrom), 0.0) * kind.y * mix((0.35 + 0.65 * dapple) * (1.0 - 0.45 * against), 1.0, much);
    vec3 light = Around * (0.55 + 0.45 * up.z) * (0.45 + 0.55 * kind.y) + Main * sun;
    for (int i = 0; i < 8; i++) {
        vec3 way = LampAt[i].xyz - at;
        float near = length(way) * LampAt[i].w, part = max(1.0 - near * near, 0.0) * LampColour[i].a;
        light += LampColour[i].rgb * (part * part * max(dot(up, normalize(way)) * 0.7 + 0.3, 0.0));
    }
    gl_FragColor = vec4(colour * light * (0.8 + min(kind.z, 0.0)), 0.3);
}
)";

// The sky stays behind the hills. Each ray has a bearing in turns, with north at zero, and an elevation.
constexpr const char* kSkyFragment = R"(
varying vec2 place;
uniform vec3 Ahead, Aside, Above;
uniform vec3 Low, High, Bright, Dark;
uniform vec4 SunAt, MoonAt;
uniform vec4 Hour;      // daylight, low sun, evening, stars
uniform vec4 Weather;   // shower clouds, rain, clearing, snow
uniform vec4 Drift;     // travel of the low clouds, the far ones and the high ones, and whether this is the forest
uniform vec4 Wind;      // on the ground, how high the clouds grow, and how much of a veil there is above them
uniform vec4 BanksAt;   // how many, age, whether the tops spread out, and how much of the picture is ready
uniform vec3 Layers;    // flakes, high ice and mist
uniform vec4 Strike;
uniform float Flash;
uniform vec3 Firelight;
uniform sampler2D Noise, Banks;

vec3 at_night(vec3 sky, vec3 ray, float moon) {
    vec2 across = normalize(vec2(-MoonAt.y, MoonAt.x));
    vec2 disc = vec2(dot(ray.xy, across), dot(ray, cross(MoonAt.xyz, vec3(across, 0.0)))) / 0.029;
    float radius = length(ray - MoonAt.xyz);
    float face = 1.0 - smoothstep(0.027, 0.030, radius);
    float first;
    vec3 points = sky_stars(Noise, ray, Hour.w, moon, MoonAt.w, sky, first);
    sky += points * (1.0 - face);
    sky += vec3(0.52, 0.74, 1.0) * (MoonAt.w * (0.11 * pow(moon, 25.0) + 0.23 * pow(moon, 360.0)));
    if (face > 0.0) {
        vec2 seas = texture2D(Noise, disc * 0.065 + 0.23).rg;
        float dark = smoothstep(0.37, 0.69, seas.r + 0.19 * (seas.g - 0.5));
        sky = mix(sky, vec3(1.0, 0.98, 0.89) * (1.02 - 0.24 * dark - 0.12 * dot(disc, disc)), face * MoonAt.w);
    }
    // A little headroom only in the cores of the first thirty. The moon itself stops at paper white.
    return min(sky, vec3(1.0 + 0.065 * first * (1.0 - face)));
}

vec3 clear_sky(vec3 ray, float up, float sun, float moon) {
    float warm = Hour.y, east = 0.5 + 0.5 * dot(ray.xy, SunAt.xy);
    vec3 sky = mix(High, Low, exp(-5.9 * up));
    float dark = smoothstep(0.50, 0.96, Hour.w);
    sky += dark * mix(vec3(-0.007, -0.003, 0.0), vec3(0.010, 0.057, 0.039), exp(-4.3 * up));
    // The last sunlight reaches the high air over the shadow of the land.
    float belt = 1.0 - smoothstep(0.0, 0.19, abs(up - 0.17));
    sky = mix(sky, vec3(0.73, 0.42, 0.54), warm * (1.0 - east) * belt * 0.53);
    vec3 gold = mix(vec3(1.0, 0.84, 0.55), vec3(1.0, 0.64, 0.25), Hour.z);
    vec3 rose = mix(vec3(0.99, 0.52, 0.47), vec3(0.94, 0.34, 0.29), Hour.z);
    float heat = east * east * warm;
    sky = mix(sky, rose, heat * (1.0 - smoothstep(0.13, 0.43, up)) * 0.82);
    sky = mix(sky, gold, heat * (1.0 - smoothstep(0.08, 0.24, up)));
    vec3 glow = mix(vec3(1.0, 0.92, 0.70), gold, warm);
    sky = mix(sky, glow, (0.42 * pow(sun, 10.0) + 0.55 * pow(sun, 50.0)) * max(warm, SunAt.w));
    sky += vec3(0.27, 0.19, 0.095) * (pow(sun, 125.0) * SunAt.w);
    if (Hour.w + MoonAt.w > 0.0) return at_night(sky, ray, moon);
    return min(sky, vec3(1.0));
}

// Pick a different family at birth, while it is still invisible. Each generation begins on the same flat floor.
// The crown rises first, leans in the wind and unravels. The gaps open at different times all around the eye.
vec4 family(float turn, float height, float count, float wind, float layer, float detail) {
    float x = fract(turn) * count;
    float cell = floor(x);
    float seed = fract(cell * 0.618034 + layer * 0.317);
    float age = BanksAt.y + seed + layer * 0.27;
    float which = mod(cell * 5.0 + 7.0 * floor(age) + layer * 3.0, 16.0);
    age = fract(age);
    float life = smoothstep(0.0, 0.33, age) * (1.0 - smoothstep(0.62, 1.0, age));
    float size = fract(which * 0.398 + seed * 0.708);
    float strength = smoothstep(-0.15, 0.32, BanksAt.x + 0.23 * layer - size);
    float rise = mix(0.15, 1.0, life * strength);
    float y = height / (0.18 + (0.64 + 0.38 * seed) * Wind.z * rise);
    float across = fract(x) - 0.5;
    float lean = wind * y * (age - 0.28) * 0.13;
    across = (across - lean) / (0.62 + 0.38 * rise);
    // The texture has an empty border. Its depth still takes part in the blend between the two streams.
    vec4 face = vec4(0.0, 128.0 / 255.0, 128.0 / 255.0, 0.0);
    if (y > -0.094 && y < 0.890) {
        vec2 uv = clamp(vec2(across + 0.5, 0.102 + y), vec2(0.008), vec2(0.992));
        face = texture2D(Banks, (vec2(mod(which, 8.0), floor(which / 8.0)) + uv) / vec2(8.0, 2.0));
    }
    float tear = (1.0 - life) + max(wind * across, 0.0) + 0.4 * age;
    face.r += detail * (0.64 + tear) * smoothstep(0.0, 0.28, face.r) - 0.53 * (1.0 - rise) * (0.43 + face.a);
    face.r *= smoothstep(0.0, 0.14, life * strength) * (1.0 - smoothstep(0.45, 0.495, abs(fract(x) - 0.5)));
    return face;
}

// Two streams meet softly where the wind is coming straight towards the eye.
vec4 bank(float turn, float height, float count, float wind, float layer, float drift, float detail) {
    // Outside the meeting place only one of the two pictures contributes.
    if (wind <= -0.20) return family(turn + drift, height, count, wind, layer, detail);
    vec4 b = family(turn - drift, height, count, wind, layer, detail);
    if (wind >= 0.20) return b;
    vec4 a = family(turn + drift, height, count, wind, layer, detail);
    return mix(a, b, smoothstep(-0.20, 0.20, wind));
}

vec3 in_light(vec4 face, float side, float sun, float moon, float detail) {
    vec2 slope = 2.0 * face.gb - 1.0;
    float foot = 1.0 - smoothstep(0.04, 0.32, face.a);
    float edge = 1.0 - smoothstep(0.42, 0.62, face.r);
    float lit = 0.35 + 0.30 * slope.y + 0.40 * slope.x * side + 0.33 * face.a - 0.28 * foot + detail;
    vec3 body = mix(Dark, Bright, smoothstep(-0.24, 0.98, lit));
    vec3 violet = mix(vec3(0.27, 0.20, 0.42), vec3(0.61, 0.43, 0.57), 0.49 + 0.37 * slope.x * side + detail);
    body = mix(body, violet, Hour.y * 0.89);
    float low = Hour.y * (0.33 + 0.67 * sun);
    vec3 embers = mix(vec3(1.0, 0.63, 0.43), vec3(1.0, 0.41, 0.12), Hour.z);
    body = mix(body, embers, low * foot * 0.96);
    vec3 rim = mix(vec3(0.55, 0.75, 1.0), vec3(1.0, 0.99, 0.89), Hour.x);
    rim = mix(rim, vec3(1.0, 0.76, 0.35), Hour.y);
    // Only the thin part directly in front of the moon catches its light. Elsewhere the bank just hides the stars.
    float night = 1.0 - max(Hour.x, Hour.y);
    body = mix(body, mix(Dark, Bright, 0.30), 0.63 * night);
    float silver = smoothstep(0.984, 1.0, moon) * MoonAt.w * (1.0 - smoothstep(0.36, 0.84, face.r));
    body += vec3(0.12, 0.17, 0.23) * (silver * night);
    float lining = pow(sun, 5.0) * max(SunAt.w, Hour.y);
    float facing = smoothstep(-0.42, 0.67, slope.x * side + slope.y * (0.64 - Hour.y));
    return mix(body, rim, edge * min(1.0, 0.25 * Hour.x * facing + 0.71 * lining + low * (0.38 + 0.41 * facing))) + Firelight * (0.17 * foot);
}

// Look up through a broken sheet. The rolls halve in size at each doubling of distance. Crossfade between
// scales to keep their width and depth in proportion right up to the last few rows above the hills.
vec4 flakes(float turn, float level, float wind, float across, vec3 pale, vec2 broad) {
    float depth = 0.42 / max(level - 0.070, 0.032);
    float band = max(0.0, log2(depth));
    float layer = exp2(floor(band));
    float passage = Drift.z + BanksAt.y * 0.0625;
    float slope = 0.085 * wind * broad.y;
    vec2 banks = texture2D(Noise, vec2(2.0 * turn - passage, 1.48 * level + slope)).rg;
    float patchiness = 0.69 * banks.r + 0.31 * broad.g;
    float lane = smoothstep(0.41, 0.65, patchiness);
    if (lane == 0.0) return vec4(0.0);
    vec2 at = vec2((turn * 15.0 - passage) * layer, band * 1.05) + 0.045 * banks;
    vec2 next = vec2(at.x * 2.0 - 0.045 * banks.x, at.y);
    float fade = smoothstep(0.10, 0.90, fract(band));
    vec3 tuft = mix(texture2D(Noise, at).rgb, texture2D(Noise, next).rgb, fade);
    // A second point towards the light gives both the rounded shoulder and its slope. In daylight the blue
    // channel (cell boundaries) would cut the tufts into polygons. Keep it only for the folds against the sunset.
    float day = Hour.x * (1.0 - Hour.y);
    vec2 higher = vec2(0.043 * across * day, 0.045 - 0.013 * day);
    float above = mix(texture2D(Noise, at - higher).r, texture2D(Noise, next - higher).r, fade);
    float fluff = tuft.r + (tuft.g - 0.5) * 0.22 - (tuft.b - 0.5) * 0.27;
    float roundness = 0.67 * tuft.r + 0.33 * above + 0.15 * (tuft.g - 0.5);
    float resolved = smoothstep(0.10, 0.18 + 0.03 * day, level);
    float thickness = mix(fluff, roundness, day) + (patchiness - 0.56) * 0.24;
    float cover = smoothstep(0.35 - 0.12 * day, 0.66 + 0.24 * day, thickness);
    float light = clamp(0.53 + 0.80 * (tuft.r - above) + 0.25 * tuft.g, 0.15, 1.0);
    light = mix(light, smoothstep(0.04, 0.94, 0.49 + 1.22 * (tuft.r - above) + 0.19 * cover), day);
    float cloud = lane * mix(0.40 + 0.27 * banks.g, cover, resolved);
    return vec4(mix(Dark, pale, light), cloud * Layers.x * (0.50 + 0.44 * resolved));
}

// A tapering bundle of ice crystals. The wisps share a wind but separate towards the end of the fall streak.
float cirrus(float turn, float level, float wind, vec2 broad, vec2 fine) {
    float brush = turn * 10.0 - Drift.z * 2.0;
    float along = fract(brush) - 0.5;
    float lift = mod(floor(brush), 2.0);
    float stroke = mod(floor(brush), 10.0);
    float varied = smoothstep(0.67, 1.0, Layers.y);
    float reach = 1.0 - varied * (0.32 * lift + 0.19 * step(2.0, mod(stroke, 4.0)));
    float hook = mix(smoothstep(0.17, 0.41, along), smoothstep(0.04, 0.32, along) * (1.0 - lift), varied);
    float spine = 0.209 + 0.074 * lift + 0.113 * along * wind - 0.034 * hook + 0.019 * (broad.y - 0.5);
    float y = level - spine;
    float spread = 0.018 + 0.012 * broad.r - along * 0.016;
    float haze = 1.0 - smoothstep(0.0, spread * 1.45, abs(y));
    if (haze == 0.0) return 0.0;
    vec2 silk = texture2D(Noise, vec2(turn * 2.0 - Drift.z, y * 19.0 + 0.042 * fine.r)).rg;
    float lines = smoothstep(0.29, 0.79, silk.r * 0.71 + silk.g * 0.29);
    float feather = 1.0 - smoothstep(0.12, 0.47, abs(along) / reach + 0.14 * (silk.g - 0.5));
    return Layers.y * feather * haze * (0.085 + 0.58 * lines) * (0.49 + 0.63 * broad.r);
}

// One sustained updraft beyond the hills. Its billows reach the stable air and spread downwind into a shelf.
// It stays over the same ground as the ordinary banks pass in front.
vec4 anvil(vec2 side, float level, float light, float sun, vec2 broad, vec2 fine, float detail) {
    vec2 from = vec2(-Wind.x, Wind.y);
    float x = -dot(side, from);
    float y = (level - 0.10) / (0.10 + 0.10 * BanksAt.z);
    float edge = 0.012 * (broad.r - 0.5) + detail * 0.046;
    vec2 uv = clamp(vec2(0.46 + (x + edge) * 2.42, 0.10 + y * 0.77), vec2(0.008), vec2(0.992));
    vec4 body = texture2D(Banks, (vec2(3.0, 0.0) + uv) / vec2(8.0, 2.0));
    float tower = smoothstep(0.32, 0.47, body.r + detail);
    vec3 colour = in_light(body, light, sun, 0.0, detail);
    float along = (x - 0.079) / 0.175;
    float tip = along * along;
    float under = 0.60 + 0.29 * tip + 0.08 * along + 0.105 * (fine.g - 0.5) + 0.075 * (broad.g - 0.5);
    float crest = 0.97 - 0.041 * tip + 0.030 * (fine.r - 0.5) + 0.06 * detail;
    // Ice leaves the far end of the shelf in thin strands, carried horizontally by the wind.
    float ice = smoothstep(0.04, 0.90, along);
    under += ice * 0.046;
    float shelf = smoothstep(under - 0.045, under + 0.065, y) * (1.0 - smoothstep(crest - 0.03, crest + 0.036, y));
    shelf *= 1.0 - smoothstep(0.71, 1.10, tip + edge * 11.0);
    if (ice * shelf > 0.0) {
        float threads = texture2D(Noise, vec2(x * 1.3 - Drift.z, y * 4.7 + 0.12 * broad.r)).g;
        shelf *= 1.0 - ice * (0.12 + 0.79 * smoothstep(0.21, 0.80, threads));
    }
    float lit = clamp(0.28 + 0.63 * smoothstep(min(under, 0.88), 0.98, y) + 0.23 * light * along + 0.45 * (broad.r - 0.5) + detail, 0.0, 1.0);
    colour = mix(colour, mix(Dark, Bright, lit), shelf * (1.0 - tower * (1.0 - smoothstep(0.70, 0.87, y))));
    float shape = max(tower, shelf) * step(0.0, dot(vec2(side.y, -side.x), from));
    return vec4(mix(colour, Low, 0.18), shape * BanksAt.z);
}

// A high ceiling beyond a ragged lower deck. Lightning travels through the thin places in the latter.
vec3 storm(vec3 ray, float up, vec2 broad, vec2 fine, float ceiling) {
    float depth = 0.48 * broad.x + 0.31 * fine.y + 0.21 * fine.x;
    float low = smoothstep(0.31, 0.62, depth + 0.24 * (up - 0.24));
    float torn = smoothstep(0.33, 0.70, broad.y + 0.21 * (fine.x - 0.5));
    float gap = (1.0 - 0.74 * low) * (1.0 - 0.71 * torn);
    vec3 colour = mix(vec3(0.025, 0.041, 0.079), vec3(0.15, 0.215, 0.31), gap * (1.0 - 0.65 * up));
    float centre = max(0.0, dot(ray, Strike.xyz));
    float inside = 0.59 * pow(centre, 30.0) + 0.23 * pow(centre, 5.0);
    float light = Flash * 0.33 + Strike.w * inside;
    return colour + vec3(0.50, 0.65, 0.88) * (light * (0.18 + gap + 0.32 * ceiling));
}

vec3 shower(vec3 sky, vec3 ray, vec3 sight, float up, float sun, vec2 broad, vec2 fine, float ceiling, inout float direct) {
    // The front moves east. First the west closes, then (over wet ground) it opens again.
    float travel = mix(-ray.x - 0.64, ray.x + 0.53, Weather.z);
    float edge = travel + 2.95 * (Weather.x - mix(0.56, 0.35, Weather.z)) + 0.36 * (up - 0.24);
    edge += 0.30 * (broad.y - 0.5) + 0.09 * (fine.x - 0.5);
    float wall = smoothstep(-0.035, 0.085, edge);
    direct *= (1.0 - wall) * (1.0 - Weather.y);
    float below = up - 0.20 + 0.115 * (broad.x - 0.5) + 0.042 * (fine.g - 0.5) - 0.05 * Weather.y;
    float belly = smoothstep(-0.015, 0.012, below);
    float grey = 0.46 * ceiling + 0.31 * broad.y + 0.23 * fine.x;
    vec3 heavy = mix(vec3(0.19, 0.23, 0.36), vec3(0.62, 0.67, 0.77), smoothstep(0.14, 0.84, grey));
    heavy *= 1.0 - 0.27 * smoothstep(0.0, 0.095, below);
    float curtain = texture2D(Noise, vec2(ray.y * 2.0 - ray.x * 1.7 - up * 0.29 + Drift.z, up * 0.30)).r;
    vec3 rain = mix(vec3(0.48, 0.56, 0.65), vec3(0.80, 0.82, 0.83), curtain);
    vec3 front = mix(rain, heavy, belly);
    float lip = 1.0 - smoothstep(0.0, 0.022, abs(below));
    float silver = max(1.0 - smoothstep(0.05, 0.17, edge), 0.49 * lip);
    front = mix(front, vec3(1.0, 0.91, 0.72), silver * (0.38 + 0.53 * sun) * (1.0 - Weather.y));
    sky = mix(sky, front * (0.25 + 0.75 * Hour.x), max(wall, Weather.y));
    float out_again = Weather.z * Hour.x;
    // Straight through a gap in the lip. The unnormalised sight line keeps the shafts straight in the picture.
    float beam = dot(sight.xy, vec2(-SunAt.y, SunAt.x)) + sight.z * 0.38;
    float shafts = texture2D(Noise, vec2(beam * 1.27, Drift.y)).r;
    float gap = smoothstep(-0.16, 0.03, edge) * (1.0 - smoothstep(0.06, 0.44, edge));
    float under = 1.0 - smoothstep(-0.036, 0.014, below);
    sky += vec3(0.065, 0.058, 0.043) * (out_again * gap * under * smoothstep(0.33, 0.74, shafts) * sun);
    // The primary arc is centred on the antisolar point, red on the outside.
    float arc = dot(ray, -SunAt.xyz);
    vec3 bow = 1.0 - smoothstep(vec3(0.002), vec3(0.017), abs(vec3(arc) - vec3(0.741, 0.752, 0.763)));
    return sky + bow * (0.22 * out_again * (1.0 - smoothstep(0.26, 0.50, SunAt.z)));
}

void main() {
    vec3 middle = Ahead + (1.0 - place.y * 2.0) * Above;
    vec3 sight = middle + (place.x * 2.0 - 1.0) * Aside;
    vec3 ray = normalize(sight);
    float up = max(ray.z, 0.0), turn = atan(ray.x, -ray.y) * 0.15915494;
    vec2 side = vec2(-ray.y, ray.x);
    if (Drift.w > 0.5) {
        vec2 along = vec2(dot(ray.xy, Wind.xy), dot(side, Wind.xy)) / (up + 0.19);
        vec2 broad = texture2D(Noise, along * vec2(0.19, 0.27) - vec2(Drift.z, 0.0)).rg;
        vec2 fine = texture2D(Noise, along * vec2(0.54, 0.88) - vec2(Drift.z * 3.0, 0.0) + broad * 0.06).rg;
        float ceiling = texture2D(Noise, along * vec2(0.19, 0.56) - vec2(Drift.y, 0.0) + broad * 0.06).g;
        vec2 folds = texture2D(Noise, vec2(turn * 14.0, up * 3.2) + vec2(Drift.z, 0.0) + fine * 0.055).rg;
        gl_FragColor = vec4(storm(ray, up, broad, mix(fine, folds, 0.55), ceiling) * 0.8, 0.2);
        return;
    }
    float sun = max(dot(ray, SunAt.xyz), 0.0), moon = max(dot(ray, MoonAt.xyz), 0.0);
    vec3 sky = clear_sky(ray, up, sun, moon);
    vec3 limit = max(sky, vec3(1.0));
    // A condensation level stays horizontal all the way to the sides. Only the heavenly bodies use the
    // elevation of each individual ray, which decreases towards both ends of a row in the picture.
    float level = max(0.0, normalize(middle).z);
    float wind = dot(side, Wind.xy), angle = asin(level);
    vec2 broad = texture2D(Noise, vec2(turn * 4.0 - Drift.z, angle * 0.88)).rg;
    vec2 fine = texture2D(Noise, vec2(turn * 12.0 - Drift.z * 3.0, angle * 2.4) + broad * 0.072).rg;
    vec2 folds = texture2D(Noise, vec2(turn * 31.0 - Drift.z * 8.0, angle * 5.5) + fine * 0.048).rg;
    float ceiling = 0.65 * broad.g + 0.35 * fine.r;
    float veil = (0.32 + 0.66 * ceiling) * Wind.w;
    sky = mix(sky, Bright, veil);
    float direct = (1.0 - veil) * SunAt.w;
    float detail = dot(fine - 0.5, vec2(0.18, 0.14)) + dot(folds - 0.5, vec2(0.21, 0.14));
    vec3 pale = mix(Bright, vec3(1.0, 0.60, 0.31), Hour.y);
    if (Layers.y > 0.0) {
        float ice = cirrus(turn, level, wind, broad, fine);
        sky = mix(sky, pale, ice);
        direct *= 1.0 - ice;
    }
    float across = dot(side, mix(MoonAt.xy, SunAt.xy, max(Hour.x, Hour.y)));
    if (Layers.x > 0.0) {
        vec4 field = flakes(turn, level, wind, across, pale, broad);
        sky = mix(sky, field.rgb, field.a);
        direct *= 1.0 - field.a;
    }
    if (BanksAt.z > 0.0 && BanksAt.w > 0.0) {
        vec4 tower = anvil(side, level, across, sun, broad, fine, detail);
        tower.a *= BanksAt.w;
        sky = mix(sky, tower.rgb, tower.a);
        direct *= 1.0 - tower.a;
    }
    if (BanksAt.w == 0.0 && Weather.x == 0.0 && Weather.w == 0.0 && Layers.z == 0.0 && SunAt.w == 0.0) {
        gl_FragColor = vec4(min(sky, limit) * 0.8, 0.2);
        return;
    }
    vec2 bend = (broad - 0.5) * vec2(0.007, 0.014) + (fine - 0.5) * vec2(0.004, 0.012) + (folds - 0.5) * vec2(0.002, 0.006);
    float high = level + bend.y * 0.36;
    vec4 distant = family(turn + bend.x - Drift.y, (high - 0.084) * 10.1, 39.0, wind, 2.0, detail);
    vec4 far_bank = bank(turn + bend.x, (high - 0.111) * 5.3, 19.0, wind, 1.0, Drift.y, detail);
    vec4 near_bank = bank(turn + bend.x, (high - 0.159) * 3.0, 10.0, wind, 0.0, Drift.x, detail);
    float haze = (1.0 - smoothstep(0.09, 0.31, up + 0.07 * (broad.x - 0.5))) * Layers.z;
    float soft = 0.15 * (1.0 - max(Hour.x, Hour.y));
    float far_alpha = smoothstep(0.33 - soft, 0.45 + soft, far_bank.r) * BanksAt.w;
    float near_alpha = smoothstep(0.34 - soft, 0.44 + soft, near_bank.r) * BanksAt.w * (1.0 - BanksAt.z);
    float row = smoothstep(0.30 - soft, 0.50 + soft, distant.r) * BanksAt.w;
    sky = mix(sky, mix(in_light(distant, across, sun, moon, detail), Low, 0.52), row);
    sky = mix(sky, mix(in_light(far_bank, across, sun, moon, detail), Low, 0.21), far_alpha);
    sky = mix(sky, mix(Low, pale, 0.46), haze);
    sky = mix(sky, in_light(near_bank, across, sun, moon, detail), near_alpha);
    direct *= (1.0 - row) * (1.0 - far_alpha) * (1.0 - near_alpha);
    float disc = 1.0 - smoothstep(0.021, 0.024, length(ray - SunAt.xyz));
    if (Weather.w > 0.5) {
        float grey = 0.54 * broad.x + 0.27 * fine.g + 0.19 * folds.r;
        vec3 snow = mix(vec3(0.42, 0.50, 0.64), vec3(0.78, 0.81, 0.86), smoothstep(0.23, 0.79, grey));
        snow = mix(snow, vec3(0.83, 0.85, 0.89), far_alpha * 0.43);
        snow = mix(snow, vec3(0.46, 0.53, 0.65) + detail, near_alpha * 0.33);
        snow = mix(snow, vec3(0.97, 0.85, 0.69), (1.0 - smoothstep(0.10, 0.21, high)) * 0.74);
        snow = mix(snow, vec3(1.0, 0.96, 0.85), 0.79 * pow(sun, 24.0));
        snow += vec3(0.12, 0.10, 0.085) * disc;
        sky = mix(sky, snow * (0.24 + 0.76 * Hour.x), 0.89 + Weather.y * 0.10);
        direct = 0.0;
    } else if (Weather.x > 0.0) {
        sky = shower(sky, ray, sight, up, sun, broad, mix(fine, folds, 0.45), ceiling, direct);
    }
    vec3 light = min(sky, limit) + vec3(1.42, 1.18, 0.72) * (disc * direct);
    gl_FragColor = vec4(light * 0.8, 0.2);
}
)";

}  // namespace beyond
