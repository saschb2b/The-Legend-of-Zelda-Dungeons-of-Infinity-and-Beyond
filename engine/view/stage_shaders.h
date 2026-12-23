// The shaders of the staged moments: light that is only added, and what the lens does besides (lens_shaders.h).
#pragma once

namespace beyond {

// Light in the air or on the floor (stage.h, Glow).
constexpr const char* kGlowFragment = R"(
varying vec2 place;
uniform vec4 Kind;      // which of them, the time, how far a ring is empty
uniform vec3 Shine;
uniform vec2 Cast;      // for a carpet: how much of each of the two shadows is of its own light
uniform vec4 OnFloor;   // and where it lies on their canvas
uniform sampler2D Shadow;
float edge(float from, float to, float at) { return 1.0 - smoothstep(from, to, at); }
void main() {
    vec2 way = place * 2.0 - 1.0;
    float far = length(way), up = 1.0 - place.y, much;
    vec3 shine = Shine;
    if (Kind.x < 0.5) {
        much = max(1.0 - far * far, 0.0);
        much *= much;
    } else if (Kind.x < 1.5) {
        much = smoothstep(Kind.z, mix(Kind.z, 1.0, 0.7), far) * edge(mix(Kind.z, 1.0, 0.7), 1.0, far);
    } else if (Kind.x < 2.5) {
        // Its edges get softer the further it falls.
        float wide = mix(0.30, 0.74, place.y), soft = mix(0.09, 0.26, place.y);
        much = edge(wide - soft, wide + soft, abs(way.x)) * up * up * smoothstep(0.0, 0.05, place.y) * (1.0 + 0.7 * exp(place.y * -7.0));
        if (Cast.x + Cast.y > 0.0) much *= 1.0 - min(dot(texture2D(Shadow, OnFloor.xy + place * OnFloor.zw).gb, Cast) * 1.2, 1.0);
    } else if (Kind.x < 4.5) {
        bool falls = Kind.x < 3.5;
        float side = way.x / (falls ? 1.0 - 0.60 * up : 0.45 + 0.55 * up), round = max(1.0 - side * side, 0.0);
        float streaks = 0.78 + 0.22 * sin(side * 5.0 + Kind.y * 0.011) * sin(side * 13.0 - Kind.y * 0.007);
        much = round * round * streaks;
        much *= falls ? smoothstep(-0.02, 0.16, up + 0.04 * round) * edge(0.25, 1.0, up) : (1.0 - up) * (1.0 - up);
    } else if (Kind.x < 5.5) {
        float turn = atan(way.y, way.x), time = Kind.y * 0.006;
        float broad = 0.5 + 0.5 * sin(turn * 7.0 + time + 1.4 * sin(turn * 3.0 - time * 0.7));
        float thin = 0.5 + 0.5 * sin(turn * 13.0 - time * 1.3 + 2.0 * sin(turn * 5.0 + 1.0));
        much = (0.62 * broad * broad + 0.38 * thin * thin * thin) * max(1.0 - far, 0.0) * smoothstep(0.02, 0.22, far) + 0.55 * exp(far * far * -26.0);
    } else if (Kind.x < 6.5) {
        much = (exp(far * far * -60.0) + 0.26 * exp(far * far * -8.0)) * edge(0.75, 1.0, far);
    } else {
        // Slabs of stone that go in under the wall, smaller the further they are away. The fire is behind them, and the wall's edge above
        // them stays dark.
        float deep = up * (1.0 + 0.9 * up) * 2.7, across = way.x * (1.9 + 1.2 * up) + 0.5 * mod(floor(deep), 2.0);
        float seams = smoothstep(0.0, 0.16, fract(deep)) * smoothstep(0.0, 0.09, abs(fract(across) - 0.5));
        float open = mix(0.80, 1.0, smoothstep(0.30, 0.62, up)), lit = smoothstep(0.05, 0.80, up), aside = way.x / open;
        much = edge(0.45, 1.0, abs(aside)) * smoothstep(0.0, 0.12, up) * edge(0.74, 0.96, up) * (0.10 + 1.25 * lit * lit * (1.0 - 0.45 * aside * aside)) * (0.55 + 0.45 * seams);
        shine *= mix(vec3(0.90, 0.46, 0.24), vec3(1.0, 1.06, 1.25), lit);
    }
    gl_FragColor = vec4(shine * much, 1.0);
}
)";

// Around one place the picture stays as it is.
constexpr const char* kStaged = R"(
uniform vec4 Spot;      // that place in the picture, and 1 / how far its light reaches to the sides and up and down
uniform vec4 Outside;   // what the colours are multiplied with where it ends, and in which part of its reach it fades
uniform vec4 Beside;    // how blurred and how grey they are there, how much longer red stays, and how far everything is turned
uniform vec4 Veil;      // the light that swallows the picture from that place on, and how much of it
uniform vec3 VeilEdge;  // from where to where it ends, in the same measure, and how bright it is in the middle of all this
float away, spread;     // from the middle: 0 in the light and 1 where it ends
vec2 turned(vec2 at) {
    vec2 way = at - Spot.xy;
    spread = length(way * Spot.zw);
    away = smoothstep(1.0 - Outside.w, 1.0, spread);
    if (Beside.w == 0.0) return at;
    float far = length(way * vec2(1.143, 1.0)), by = Beside.w * far * (1.0 - far * 0.5), across = sin(by), along = cos(by);
    way.x *= 1.143;
    way = vec2(way.x * along - way.y * across, way.x * across + way.y * along) * (1.0 - 0.35 * abs(Beside.w) * far);
    way.x /= 1.143;
    return Spot.xy + way;
}
vec3 staged(vec3 colour) {
    colour = mix(colour, vec3(dot(colour, vec3(0.299, 0.587, 0.114))), Beside.y * away);
    vec3 gone = vec3(mix(away, away * away, Beside.z), away, mix(away, sqrt(away), Beside.z));
    colour *= mix(vec3(VeilEdge.z), Outside.rgb, gone);
    // What is bright anyway gets white first.
    float veil = Veil.a * (1.0 - smoothstep(VeilEdge.x, VeilEdge.y, spread));
    return min(colour * (1.0 + 1.4 * veil) + Veil.rgb * (veil * veil), 1.0);
}
)";

}  // namespace beyond
