// How shaders give things the colours of their area (tones.h).
#pragma once

namespace beyond {

// In the shader of corners. `number` is that of the matter, and a pixel wants this as it is.
constexpr const char* kFamily = R"(
uniform vec3 Families[27];  // of every matter: how much of the tone it takes on, how full it is after that, and how light
varying vec3 family;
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
)";

}  // namespace beyond
