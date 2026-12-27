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

// Soft patches (Patch in distant_places.h). The coordinates are the way from the middle of one, and alpha says what it is. What it has painted is as
// far away as something can be, and alpha of the picture tells the lens so.
constexpr const char* kDistantVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec3 Moves;   // the time, how far clouds go, and how bright lightning makes all this
uniform vec2 Seen;    // 1 / how deep one sees, and how much of all this is there
varying vec4 colour;  // and how much it hides of what is behind it
varying vec4 place;   // the way from its middle, and half its size
varying vec3 edge;    // how round its corners are, how wide its edge is, and how much narrower it is at its top
void main() {
    float kind = floor(in_Colour.a * 6.375 + 0.5);
    vec3 at = in_Position;
    place = vec4(in_TextureCoord, abs(in_TextureCoord));
    float least = min(place.z, place.w), thin = min(3.2 - 0.024 * at.z, least);
    if (kind < 0.5) edge = vec3(0.45 * least, thin, 0.0);
    else if (kind < 1.5) edge = vec3(least, 0.80 * least, 0.0);
    else if (kind < 2.5) edge = vec3(0.30 * least, thin, 0.94);
    else if (kind < 4.5) edge = vec3(0.0, place.z * (kind < 3.5 ? 0.70 : 1.0), 0.0);
    else edge = vec3(least, kind < 5.5 ? 0.50 * least : least, 0.0);
    if (kind > 2.5 && kind < 4.5) place.w += 500.0;  // a band has no ends
    if (kind > 5.5) at.x += Moves.y * sin(Moves.x * 0.0021 + at.z * 0.05);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    float near = exp(at.z * Seen.x);
    if (kind > 3.5) {
        // Fire, water and clouds are never quite still. A lamp and all light around it have one middle.
        float lives = kind > 4.5 && Moves.y <= 0.0 ? far_fire((in_Position.x - in_TextureCoord.x) * 0.37, Moves.x)
                                                   : 1.0 + 0.14 * sin(Moves.x * 0.031 + in_Position.x * 0.05 + in_Position.z * 0.09);
        colour = vec4(in_Colour.rgb * ((0.35 + 0.65 * near) * Seen.y * lives), 0.0);
    } else {
        colour = vec4(mix(behind(gl_Position.xy / gl_Position.w * 0.5 + 0.5), in_Colour.rgb * Moves.z, near * Seen.y), 1.0);
    }
}
)";
constexpr const char* kDistantFragment = R"(
varying vec4 colour;
varying vec4 place;
varying vec3 edge;
void main() {
    vec2 beyond = abs(place.xy) - vec2(place.z * (1.0 - edge.z * (0.5 + 0.5 * place.y / place.w)), place.w) + edge.x;
    float far = length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0) - edge.x;
    gl_FragColor = colour * (1.0 - smoothstep(-edge.y, 0.0, far));
}
)";

// Over the rooms alpha is the row of the picture again, as kBack has written it.
constexpr const char* kRoomsVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;    // where a door is. Its opening is given from there
varying vec3 row;       // and how much light is there
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position + Stands, 1.0);
    row = vec3(gl_Position.y * 0.5 + gl_Position.w * 0.5, gl_Position.w, in_Colour.a);
}
)";
constexpr const char* kRoomsFragment = R"(
varying vec3 row;
uniform vec3 Mark;      // so much of it, and something instead. Nothing where less light is
void main() {
    if (row.z < Mark.z) discard;
    gl_FragColor = vec4(0.0, 0.0, 0.0, Mark.x * row.x / row.y + Mark.y);
}
)";

}  // namespace beyond
