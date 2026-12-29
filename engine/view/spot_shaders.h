// The shader of the beams that turn over the arcade, of the light where they end on its carpet, and of the ribbons in the air of its ducts (arcade_spots.h).
#pragma once

namespace beyond {

constexpr const char* kSpotVertex = R"(
attribute vec3 in_Position;     // across it from -1 to 1, and along it from 0 to 1
uniform mat4 gm_Matrices[5];
uniform vec3 From, Along, Aside, EyeAt, Hall;
uniform vec2 Wide;              // half of that where it begins and where it ends
varying vec3 place;             // so far from its middle, half as wide as it is there, and how far along it
varying vec3 way;               // from the eye
varying vec3 there;             // in the haze, that stands in the hall and does not turn with a beam
void main() {
    float wide = mix(Wide.x, Wide.y, in_Position.y);
    vec3 at = From + Along * in_Position.y + Aside * (in_Position.x * wide);
    place = vec3(in_Position.x * wide, wide, in_Position.y);
    way = at - EyeAt;
    there = (at - Hall) * 0.052;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
}
)";

constexpr const char* kSpotFragment = R"(
varying vec3 place;
varying vec3 way;
varying vec3 there;
uniform vec3 Tint;
uniform vec2 Drifts, Ends;      // how far the haze has drifted, and from where to where along it a beam goes out. For ribbons: two waves that go along them, and how far they hang down
uniform float Lies;             // 1: on the floor, 2: three ribbons, tied where it begins
vec4 ribbons(float down, float far) {
    vec4 seen = vec4(0.0);
    for (int i = 0; i < 3; i++) {
        float one = float(i), ends = 0.74 + 0.26 * fract(one * 0.62 + 0.3);
        float at = (one - 1.0) * 3.0 + far * (far * Ends.x + 1.7 * sin(far * 6.5 - Drifts.x + one * 2.1) + 0.7 * sin(far * 11.0 - 2.0 * Drifts.y + one));
        float turned = cos(far * 5.0 - Drifts.x + one * 1.3), there = (1.0 - smoothstep(0.35 + 0.35 * abs(turned), 0.80 + 0.35 * abs(turned), abs(down - at))) * step(far, ends);
        vec3 dyed = i == 0 ? vec3(1.0, 0.47, 0.86) : i == 1 ? vec3(0.90, 0.90, 0.92) : vec3(0.44, 0.99, 0.94);
        seen = mix(seen, vec4(dyed * (0.72 + 0.28 * turned), 1.0), there);
    }
    return seen;
}
void main() {
    if (Lies > 1.5) {
        vec4 seen = ribbons(place.x, place.z);
        gl_FragColor = vec4(seen.rgb * Tint, seen.a);
        return;
    }
    float across = place.x / place.y, much;
    if (Lies > 0.5) {
        float down = place.z * 2.0 - 1.0;
        much = smoothstep(0.0, 0.75, 1.0 - across * across - down * down);
    } else {
        much = max(1.0 - across * across, 0.0);
        much *= much;
        // The same light in a wider and wider cone
        much *= (0.30 + 0.70 / (1.0 + 9.0 * place.z)) * (1.0 - smoothstep(Ends.x, Ends.y, place.z)) * smoothstep(0.0, 0.015, place.z);
        // Banks of haze, and nothing of it close to an eye
        float banks = sin(there.x + 1.6 * sin(there.y * 0.7 + Drifts.x)) + sin(there.y * 1.2 + there.z * 2.3 - Drifts.y + 1.2 * sin(there.x * 0.6));
        much *= (0.72 + 0.20 * banks) * smoothstep(60.0, 170.0, length(way));
    }
    gl_FragColor = vec4(Tint * much, 0.0);
}
)";

}  // namespace beyond
