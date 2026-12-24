// The shaders of what light does between walls: which lamps a place of the floor sees (lamp_shade.h), how it falls in through windows
// (windows.h), and what the floors throw back (thrown_light.h).
#pragma once

namespace beyond {

// Goes from a place on the floor to a lamp, and asks at every step how far the next wall is. That is how far the next step may go, and from it
// one knows how much of the flame can be seen past the wall. Black: all of it.
constexpr const char* kLampShadeFragment = R"(
varying vec2 place;             // on the map of the walls (wall_map.h), from 0 to 1
uniform sampler2D gm_BaseTexture;
uniform vec4 Lamp;              // its place on the map in pixels of the room, whether it hangs below this floor, and half its width
uniform vec3 Size;              // of the map in the same pixels, and how much of the way to the lamp lies below the upper floor
#ifdef FULL
#define STEPS 22
#else
#define STEPS 12
#endif
float free_at(vec2 at, float part) {
    vec2 far = texture2D(gm_BaseTexture, at / Size.xy).rg;
    return ((part < Size.z ? min(far.r, far.g) : far.r) - 0.502) * 64.0;
}
void main() {
    vec2 at = place * Size.xy;
    // The foot of a wall sees what the floor before it does.
    float here = free_at(at, 0.0);
    if (here < 3.0) {
        vec2 out_there = vec2(free_at(at + vec2(4.0, 0.0), 0.0) - free_at(at - vec2(4.0, 0.0), 0.0), free_at(at + vec2(0.0, 4.0), 0.0) - free_at(at - vec2(0.0, 4.0), 0.0));
        at += out_there / max(length(out_there), 0.01) * (3.0 - max(here, -14.0));
    }
    vec2 way = Lamp.xy - at;
    float far = max(length(way), 1.0), gone = 2.0, seen = 1.0, last = far - 9.0;
    way /= far;
    for (int i = 0; i < STEPS; i++) {
        if (gone > last || seen <= 0.0) break;
        float next = free_at(at + way * gone, gone / far);
        seen = min(seen, 0.5 + 0.5 * next * far / (gone * Lamp.w));
        gone += clamp(abs(next) * 0.8, 2.5, 24.0);
    }
    gl_FragColor = vec4(max(1.0 - clamp(seen, 0.0, 1.0), Lamp.z));
}
)";

// What of the light on a floor comes back from it, in its colour, and whether there is a floor and no wall.
constexpr const char* kThrownFragment = R"(
varying vec2 place;             // in the room
uniform sampler2D gm_BaseTexture;
uniform sampler2D Shade;        // the canvas of the shadows,
uniform sampler2D Kept;         // that of the walls before the lamps,
uniform sampler2D Walls;        // and the map of the walls
uniform vec4 Flat, Canvas;
uniform vec4 OnFloor, OnKept, OnMap;  // where a place in the room is on each of them. The first two numbers of the last one are taken away before
uniform vec3 Floor;             // its height, whether it is the lower one, and how far the pictures of the last four lamps lie from the first
vec3 flat_at(vec2 aside) {
    vec2 at = clamp(place + aside - Flat.xy, vec2(0.5), vec2(351.5, 303.5)) + Flat.zw;
    vec4 pixel = texture2D(gm_BaseTexture, at * Canvas.xy);
    return pixel.rgb * pixel.a;
}
void main() {
    vec4 far = texture2D(Walls, (place - OnMap.xy) * OnMap.zw), dark = texture2D(Shade, OnFloor.xy + place * OnFloor.zw);
    float free = OnMap.z > 0.0 ? smoothstep(0.40, 0.60, Floor.y > 0.5 ? min(far.r, far.g) : far.r) : 1.0;
    vec3 colour = (flat_at(vec2(-1.0, -1.0)) + flat_at(vec2(1.0, -1.0)) + flat_at(vec2(-1.0, 1.0)) + flat_at(vec2(1.0, 1.0))) * 0.25;
    vec4 first = 1.0 - texture2D(Kept, OnKept.xy + place * OnKept.zw), second = 1.0 - texture2D(Kept, OnKept.xy + vec2(Floor.z, 0.0) + place * OnKept.zw);
    vec3 light = Ambient * 0.35 + Key * (KeyFrom.z * (1.0 - 0.94 * dark.a));
    for (int i = 0; i < 8; i++) {
        vec3 way = LampAt[i].xyz - vec3(place, Floor.x);
        float away = max(length(way), 1.0), near = away * LampAt[i].w, part = max(1.0 - near * near, 0.0) * LampColour[i].a;
        float seen = i == 0 ? first.r : i == 1 ? first.g : i == 2 ? first.b : i == 3 ? first.a : i == 4 ? second.r : i == 5 ? second.g : i == 6 ? second.b : second.a;
        light += LampColour[i].rgb * (part * part * seen * (0.2 + 0.8 * max(way.z / away, 0.0)));
    }
    gl_FragColor = vec4(toned(colour, vec3(1.0)) * light * (0.5 * free), free * (1.0 - 0.5 * dark.r));
}
)";

// A leaf or a twig in the shadow of a tree (boughs.h), drawn with kTouchVertex. Its edge is as soft as a pixel of the canvas, so that it can sway.
constexpr const char* kBoughFragment = R"(
varying vec4 touch;             // along it and across it, from -1 to 1
uniform float Much;
void main() {
    gl_FragColor = vec4(0.0, 0.0, 0.0, Much * smoothstep(0.0, 0.60, 1.0 - touch.x * touch.x - abs(touch.y)));
}
)";

// One patch of the light that falls into a room (openings.h): alpha is how much of it arrives there.
constexpr const char* kOpeningVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 patch_at;          // across it from -1 to 1, and from the end where the light comes from on from 0 to 1. Its place in the room
varying vec2 how;               // which kind it is, and how bright
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    patch_at = vec4(in_TextureCoord, in_Position);
    how = vec2(floor(in_Colour.r * 255.0 + 0.5), in_Colour.a);
}
)";
constexpr const char* kOpeningFragment = R"(
varying vec4 patch_at;
varying vec2 how;
uniform sampler2D Noise;
float inner(float from, float to, float at) { return 1.0 - smoothstep(from, to, at); }
// What is left of the light beside a bar in its middle.
float bar(float away, float wide, float soft) { return mix(0.22, 1.0, smoothstep(wide, wide + soft, abs(away))); }
void main() {
    float side = patch_at.x, along = patch_at.y, much, away = abs(side);
    // The further it falls the softer are its edges.
    float soft = mix(0.06, 0.26, clamp(along, 0.0, 1.0)), begins = smoothstep(0.0, 0.04, along), fades = 1.0 - 0.45 * along;
    if (how.x < 0.5) {
        much = max(1.0 - along * along - side * side, 0.0);
        much = much * much * (3.0 - 2.0 * much);
    } else if (how.x < 1.5) {
        float arch = length(vec2(side, max(along - 0.80, 0.0) * 5.0));
        much = inner(1.0 - soft, 1.0, arch) * bar(side, 0.05, soft * 0.5) * bar(along - 0.36, 0.010, soft * 0.09) * bar(along - 0.70, 0.010, soft * 0.09) * begins * fades;
    } else if (how.x < 2.5) {
        much = inner(1.0 - soft, 1.0, away) * bar(fract(side * 1.5 + 0.5) - 0.5, 0.09, soft * 0.8) * inner(0.90, 1.0, along) * begins * fades;
    } else if (how.x < 3.5) {
        float far = length(vec2(side, along * 2.0 - 1.0));
        much = inner(0.88, 1.0, far) * bar(fract(side * 2.0) - 0.5, 0.10, 0.12) * bar(fract(along * 4.0) - 0.5, 0.10, 0.12);
    } else if (how.x < 4.5) {
        float far = length(vec2(side, along * 2.0 - 1.0)), leaves = texture2D(Noise, patch_at.zw / 190.0).r * 0.6 + texture2D(Noise, patch_at.zw / 74.0).g * 0.4;
        // Roots hang down through the hole.
        float root = abs(texture2D(Noise, patch_at.zw / vec2(170.0, 310.0) + 0.21).r - 0.5);
        much = smoothstep(0.02, 0.16, leaves - 0.36 - 0.30 * far * far) * inner(0.7, 1.0, far) * mix(0.25, 1.0, smoothstep(0.004, 0.022, root));
    } else if (how.x < 5.5) {
        // A rose above two lights
        vec2 rose = vec2(side, (along - 0.80) * 4.6);
        float far = length(rose), turn = atan(rose.y, rose.x);
        float round = inner(0.92, 1.0, far) * bar(far - 0.42, 0.03, 0.12) * mix(bar(sin(turn * 4.0), 0.10, 0.25), 1.0, inner(0.36, 0.42, far));
        float below = inner(0.88, 1.0, away) * bar(side, 0.08, 0.14) * inner(0.52, 0.57, along) * bar(along - 0.28, 0.008, 0.03);
        much = max(round, below) * begins * fades;
    } else if (how.x < 6.5) {
        float wide = sqrt(max(1.0 - max(along - 0.55, 0.0) * max(along - 0.55, 0.0) * 4.94, 0.0));
        much = inner(wide - soft, wide, away) * bar(side, 0.06, soft * 0.5) * bar(along - 0.40, 0.008, soft * 0.08) * begins * fades;
    } else {
        much = inner(1.0 - soft, 1.0, away) * bar(side, 0.06, soft * 0.5) * bar(along - 0.48, 0.03, soft * 0.2) * begins * inner(0.92, 1.0, along) * fades;
    }
    gl_FragColor = vec4(0.0, 0.0, 0.0, clamp(much * how.y, 0.0, 1.0));
}
)";

// How a shader reads all of it. In the best qualities it lies on the canvas of the shadows, below them, and `on` is a place on that. In the others
// each has its own.
constexpr const char* kBetweenWalls = R"(
#ifdef FULL
vec4 kept_on(vec2 on, float second) { return texture2D(Shadow, vec2((on.x + second) * 0.5, 0.571429 + on.y * 0.5)); }
vec4 thrown_on(vec2 on) { return texture2D(Shadow, vec2(on.x * 0.25, 0.857143 + on.y * 0.25)); }
#else
uniform sampler2D Kept;
uniform sampler2D Thrown;
uniform vec4 OnKept, OnThrown;
vec4 kept_on(vec2 at, float second) { return texture2D(Kept, OnKept.xy + vec2(second * 0.5, 0.0) + at * OnKept.zw); }
vec4 thrown_on(vec2 at) { return texture2D(Thrown, OnThrown.xy + at * OnThrown.zw); }
#endif
uniform vec4 Between;       // 1 between walls, how much light gets into a corner, how much is thrown back, and how much a lamp's shadow takes of that from above
void see_walls(vec2 on, float high) {
    if (Between.x <= 0.0) return;
    kept_first = kept_on(on, 0.0);
    kept_second = kept_on(on, 1.0);
    thrown = thrown_on(on);
    // Close to the floor there is more of what comes back from it, and further up more of all other light.
    thrown.rgb *= Between.z * exp2(high * -0.06);
    thrown.a = mix(mix(Between.y, 1.0, min(high * 0.012, 0.4)), 1.0, smoothstep(0.30, 0.92, thrown.a));
}
)";

}  // namespace beyond
