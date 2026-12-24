// The shader of what lies around the rooms (distant_places.h). It has no pictures, only colours at corners.
#pragma once

namespace beyond {

// What is behind everything: a soft glow, or between walls the air of the area, which is lighter the further away it is.
constexpr const char* kBehind = R"(
uniform vec3 Back;
uniform vec4 Far;       // the air there, and how much of it there is
vec3 behind(vec2 at) {  // at a place of the picture
    vec2 away = (at - vec2(0.5, 0.46)) * vec2(1.0, 0.95);
    float aside = at.x * 2.0 - 1.0, air = 1.0 - smoothstep(-0.05, 0.62, at.y + 0.10 * aside * aside);
    vec3 glow = Back * (0.8 - 0.68 * smoothstep(0.20, 0.64, length(away)));
    return mix(glow, mix(Back * (0.75 - 0.35 * at.y), Far.rgb, air * (0.30 + 0.70 * air)), Far.a);
}
)";

// The coordinates are the way that a face looks to the east and to the south, and alpha says what it is (DistantCorner). Alpha of the picture says the
// lens that all this is as far away as something can be.
constexpr const char* kDistantVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec3 EyeAt;
uniform vec3 Above, Aside;  // the light there: from the whole sky, and from the upper left
uniform vec2 Moves;         // the time, and how far clouds go
uniform vec3 Seen;          // 1 / how deep one sees, how much of all this is there, and 1 for light that is added
varying vec4 colour;
void main() {
    float kind = in_Colour.a, glows = Seen.z;
    vec3 at = in_Position, looks = vec3(in_TextureCoord, sqrt(max(1.0 - dot(in_TextureCoord, in_TextureCoord), 0.0)));
    at.x += glows * Moves.y * sin(Moves.x * 0.0021 + at.z * 0.05);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    // A back that nobody sees has no size.
    if (kind > 0.9 && dot(looks, EyeAt - at) < 0.0) gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
    float near = exp(at.z * Seen.x);
    vec3 shines = in_Colour.rgb * (0.35 + 0.65 * near) * Seen.y;
    if (glows > 0.5) {
        // Fire, water and clouds are never quite still.
        colour = vec4(shines * (1.0 + 0.14 * sin(Moves.x * 0.031 + in_Position.x * 0.05 + in_Position.z * 0.09)), 0.0);
        return;
    }
    vec3 air = behind(gl_Position.xy / gl_Position.w * 0.5 + 0.5);
    vec3 lit = in_Colour.rgb * (Above * (0.45 + 0.55 * looks.z) + Aside * max(dot(looks, vec3(-0.55, 0.22, 0.806)), 0.0));
    colour = vec4(kind < 0.4 ? air * (1.0 - Seen.y) + shines : mix(air, lit, near * Seen.y), 0.0);
}
)";
constexpr const char* kDistantFragment = "varying vec4 colour;\nvoid main() { gl_FragColor = colour; }\n";

// Over the rooms alpha is the row of the picture again, as kBack has written it.
constexpr const char* kRoomsVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;    // where a door is. Its opening is given from there
varying vec2 row;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position + Stands, 1.0);
    row = vec2(gl_Position.y * 0.5 + gl_Position.w * 0.5, gl_Position.w);
}
)";
constexpr const char* kRoomsFragment = "varying vec2 row;\nvoid main() { gl_FragColor = vec4(0.0, 0.0, 0.0, row.x / row.y); }\n";

}  // namespace beyond
