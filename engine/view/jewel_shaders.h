// The window of the Water Temple as the game draws it: half round with its flat side up, and in dark metal stones of coloured glass that are an
// orange blossom with red petals and green leaves, below a violet arch. The light that falls through it keeps its own pattern (window_shaders.h).
#pragma once

namespace beyond {

constexpr const char* kJewels = R"(
bool has_jewels() { return Pane.x > 3.5 && Pane.x < 4.5; }
// How far outside of the opening a place is, as one sees it
float edge_of(vec2 at) {
    if (!has_jewels()) return outside_of(at);
    float corner = at.y > 0.0 ? 6.8 : 0.8;
    vec2 over = abs(at) - Pane.yz + corner;
    return length(max(over, 0.0)) + min(max(over.x, over.y), 0.0) - corner;
}
float from_line(vec2 at, vec2 from, vec2 to) {
    vec2 way = to - from, on = at - from;
    return length(on - way * clamp(dot(on, way) / dot(way, way), 0.0, 1.0));
}
// The stone that is nearest to a place: its colour, and how far away its edge is. Below 0: inside. Measured in pixels of the drawing, whose opening is
// 26 wide and 14 high.
vec4 jewel_at(vec2 at) {
    vec2 on = vec2(abs(at.x), at.y) * vec2(13.0, 7.0) / Pane.yz, aside = abs(on - vec2(9.5, -0.5)) - 1.05;
    float blossom = length(on - vec2(0.0, -1.0)) - 2.05;
    float drop = max(abs(on.y - 4.55) - 1.35, on.x - 1.1 - 0.55 * min(on.y - 3.2, 1.4));
    float orange = min(min(blossom, drop), from_line(on, vec2(7.8, -4.4), vec2(10.1, -3.6)) - 0.62);
    float arch = max(abs(length(vec2(on.x, on.y + 0.6) * 1.18) - 5.05) - 0.95, on.y + 1.0);
    float violet = min(arch, length(max(aside, 0.0)) + min(max(aside.x, aside.y), 0.0) - 0.45);
    float red = from_line(on, vec2(5.2, 0.75), vec2(3.0, 2.45)) - 0.85;
    float green = max(abs(length(vec2(on.x - 1.2, on.y * 1.05 + 1.68)) - 8.1) - 1.0, max(2.0 - on.y, 4.0 - on.x));
    vec4 found = vec4(0.97, 0.66, 0.16, orange);
    if (violet < found.w) found = vec4(0.41, 0.31, 0.97, violet);
    if (red < found.w) found = vec4(0.85, 0.09, 0.09, red);
    if (green < found.w) found = vec4(0.09, 0.63, 0.16, green);
    return found;
}
)";

}  // namespace beyond
