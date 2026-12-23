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
float high;
float take(inout float from, float most) {
    float rest = floor(from / most), part = from - rest * most;
    from = rest;
    return part;
}
)";

constexpr const char* kPlantCorner = R"(
uniform vec3 Stands;     // where a thing stands whose corners start at 0. 0 for scenery
vec3 normal;
float light, shape, colours, across, along, own, flex, bough, beside, sway;
float blow, turned;      // how hard the wind blows there, and how far it turns a leaf over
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
// Its place in the room, moved by the wind, but without the height of its plant.
vec3 place() {
    normal.xy = (in_Colour.rg * 255.0 - 128.0) / 127.0;
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.0));
    light = in_Colour.b;
    float numbers = floor(in_Colour.a * 255.0 + 0.5);
    shape = take(numbers, 8.0);
    colours = numbers;
    numbers = in_TextureCoord.x;
    across = take(numbers, 8.0) / 3.0 - 1.0;
    along = take(numbers, 16.0) / 15.0;
    own = take(numbers, 64.0) / 64.0;
    high = numbers;
    numbers = in_TextureCoord.y;
    flex = take(numbers, 32.0) / 31.0;
    bough = take(numbers, 64.0) / 64.0;
    beside = take(numbers, 8.0) / 3.0 - 1.0;
    sway = numbers / 15.0;

    vec3 at = in_Position + Stands;
    float time = Wind.x, passed = gust_passed(at.xy, time - bough * 13.0);
    blow = gust_of(passed) * Wind.y;
    turned = 0.0;
    if (sway > 0.0) {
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
        // While a gust passes each leaf flutters, and waves of undersides that it turns up run over the crown.
        float gusts = min(0.12 * Wind.y + 0.80 * blow, 1.2), stir = wave(time * (0.050 + 0.030 * own) + own * 17.0) * gusts;
        turned = 0.25 * stir + max(wave(time * 0.026 - dot(at.xy, kDownwind) * 0.017 + own * 0.55 + bough * 0.4), 0.0) * gusts;
        if (shape < 0.5) {
            // Where a drop hits one, it nods.
            float drops = time / 90.0 + own * 29.0 + bough * 13.0, hit = fract(drops) * 90.0;
            float nod = Rain * step(fract(sin(floor(drops) * 12.9898 + own * 78.233) * 437.5453), 0.35) * exp(hit * -0.10) * sin(hit * 0.42);
            at.z += along * (0.55 * stir + 0.60 * turned - 2.0 * nod);
            turned += 0.5 * max(nod, 0.0);
        }
    }
    return at;
}
)";

constexpr const char* kPlantVertex = R"(
uniform vec3 Lean;       // what a pixel of height adds to the place of what stands like a card
uniform float Least;     // light that is there even in the dark
uniform vec2 Shaded;     // how much of the main light walls keep from a thing, and how dark the way is that it stands in
uniform vec4 Colours[32]; // and in the first of a plant half the width of a leaf
varying vec4 on;         // across and along a shape, which one it is, and its own number
varying vec4 tint;       // its colour, and half its width in pixels of the game
varying vec4 facing;     // its normal, and light from above
#ifdef FULL
varying vec3 lamps;      // the light of all lamps,
varying vec4 from;       // the way to most of it, and how much of the main light comes through clouds,
varying vec3 toward;     // and that to the eye
#else
varying vec3 shed;       // the light on it
#endif
void main() {
    vec3 at = place() + Lean * high;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = vec4(across, along, shape, own);
    int first = int(colours + 0.5) * 4;
    float bright = clamp(own * 0.92 + 0.20 * light, 0.0, 1.0);
    tint = Colours[first];
    if (shape < 0.5) {
        on.xy *= vec2(1.25, 1.06);
        // Its underside is pale.
        tint.rgb = mix(mix(tint.rgb, Colours[first + 1].rgb, bright), Colours[first + 2].rgb, along * (0.16 + 0.36 * own));
        tint.rgb = mix(tint.rgb, Colours[first + 3].rgb, smoothstep(0.15, 1.0, turned) * (0.20 + 0.45 * along));
    } else if (shape < 1.5) {
        tint.rgb = mix(Colours[first + 1].rgb, Colours[first + 2].rgb, normal.z * light);
        // Moss grows on it where it is shady.
        tint.rgb = mix(tint.rgb, Colours[first + 3].rgb, smoothstep(0.45, 0.85, normal.z) * smoothstep(0.15, 0.40, along) * (1.0 - smoothstep(0.55, 0.95, along)) * (0.3 + 0.6 * own));
    } else {
        on.y = along * 2.0 - 1.0;
        tint = vec4(tint.rgb * 0.45, tint.a * 8.0);
    }
    normal = normalize(normal + vec3(kDownwind, 0.0) * (turned * 0.35));
    float open = mix(light, 1.0, 0.24 * Night.z);  // boughs and trunks are told apart in the dark, too
    facing = vec4(normal, open);
#ifdef FULL
    toward = EyeAt - at;
    lamps = vec3(0.0);
    from = vec4(0.0, 0.0, 0.01, moonlight(at.xy));
    for (int i = 0; i < 8; i++) {
        vec3 way = LampAt[i].xyz - at;
        float far = max(length(way), 1.0), near = far * LampAt[i].w, part = max(1.0 - near * near, 0.0);
        vec3 there = LampColour[i].rgb * (part * part);
        lamps += there;
        from.xyz += way / far * dot(there, vec3(0.35, 0.5, 0.15));
    }
#else
    shed = limited(dull_light(at, normal, open, mix(open, 1.0, 0.3) * (1.0 - 0.75 * Shaded.x) * moonlight(at.xy), 0.35) + Least) * (1.0 - Shaded.y);
#endif
}
)";

// How far inside its shape a pixel lies, in halves of its width, and how much light the shape itself lets there.
constexpr const char* kPlantShape = R"(
varying vec4 on;
varying vec4 tint;
varying vec4 facing;
uniform vec4 Canvas;     // the last two: how many pixels of the target show one of the game
float shade;
float inside() {
    shade = 1.0;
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
    if (on.z < 1.5) {
        // Furrows along it, and an uneven edge where it sinks into the ground
        float furrow = sin(on.x * 9.0 + sin(on.y * 9.0 + on.w * 30.0) * 0.9 + on.w * 19.0);
        shade = 0.70 + 0.38 * smoothstep(-0.8, 0.5, furrow);
        return 1.0 - on.y - 0.03 * sin(on.x * 13.0 + on.w * 40.0) - 0.03;
    }
    return 1.0 - length(on.xy);
}
)";

constexpr const char* kPlantFull = R"(
varying vec3 lamps;
varying vec4 from;
varying vec3 toward;
uniform float Least;
uniform vec2 Shaded;
void main() {
    float there = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 normal = normalize(facing.xyz), way = normalize(from.xyz), back = reflect(-normalize(toward), normal), colour = tint.rgb * shade;
    float open = facing.w * shade, key = mix(open, 1.0, 0.2) * (1.0 - 0.75 * Shaded.x) * from.w, wet = on.z < 0.5 ? 0.55 : on.z < 1.5 ? 0.35 : 0.0;
    dull = Ambient * open + Key * (max(dot(normal, KeyFrom), 0.0) * key) + lamps * ((max((dot(normal, way) + 0.35) / 1.35, 0.0) * 0.8 + 0.2) * mix(open, 1.0, 0.4)) + Least;
    shine = Key * (narrow(dot(back, KeyShine), 26.0) * key) + lamps * narrow(dot(back, way), 16.0);
    if (Night.z > 0.0 && on.z < 1.5) {
        // Water stands on it: a second, small and hard light in the first one.
        shine += (Key * (narrow(dot(back, KeyShine), 240.0) * key) + lamps * narrow(dot(back, way), 160.0)) * 2.5;
        // It shows the clouds as well, most of them where one looks along the leaf.
        float along = 1.0 - max(dot(normalize(toward), normal), 0.0);
        shine += Ambient * (Night.z * Night.y * open * (0.08 + 1.1 * along * along));
        colour *= 1.0 - 0.22 * Night.z * open;
    }
    vec3 lit = finished(colour, normal, wet * open, 0.0);
    gl_FragColor = shown(lit * (1.0 - Shaded.y), there);
}
)";

// For their pictures (plant_page.h)
constexpr const char* kPlantPlain = R"(
varying vec3 shed;
uniform vec3 Wet;        // how wet they are, and from where one sees them: the cosine and the sine of the angle
void main() {
    float there = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    vec3 lit = tint.rgb * shed * shade * shade;
    if (Wet.x > 0.0 && on.z < 1.5) {
        // They show the sky, most of it where one looks along a leaf, and the moon.
        vec3 normal = normalize(facing.xyz), eye = vec3(0.0, Wet.zy), back = reflect(-eye, normal);
        float open = facing.w * shade, along = 1.0 - max(dot(eye, normal), 0.0), moon = dot(back, KeyShine);
        float seen = Ambient.r * 0.7 * (0.08 + 1.1 * along * along) + Key.r * (narrow(moon, 26.0) + 2.5 * narrow(moon, 240.0));
        lit = lit * (1.0 - 0.22 * Wet.x * open) + seen * 0.6 * open * open * Wet.x * Strength.x;
    }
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
    on = vec4(across, along, shape, own);
    if (shape < 0.5) on.xy *= vec2(1.25, 1.06);
    if (shape > 1.5) on.y = along * 2.0 - 1.0;
    tint = vec4(shape > 1.5 ? 20.0 : 3.0);
    facing = vec4(1.0);
    dark = Shade;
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
uniform vec4 Colours[32];
varying vec4 on;
varying vec4 tint;
varying vec4 facing;
void main() {
    vec3 at = place();
    at.z = Floor * 2.0 - at.z;
    at -= Lean * high;
    on = vec4(across, along, shape, own);
    if (shape < 0.5) on.xy *= vec2(1.25, 1.06);
    if (shape > 1.5) on.y = along * 2.0 - 1.0;
    int first = int(colours + 0.5) * 4;
    tint = vec4(mix(Colours[first].rgb, Colours[first + 1].rgb, own) * (shape > 1.5 ? 0.5 : 1.0), Colours[first].a * (shape > 1.5 ? 8.0 : 1.0));
    facing = vec4(normal, light);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
}
)";
constexpr const char* kPlantMirroredFragment = R"(
void main() { gl_FragColor = vec4(tint.rgb * facing.w, 1.0) * clamp(inside() * tint.a * 2.0 + 0.5, 0.0, 1.0); }
)";

}  // namespace beyond
