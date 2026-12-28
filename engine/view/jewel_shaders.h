// The window of the Water Temple as the game draws it: half round with its flat side up, and in dark metal stones of coloured glass that are an
// orange blossom with red petals and green leaves, below a violet arch. The light that falls through it keeps its own pattern (window_shaders.h).
#pragma once

namespace beyond {

// Shared by the glass, its light in the air and what that light falls on.
constexpr const char* kJewelLight = R"(
uniform float Stir;     // how far the water has moved, or the leaves that hang into a broken roof
float from_line(vec2 at, vec2 from, vec2 to) {
    vec2 way = to - from, on = at - from;
    return length(on - way * clamp(dot(on, way) / dot(way, way), 0.0, 1.0));
}
// The stone that is nearest to a place: its hue, and how far away its edge is. Below 0: inside. Measured in pixels of the drawing, whose opening is
// 26 wide and 14 high.
vec2 jewel_in(vec2 at, vec2 size) {
    vec2 on = vec2(abs(at.x), at.y) * vec2(13.0, 7.0) / size, aside = abs(on - vec2(9.5, -0.5)) - 1.05;
    float blossom = length(on - vec2(0.0, -1.0)) - 2.05;
    float drop = max(abs(on.y - 4.55) - 1.35, on.x - 1.1 - 0.55 * min(on.y - 3.2, 1.4));
    float orange = min(min(blossom, drop), from_line(on, vec2(7.8, -4.4), vec2(10.1, -3.6)) - 0.62);
    float arch = max(abs(length(vec2(on.x, on.y + 0.6) * 1.18) - 5.05) - 0.95, on.y + 1.0);
    float violet = min(arch, length(max(aside, 0.0)) + min(max(aside.x, aside.y), 0.0) - 0.45);
    float red = from_line(on, vec2(5.2, 0.75), vec2(3.0, 2.45)) - 0.85;
    float green = max(abs(length(vec2(on.x - 1.2, on.y * 1.05 + 1.68)) - 8.1) - 1.0, max(2.0 - on.y, 4.0 - on.x));
    vec2 found = vec2(0.10, orange);
    if (violet < found.y) found = vec2(0.90, violet);
    if (red < found.y) found = vec2(0.35, red);
    if (green < found.y) found = vec2(0.65, green);
    return found;
}
// The lead between the stones stays dark. The flat top of the window falls furthest away and fades there.
float past_jewel(vec2 at, vec2 size, float edge, float soft) {
    float down = clamp(at.y / size.y, -1.0, 1.0), blur = 0.84 + 0.48 * soft;
    return (0.39 + 0.22 * down) * (1.0 - smoothstep(-blur, blur, edge - 0.08));
}
// What stained glass makes of white light: the game's drawing of it, an orange blossom with red and green leaves on violet.
// Two swells crossing the glass. The same light moves across the gems and their soft image on the floor.
float water_light(vec2 at) {
    float a = sin(at.x * 0.48 + at.y * 0.17 + Stir), b = sin(at.y * 0.53 - at.x * 0.15 - Stir * 0.73);
    return 0.64 + 0.53 * (1.0 - smoothstep(0.0, 0.65, abs(a + b)));
}
vec3 blossom(vec2 at, float hue) {
    vec3 warm = mix(vec3(1.62, 1.07, 0.07), vec3(1.84, 0.12, 0.08), smoothstep(0.10, 0.35, hue));
    vec3 cold = mix(vec3(0.06, 1.08, 0.28), vec3(0.72, 0.18, 1.65), smoothstep(0.65, 0.90, hue));
    return mix(warm, cold, smoothstep(0.35, 0.65, hue)) * water_light(at);
}
)";

constexpr const char* kJewels = R"(
bool has_jewels() { return Pane.x > 3.5 && Pane.x < 4.5; }
// How far outside of the opening a place is, as one sees it
float edge_of(vec2 at) {
    if (!has_jewels()) return outside_of(at);
    float corner = at.y > 0.0 ? 6.8 : 0.8;
    vec2 over = abs(at) - Pane.yz + corner;
    return length(max(over, 0.0)) + min(max(over.x, over.y), 0.0) - corner;
}
vec4 jewel_at(vec2 at) {
    vec2 stone = jewel_in(at, Pane.yz);
    vec3 warm = stone.x < 0.2 ? vec3(0.97, 0.66, 0.16) : vec3(0.85, 0.09, 0.09);
    vec3 cold = stone.x < 0.8 ? vec3(0.09, 0.63, 0.16) : vec3(0.41, 0.31, 0.97);
    return vec4(stone.x < 0.5 ? warm : cold, stone.y);
}
)";

}  // namespace beyond
