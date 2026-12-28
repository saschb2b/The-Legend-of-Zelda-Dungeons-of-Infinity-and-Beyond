// The shaders of a floor that is polished. What gives light above it lies in it: torches as streaks that are drawn out towards the eye, windows as pale
// fields, and where rain has come in below one, the rings of its drops. How much of each is a number of the floor (GroundStyle::Carries), and how smooth
// it is at a place says its skin: joints and what lies along the walls are dull, so the picture in it is as broken as the floor.
//
// All of this is arithmetic and reads no picture. Who stands on the floor comes from the mirror (mirror.h).
#pragma once

namespace beyond {

// Of a flame, for all qualities
constexpr const char* kStreak = R"(
uniform vec4 Polish;        // how much is seen in the floor of who stands on it, of flames and of windows, and whether rain has come in below these
// It is brightest where a mirror would show the flame. Behind that it ends soon, and towards the eye it gets wider and fainter. `leans` is by how much a
// stone lies askew: it shows that of another place.
vec3 streak_of(vec4 lamp, vec4 of_lamp, vec3 at, vec2 leans) {
    float high = max(lamp.z - at.z, 1.0);
    vec2 eye = EyeAt.xy - lamp.xy, along = normalize(eye), way = at.xy - lamp.xy + leans * (2.0 * high);
    float down = dot(way, along) - length(eye) * high / (high + EyeAt.z - at.z), aside = abs(dot(way, vec2(-along.y, along.x))) - (of_lamp.a > 2.5 ? 4.7 : 0.0);
    float off = aside / (4.5 + 0.14 * max(down, 0.0)), far = down > 0.0 ? down / 90.0 : down / -10.0;
    return of_lamp.rgb * (exp(-off * off) / (1.0 + far * far * (1.0 + far * far)));
}
// Only what rises above 40 pixels keeps it away, a pillar or a wall. Whoever stands before a flame is seen in the floor himself, and his shadow, which reaches
// higher the further away it is, would end in there with a hard line.
vec3 streaks(vec3 at, vec2 leans) {
    vec4 first = 1.0 - clamp(until_first * 9.8 - 7.8, 0.0, 1.0), second = 1.0 - clamp(until_second * 9.8 - 7.8, 0.0, 1.0);
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        if (LampColour[i].a > 1.5) sum += streak_of(LampAt[i], LampColour[i], at, leans) * first[i];
        if (LampColour[i + 4].a > 1.5) sum += streak_of(LampAt[i + 4], LampColour[i + 4], at, leans) * second[i];
    }
    return sum;
}
)";

// Where in a window the line ends that the floor throws back from the eye: beside its middle, and below that. The third is how high that is, or 0 if it goes elsewhere.
constexpr const char* kThrownBack = R"(
vec3 thrown_back(vec4 window, vec4 turn, vec3 at) {
    vec2 middle = window.xy - SunFall.xy * window.z, before = normalize(turn.zw), across = vec2(-before.y, before.x);
    float times = dot(at.xy - middle, before) / dot(EyeAt.xy - at.xy, before), high = (EyeAt.z - at.z) * times;
    if (times <= 0.0 || times > 2.0) return vec3(0.0);
    return vec3(dot(at.xy + (at.xy - EyeAt.xy) * times - middle, across) * sign(dot(across, turn.xy)), window.z - at.z - high, high);
}
)";

// In the best qualities the windows have their bars, and drops stir all of it. The stones lie level, so nothing else does.
constexpr const char* kPolishedFloor = R"(
// The windows that the storm stands behind. The higher up a place of one is the softer it gets.
vec3 windows_in_floor(vec3 at, vec2 leans, float film) {
    vec3 all = vec3(0.0);
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w || Polish.z <= 0.0) break;
        vec3 hit = thrown_back(PaneAt[i], PaneTurn[i], at);
        float soft = mix(1.5, 0.7, film) + mix(0.045, 0.020, film) * hit.z;
        vec2 place = hit.xy + leans * (2.0 * hit.z), over = abs(place) - vec2(furthest(), Pane.z);
        asked = float(i);
        if (hit.z > 0.0 && max(over.x, over.y) < soft) all += stained(place) * passes(place, soft);
    }
    vec3 sky = Sun / max(max(Sun.r, max(Sun.g, Sun.b)), 0.001);
    return all * mix(sky, vec3(1.0), 0.40) * 0.78;  // of the panes, which are paler than what falls through them
}
// One drop after another falls on it, each at a place of its own, and few at a time. The slope of its ring
vec2 rings_of_drips(vec2 at, float time) {
    vec2 cell = floor(at / 12.0);
    float own = fract(sin(dot(cell, vec2(12.99, 78.23))) * 437.585), turn = time / 150.0 + own * 9.0, age = fract(turn) * 3.0;
    if (age >= 1.0) return vec2(0.0);
    vec2 dice = fract(vec2(own * 91.7, own * 37.3) + floor(turn) * vec2(0.37, 0.61)), way = at - (cell + 0.36 + 0.28 * dice) * 12.0;
    float far = length(way), off = far - age * 4.2;
    return way * (sin(clamp(off, -1.0, 1.0) * 3.1416) * (1.0 - age) * (1.0 - age) / max(far, 0.3));
}
// `even` is how smooth it is there for flames, which every stone shows in its own way, and for windows.
vec3 lies_in_floor(vec3 at, vec2 leans, float film, vec2 even) {
    return streaks(at, leans) * (Polish.y * even.x) + windows_in_floor(at, leans, film) * (Polish.z * (1.0 + 0.6 * film) * even.y);
}
)";

// The lighter ones have both on the canvas of their light, all stones level and no bars in the windows, which are only a soft field there: light of the flames and of
// the storm, and in alpha how much shines white.
constexpr const char* kPolishOnCanvas = R"(
uniform vec4 PaneAt[6], PaneTurn[6];
vec4 lies_in_floor(vec3 at) {
    vec3 sum = streaks(at, vec2(0.0));
    float panes = 0.0;
    for (int i = 0; i < 6; i++) {
        if (float(i) >= Pane.w || Polish.z <= 0.0) break;
        vec3 hit = thrown_back(PaneAt[i], PaneTurn[i], at);
        vec2 inside = smoothstep(-9.0, 9.0, Pane.yz - abs(hit.xy));
        panes += step(0.001, hit.z) * inside.x * inside.y / (1.0 + hit.z * hit.z / 3600.0);
    }
    return vec4(sum * (1.15 * Polish.y) + Sun / max(max(Sun.r, max(Sun.g, Sun.b)), 0.001) * (0.55 * panes * Polish.z), dot(sum, vec3(0.30, 0.59, 0.11)) * 0.68 * Polish.y + 0.30 * panes * Polish.z);
}
)";
// Only smooth stone has it. The colour of cloth and of a border is fuller than that of any stone that one polishes.
constexpr const char* kSmoothStone = R"(
float smooth_stone(vec3 colour) { return smoothstep(0.54, 0.62, colour.b / max(max(colour.r, colour.g), 0.01)); }
)";
constexpr const char* kPolishedPlain = R"(
uniform vec4 Polish;
// How much a place of a floor shines. What nobody has polished does it where it stands out, and there its skin is brighter than the drawing. In the rain all does.
float polished(vec3 colour) {
    if (Polish.y > 0.0) return smooth_stone(colour);
    return Night.z > 0.0 ? 1.0 : clamp(0.25 + 6.0 * (skin_tone - 1.0), 0.0, 2.5);
}
// The canvas of the smallest quality has so few points that it knows nothing of cloth. So it only says in alpha how much of the flames lies in the floor, and
// their light is worked out here, where one sees the stone: as strong as on the other canvas (kPolishOnCanvas) and in the colour of what light there is, but
// warmer, because also where somebody's shadow lies it is a flame that one sees.
vec3 light_in_floor(vec4 much) {
    vec3 colour = much.rgb + vec3(1.0, 0.5, 0.15);
    return colour * (2.0 * much.a / ((1.0 - 0.56 * much.a) * dot(colour, vec3(0.30, 0.59, 0.11))));
}
)";

}  // namespace beyond
