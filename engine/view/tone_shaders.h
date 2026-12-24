// How shaders give things the colours of their area (tones.h).
#pragma once

namespace beyond {

// In the shader of corners. `number` is that of the matter, and a pixel wants this as it is.
constexpr const char* kFamily = R"(
uniform vec4 Families[MATTERS];  // of every matter: how much of the tone it takes on, how full it is after that, how light, and how far it keeps that in coloured light
varying vec4 family;
void find_family(float number) { family = Families[int(number + 0.5)]; }
)";

// A colour lies between white and two of the full ones, and goes to the place between what these become. That holds for one of any brightness,
// and for one that is multiplied with its alpha.
constexpr const char* kToned = R"(
uniform vec3 Tones[8];      // what becomes of red, green and blue, what comes to that where a colour has two of them (yellow, cyan, magenta) and where it has all (white). The last: how much darker what is pale gets, and how much of all this happens
vec3 toned(vec3 colour, vec3 family) {
    vec3 two = min(colour, colour.gbr);
    vec3 all = Tones[0] * colour.r + Tones[1] * colour.g + Tones[2] * colour.b + Tones[3] * two.r + Tones[4] * two.g + Tones[5] * two.b + Tones[6] * min(two.r, colour.b);
    float grey = dot(all, vec3(0.30, 0.59, 0.11));
    all = mix(vec3(grey), all, family.y) * (family.z * (1.0 - Tones[7].x * smoothstep(0.42, 0.95, grey)));
    return mix(colour, all, family.x * Tones[7].y);
}
// In the light of a flame blue and green stone turns grey first, and then warm. What is red stays red. In cool light some things keep what is
// theirs, as if it had no colour.
vec3 warmed(vec3 colour, vec4 family, vec3 light) {
    const vec3 kGrey = vec3(0.30, 0.59, 0.11);
    float warm = clamp((light.r - light.b) / max(light.r, 0.01) * 2.2 - 0.35, 0.0, 1.0);
    float most = max(colour.g, colour.b), cool = clamp((most - colour.r) / max(most, 0.01) * 1.6, 0.0, 1.0);
    colour = mix(colour, vec3(1.10, 1.00, 0.84) * dot(colour, kGrey), 0.18 * warm * cool * family.x * Tones[7].y);
    return colour * mix(vec3(1.0), dot(light, kGrey) / max(light, 0.02), family.w * (1.0 - warm) * Tones[7].y);
}
)";

}  // namespace beyond
