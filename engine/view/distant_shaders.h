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

// Around a closed room, for an eye that goes around the player (Scene::draw_back): a dark with a little light in its air far away, at the height of the eye.
// Whatever ends in it takes it from here, so that no border shows. The walls that are nearer than the player end lower the higher the eye climbs, or their
// dark upper halves would hide the room from it.
constexpr const char* kDarkOverWalls = R"(
uniform vec4 Vault;       // its colour, and the height from which on the walls of a closed room are lost in it. 0: it has none
uniform vec4 Sinks;       // what of a place says whether it is near (0) or further away than he is (1), and the height at which the near walls end
float ends_at(vec2 place) { return mix(Sinks.w, Vault.a, clamp(dot(place, Sinks.xy) + Sinks.z, 0.0, 1.0)); }
float lost_at(vec3 place) { return Vault.a > 0.0 ? smoothstep(35.0, ends_at(place.xy), place.z) : 0.0; }
)";
constexpr const char* kDarkAround = R"(
uniform vec4 InTheDark;   // that light, and its row in the picture
vec3 dark_at(vec2 at) {   // at a place of the picture
    float off = (at.y - InTheDark.a) * (at.y > InTheDark.a ? 3.2 : 4.0), own = fract(52.9829189 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715))));
    return Vault.rgb + InTheDark.rgb * exp(-off * off) + (own - 0.5) / 255.0;
}
)";
constexpr const char* kDarkFragment = R"(
varying vec2 place;
void main() { gl_FragColor = vec4(dark_at(place), 1.0); }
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
#ifdef SMALL
    float taper = edge.z * place.z * 0.5;
    edge.z = taper / max(place.w, 0.001);
    place.z = place.z - taper - edge.x;
    place.w -= edge.x;
#endif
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
#ifdef SMALL
    vec2 beyond = abs(place.xy) - vec2(place.z - edge.z * place.y, place.w);
    float far = length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0) - edge.x;
    gl_FragColor = colour * clamp(-far / edge.y, 0.0, 1.0);
#else
    vec2 beyond = abs(place.xy) - vec2(place.z * (1.0 - edge.z * (0.5 + 0.5 * place.y / place.w)), place.w) + edge.x;
    float far = length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0) - edge.x;
    gl_FragColor = colour * (1.0 - smoothstep(-edge.y, 0.0, far));
#endif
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
