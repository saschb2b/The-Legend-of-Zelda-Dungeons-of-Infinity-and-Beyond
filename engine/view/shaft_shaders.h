// The shaders of the light that one sees in the air below a tall window (shafts.h).
#pragma once

namespace beyond {

constexpr const char* kShaftVertex = R"(
attribute vec3 in_Position;     // across the window and down it, from -1 to 1, and on the way of its light from the glass (0) to the floor (1)
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down;
uniform vec3 EyeAt;
uniform vec4 Pane, PaneAt, PaneTurn, SunFall, Bend;
uniform float Floor;
varying vec2 ray;
#ifdef AROUND
uniform vec2 OverFoot;     // and where it begins (RoomWindow::InAir)
uniform vec4 Goes;
#endif
varying vec4 from;      // where the eye's ray comes into the light: across the window, down it, how far it has fallen until there, and how high over the floor that is
varying vec4 goes;      // and what the ray adds to that on as long a way as it has behind it
#ifdef AROUND
varying vec3 way;       // which is this one
#else
varying float way;      // which is so long
#endif
const float kAside = 2.5;   // so much wider than its window, because it is soft
vec4 in_light(vec3 at) {
    vec2 on = at.xy + SunFall.xy * at.z - PaneAt.xy;
    vec2 there = vec2(dot(on, PaneTurn.xy), dot(on, PaneTurn.zw));
    return vec4(there, PaneAt.z + there.y * PaneAt.w - at.z, at.z - Floor);
}
void main() {
    // What comes from close behind it spreads (Sunlight::near).
    vec2 place = in_Position.xy * vec2(Pane.y + (Pane.x > 10.5 ? Bend.w : 0.0) + kAside, Pane.z);  // furthest() in window_shaders.h
#ifdef AROUND
    vec2 edges = in_Position.y < 0.0 ? Goes.xy : Goes.zw;
    if (in_Position.y > 0.0) place.y -= OverFoot.x;
#endif
    float fallen = (Middle.z + Down.z * place.y - Floor) / (1.0 + SunFall.z * place.y) * in_Position.z;
#ifdef AROUND
    fallen = mix(OverFoot.y, fallen * (in_Position.x < 0.0 ? edges.x : edges.y), in_Position.z);
#endif
    place *= 1.0 + SunFall.z * fallen;
    vec3 at = Middle + Along * place.x + Down * place.y + vec3(SunFall.xy, -1.0) * fallen;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    ray = at.xy - EyeAt.xy;
    from = in_light(at);
    goes = from - in_light(EyeAt);
#ifdef AROUND
    way = at - EyeAt;
#else
    way = length(at - EyeAt);
#endif
}
)";

constexpr const char* kShaftFragment = R"(
varying vec2 ray;
varying vec4 from;
varying vec4 goes;
#ifdef AROUND
varying vec3 way;
#else
varying float way;
#endif
uniform vec3 Tint, EyeAt;
uniform vec4 OnWater;
uniform sampler2D Water;
uniform vec4 SunFall;
uniform float AtFloor;  // so much of it is left right over the floor (Opening::at_floor)
#ifdef FULL
#define PLACES 5
#else
#define PLACES 3
#endif
// In the wood two broad shafts share the breach. Follow the eye to the middle of each shaft so no steps show in it.
float through_leaves(vec2 spot, float last, float width) {
    float along = clamp((spot.y / Clearing.x - from.y) / (abs(goes.y) < 0.001 ? 0.001 : goes.y), 0.0, last);
    vec4 at = from + goes * along;
    float aside = length(at.xy * vec2(1.0, Clearing.x) - spot);
    float up = smoothstep(5.0, 41.0, at.w) * (1.0 - smoothstep(42.0, 100.0, at.w));
    return up * (1.0 - smoothstep(0.0, width, aside)) * smoothstep(0.0, 10.0, Pane.y + 2.5 - abs(at.x));
}
void main() {
#ifdef AROUND
    // An eye that goes around the player can stand in it. So it lies on the sides by which the ray leaves it: nothing veils him in there, and nothing starts when
    // the eye goes in. From the eye to there the ray is in the light from `first` to `last`, in parts of the way to here. Where that is a wall it ends here.
    vec4 eye = from - goes;
    vec2 rim = vec2(furthest() + 2.5, Pane.z), wide = rim * (1.0 + SunFall.z * eye.z), grows = rim * (SunFall.z * goes.z);
    // How fast the ray gets out of each of its four sides, and of the glass and the floor. Below 0 it comes in there.
    vec4 aside = vec4(goes.xy, -goes.xy) - grows.xyxy, out_aside = step(vec4(0.0), aside);
    vec2 along = -goes.zw, out_along = step(vec2(0.0), along);
    vec4 sides = vec4(wide - eye.xy, wide + eye.xy) / (aside + (out_aside * 2.0 - 1.0) * 0.0001), into = sides * (1.0 - out_aside), out_of = mix(vec4(100.0), sides, out_aside);
    vec2 ends = eye.zw / (along + (out_along * 2.0 - 1.0) * 0.0001), into_ends = ends * (1.0 - out_along), out_of_ends = mix(vec2(100.0), ends, out_along);
    float first = max(max(max(into.x, into.y), max(into.z, into.w)), max(max(into_ends.x, into_ends.y), 0.0));
    float last = min(min(min(out_of.x, out_of.y), min(out_of.z, out_of.w)), min(min(out_of_ends.x, out_of_ends.y), 1.0));
    if (last <= first) discard;
    float far = length(way), much = 0.0;
    // Where the ray goes through more than one sheet between two places, they run together.
    float drawn = Pane.x > 10.5 ? 0.6 * abs(goes.x) * (last - first) / float(PLACES) : 0.0;
    for (int i = 0; i < PLACES; i++) {
        float on = mix(first, last, (float(i) + 0.5) / float(PLACES));
        vec4 at = eye + goes * on;
        float grown = 1.0 + SunFall.z * at.z;
        // Close to the eye it would be all that one sees.
        much += passes(at.xy / grown, (Cut.w + drawn + Falling.z * at.z) / grown) * (1.0 - Falling.w * at.z) * smoothstep(0.0, 6.0, at.z) * (0.25 + 0.75 * smoothstep(0.0, 30.0, at.w)) * smoothstep(30.0, 130.0, on * far);
    }
    vec4 at = eye + goes * mix(first, last, 0.5);
    float turn = Falling.x * 6.2832, dust = 0.80 + 0.20 * sin(at.x * 0.21 + at.y * 0.047 + 37.0 * turn + 1.7 * sin(at.y * 0.031 - 23.0 * turn)) * sin(at.z * 0.043 - 29.0 * turn + at.x * 0.09);
    gl_FragColor = vec4(Tint * (much / float(PLACES) * min((last - first) * far / 60.0, 1.5) * dust), 1.0);
#else
    // It ends at a side, at the glass or at the floor. It stands right on the side that it came in through, and never gets back to that.
    vec2 all = vec2(furthest() + 2.5, Pane.z), wide = all * (1.0 + SunFall.z * from.z), grows = all * (SunFall.z * goes.z);
    vec2 sides = min((wide - from.xy + 0.02) / max(goes.xy - grows, 0.0002), (wide + from.xy + 0.02) / max(-goes.xy - grows, 0.0002));
    float last = clamp(min(min(sides.x, sides.y), min(from.z / max(-goes.z, 0.00001), from.w / max(-goes.w, 0.00001))), 0.0, 1.0), much = 0.0;
    if (abs(Pane.x - 15.0) < 0.5) {
        float rays = through_leaves(Rays.xy, last, 16.0) + 0.74 * through_leaves(Rays.zw, last, 13.0);
        gl_FragColor = vec4(Tint * (rays * min(last * way / 14.0, 1.0)), 1.0);
        return;
    }
    // Where the ray goes through more than one sheet between two places, they run together.
    float drawn = Pane.x > 10.5 ? 0.6 * abs(goes.x) * last / float(PLACES) : 0.0;
    for (int i = 0; i < PLACES; i++) {
        vec4 at = from + goes * (last * (float(i) + 0.5) / float(PLACES));
        // Close over the floor it would only make the patch pale.
        float grown = 1.0 + SunFall.z * at.z;
        // The dust stirred up by the wind hangs low over the sand. Keep a little clear air just above the crests.
        float dust = mix(AtFloor, 1.0, smoothstep(0.0, Pane.x == 14.0 ? 20.0 : 30.0, at.w));
        much += passes(at.xy / grown, (Cut.w + drawn + Falling.z * at.z) / grown) * (1.0 - Falling.w * at.z) * smoothstep(0.0, 6.0, at.z) * dust;
    }
    vec4 at = from + goes * (last * 0.5);
    float turn = Falling.x * 6.2832, dust = 0.80 + 0.20 * sin(at.x * 0.21 + at.y * 0.047 + 37.0 * turn + 1.7 * sin(at.y * 0.031 - 23.0 * turn)) * sin(at.z * 0.043 - 29.0 * turn + at.x * 0.09);
    // Over the pool the cleft is seen through the moving surface. Let the light on the bed show through the dust.
    if (Pane.x == CLEFT_STYLE) {
        vec2 floor_at = EyeAt.xy + ray * (EyeAt.z / max(EyeAt.z - from.w, 1.0));
        vec4 shore = texture2D(Water, OnWater.xy + floor_at * OnWater.zw);
        much *= 1.0 - 0.68 * smoothstep(0.35, 0.65, shore.g);
    }
    gl_FragColor = vec4(Tint * (much / float(PLACES) * min(last * way / 60.0, 1.5) * dust), 1.0);
#endif
}
)";

}  // namespace beyond
