// The shaders of the forest around the title's two rooms (grove.h): of the pictures of its trees, of the nets that show them, and of the
// ground on which they stand.
#pragma once

namespace beyond {

// --- The pictures ----------------------------------------------------------------------------------------------------

// Each leaf of a tree, as plant_shaders.h has it. It has no colour here, only its own share of light.
constexpr const char* kGrovePageVertex = R"(
varying vec4 on;
varying vec4 tint;       // how light it is, and at last half the width of a leaf in pixels of the game
varying vec4 facing;
varying vec2 there;      // its place in the picture, from the foot of the tree
void main() {
    vec4 at = vec4(place(), 1.0);
    gl_Position = gm_Matrices[4] * at;
    there = (gm_Matrices[2] * at).xy;
    on = vec4(across, along, shape + form * 0.09, own);
    float bright = 0.45;
    if (shape < 0.5) {
        on.xy *= vec2(1.25, 1.06);
        bright = mix(mix(0.62, 1.0, clamp(own * 0.92 + 0.20 * light, 0.0, 1.0)), 1.55, along * (0.16 + 0.36 * own));
    } else if (shape > 1.5) {
        on.y = along * 2.0 - 1.0;
    } else {
        on = vec4(bark.xy, shape + wooden.x * 0.1 + bark_sort() * 0.01, wooden.w);  // as in kPlantVertex
        if (wooden.x > 1.5 && wooden.x < 2.5) gl_Position = vec4(2.0, 2.0, 2.0, 1.0);  // The ground has its own shade there.
    }
    tint = vec4(vec3(bright), shape < 0.5 ? 3.3 : shape < 1.5 ? 16.0 : 26.4);
    facing = vec4(normal, light);
}
)";
// Red is light from everywhere, green that of the game's moon, and blue light from behind the castle: on the upper edges, and through leaves
// that are seen from the side.
constexpr const char* kGrovePageFragment = R"(
varying vec2 there;
uniform vec4 Others[4];  // the other crowns of this tree: the middle, 1 / the size, and how much light it takes away
uniform vec3 Moon, Behind, Eye;
uniform sampler2D Bark;  // bark_picture.h
void main() {
    float cover = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    vec3 normal = normalize(facing.xyz);
    if (on.z > 0.95 && on.z < 1.45) {
        vec4 seen = texture2D(Bark, on.xy * vec2(0.03125, 0.015625));
        shade = (0.42 + 0.72 * smoothstep(0.08, 0.70, seen.z)) * (0.60 + 0.80 * seen.w);
        cover = smoothstep(0.0, 0.30, dot(normal, Eye)) * smoothstep(0.0, 0.5, on.w);
    }
    float open = facing.w * shade;
    for (int i = 0; i < 4; i++) open *= 1.0 - Others[i].w * (1.0 - smoothstep(0.55, 1.25, length((there - Others[i].xy) * Others[i].z)));
    // Nearly black between the crowns, but not quite: a small screen in a bright room shows nothing of that.
    open = mix(open, 1.0, 0.08);
    float edge = 1.0 - max(dot(normal, Eye), 0.0), much = mix(open, 1.0, 0.20);
    vec3 light = vec3(open * (0.45 + 0.55 * normal.z), max(dot(normal, Moon) + 0.10, 0.0) * much, (max(dot(normal, Behind), 0.0) + 0.30 * edge * edge) * much);
    gl_FragColor = vec4(light * (0.62 * tint.r * mix(shade, 1.0, 0.12)), 1.0) * cover;
}
)";

// --- The trees -------------------------------------------------------------------------------------------------------

// What the trees and their ground have in common: the light of this moment, times the leaves' own colour, and the air before them.
constexpr const char* kGroveLight = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec3 Around, Main, Behind;  // light from everywhere, from the game's moon, and from behind the castle
uniform vec3 Haze;                  // the light of the mist
uniform vec3 Far;                   // where the air before it begins, 1 / so many rows, and whether it is there. Otherwise the lens adds it
varying vec4 air;                   // the light of the air before a place, and what is left of the place itself
void set_air(float mist, float row) {
    float left = (1.0 - mist) * (1.0 - Far.z * (1.0 - 0.945 * exp(min(row - Far.x, 0.0) * Far.y)));
    air = vec4(Haze * (0.8 - 0.8 * left), left);
}
)";
constexpr const char* kGroveVertex = R"(
uniform vec2 Wind;
uniform vec4 LampAt[8];             // the place, and 1 / its reach
uniform vec4 LampColour[8];
uniform float OfRooms;              // how much of the trees in the rooms one sees
uniform vec3 EyeAt;
varying vec2 on;
varying vec3 around, main_light, behind;
void main() {
    // How far up in the tree it is, how much mist lies there, how light the tree is, and its own number
    float up = in_Colour.r, tone = in_Colour.b * 2.0 - 1.0, own = fract(in_Colour.a * 1.992), there = in_Colour.a > 0.5 ? OfRooms : 1.0;
    if (there <= 0.0) {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }
    vec3 at = in_Position;
    // All of it leans away from the wind, the most in a gust, and comes back.
    float blow = gust(at.xy, Wind.x - own * 40.0) * Wind.y, rests = 0.75 + 0.45 * sin(Wind.x * 0.0383 + own * 40.0) + 0.25 * sin(Wind.x * 0.1024 + own * 90.0);
    at.xy += kDownwind * (up * up * (Wind.y * rests + 3.4 * blow));
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = in_TextureCoord;
    // Light at its top and dark at its foot, so that it stands before the next one.
    float ramp = mix(0.32, 1.60, smoothstep(0.42, 1.0, up)), moon = moonlight(in_Position.xy), bark = 1.0 - smoothstep(0.16, 0.40, up);
    ramp = max(ramp, bark);
    vec3 leaves = mix(vec3(0.060, 0.215, 0.165), vec3(0.105, 0.255, 0.120), 0.5 + 0.5 * tone) * (1.0 + 0.55 * tone);
    leaves = mix(leaves, vec3(0.80, 0.49, 0.28), bark);  // brown wood in a blue night
    // Only those of the hero and beside the way through the wall are close to trees.
    vec3 lamps = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        float near = length(LampAt[i].xyz - at) * LampAt[i].w, part = max(1.0 - near * near, 0.0);
        lamps += LampColour[i].rgb * (part * part);
    }
    around = (Around * ramp + lamps * 0.6) * leaves * 2.6;
    main_light = Main * leaves * (ramp * moon * 2.6 * (1.0 + 0.30 * blow)) * vec3(1.12, 1.0, 0.92);
    behind = Behind * mix(leaves, vec3(0.20, 0.26, 0.27), 0.16) * (mix(ramp, 1.0, 0.25) * moon * (2.6 - 1.6 * bark));
    // There is hardly any air before a tree while the camera flies past it.
    set_air(in_Colour.g * mix(0.3, 1.0, smoothstep(100.0, 600.0, length(EyeAt - at))), in_Position.y);
    float left = 0.8 * air.a * there;
    around *= left;
    main_light *= left;
    behind *= left;
    air = vec4(air.rgb * there, there);
}
)";
constexpr const char* kGroveFragment = R"(
varying vec4 air;
varying vec2 on;
varying vec3 around, main_light, behind;
uniform sampler2D gm_BaseTexture;
void main() {
    vec4 seen = texture2D(gm_BaseTexture, on);
    gl_FragColor = vec4(seen.r * around + seen.g * main_light + seen.b * behind + seen.a * air.rgb, seen.a * air.a);
}
)";

// --- Their ground ----------------------------------------------------------------------------------------------------

constexpr const char* kGroveGroundVertex = R"(
uniform vec3 KeyFrom;
uniform vec4 Rows;       // TiltedCamera::Rows
varying vec2 on;
varying vec4 ground;     // its light, and how much of it is there
varying float row;       // that of the picture on which it would lie in the rooms
void main() {
    vec3 at = in_Position, normal = vec3(in_TextureCoord, 0.0);
    normal.z = sqrt(max(1.0 - dot(normal.xy, normal.xy), 0.0));
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = at.xy;
    // How much of the sky it sees between the crowns, how much mist lies there, how it grows, and whether it is there
    float open = in_Colour.r;
    vec3 light = Around * open + (Main + Behind) * (max(dot(normal, KeyFrom), 0.0) * mix(open, 1.0, 0.15) * moonlight(at.xy));
    vec3 grass = mix(vec3(0.090, 0.235, 0.150), vec3(0.150, 0.270, 0.125), in_Colour.b);
    set_air(in_Colour.g, at.y);
    ground = vec4(light * grass * (0.8 * air.a), in_Colour.a);
    row = clamp((at.y * Rows.x + Rows.y) / max(at.y * Rows.z + Rows.w, 1.0), 0.0, 1.0);
}
)";
constexpr const char* kGroveGroundFragment = R"(
varying vec4 air;
varying vec2 on;
varying vec4 ground;
varying float row;
uniform sampler2D Noise;
uniform float Whole;     // whether nothing is seen through it. Then alpha is its row, for the lens. Below 0 there is only the air
void main() {
    if (Whole < 0.0) {
        gl_FragColor = vec4(air.rgb, 1.0 - air.a);
        return;
    }
    vec4 broad = texture2D(Noise, on * vec2(0.0125, 0.0190));
    float tufts = smoothstep(0.30, 0.75, broad.g);
    gl_FragColor = vec4(ground.rgb * (0.58 + 0.60 * tufts + 0.35 * broad.r) + air.rgb, 1.0) * ground.a;
    gl_FragColor.a = mix(gl_FragColor.a, row, Whole);
}
)";

}  // namespace beyond
