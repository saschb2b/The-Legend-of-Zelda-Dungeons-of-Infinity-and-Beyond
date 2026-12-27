// The shaders of the light that one sees in the air below a tall window (shafts.h).
#pragma once

namespace beyond {

constexpr const char* kShaftVertex = R"(
attribute vec3 in_Position;     // across the window and down it, from -1 to 1, and on the way of its light from the glass (0) to the floor (1)
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down;
uniform vec3 EyeAt;
uniform vec4 Pane, PaneAt, PaneTurn, SunFall;
uniform float Floor;
varying vec4 from;      // where the eye's ray comes into the light: across the window, down it, how far it has fallen until there, and how high over the floor that is
varying vec4 goes;      // and what the ray adds to that on as long a way as it has behind it
varying float way;      // which is so long
const float kAside = 2.5;   // so much wider than its window, because it is soft
vec4 in_light(vec3 at) {
    vec2 on = at.xy + SunFall.xy * at.z - PaneAt.xy;
    vec2 there = vec2(dot(on, PaneTurn.xy), dot(on, PaneTurn.zw));
    return vec4(there, PaneAt.z + there.y * PaneAt.w - at.z, at.z - Floor);
}
void main() {
    vec3 glass = Middle + Along * (in_Position.x * (Pane.y + kAside)) + Down * (in_Position.y * Pane.z);
    vec3 at = glass + vec3(SunFall.xy, -1.0) * ((glass.z - Floor) * in_Position.z);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    from = in_light(at);
    goes = from - in_light(EyeAt);
    way = length(at - EyeAt);
}
)";

constexpr const char* kShaftFragment = R"(
varying vec4 from;
varying vec4 goes;
varying float way;
uniform vec3 Tint;
#ifdef FULL
#define PLACES 5
#else
#define PLACES 3
#endif
void main() {
    // It ends at a side, at the glass or at the floor.
    vec2 sides = (sign(goes.xy) * (Pane.yz + vec2(2.5, 0.0)) - from.xy) / (goes.xy + sign(goes.xy) * 0.00001);
    float last = clamp(min(min(sides.x, sides.y), min(from.z / max(-goes.z, 0.00001), from.w / max(-goes.w, 0.00001))), 0.0, 1.0), much = 0.0;
    for (int i = 0; i < PLACES; i++) {
        vec4 at = from + goes * (last * (float(i) + 0.5) / float(PLACES));
        // Its bars are too narrow to stand in the air as lines. Close over the floor it would only make the patch pale.
        much += passes(at.xy, 1.6 + Falling.z * at.z) * (1.0 - Falling.w * at.z) * smoothstep(0.0, 6.0, at.z) * (0.25 + 0.75 * smoothstep(0.0, 30.0, at.w));
    }
    vec4 at = from + goes * (last * 0.5);
    float turn = Falling.x * 6.2832, dust = 0.80 + 0.20 * sin(at.x * 0.21 + at.y * 0.047 + 37.0 * turn + 1.7 * sin(at.y * 0.031 - 23.0 * turn)) * sin(at.z * 0.043 - 29.0 * turn + at.x * 0.09);
    gl_FragColor = vec4(Tint * (much / float(PLACES) * min(last * way / 60.0, 1.5) * dust), 1.0);
}
)";

}  // namespace beyond
