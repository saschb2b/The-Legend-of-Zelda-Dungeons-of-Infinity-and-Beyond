// The shaders of what light does between walls: which lamps a place of the floor sees (lamp_shade.h), and what the floors throw back
// (thrown_light.h). How it falls in through windows is in window_shaders.h.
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

// What of the light from windows arrives on a floor. A canvas that is so coarse needs none of its pattern.
constexpr const char* kFromWindows = R"(
#ifdef FULL
vec3 from_windows(vec3 at, vec4 dark) { return sun_at(at, 2.5) * (1.0 - 0.92 * dark.a); }
#else
vec3 from_windows(vec3 at, vec4 dark) { return sun_of(dark); }
#endif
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
    vec3 light = Ambient * 0.35 + Key * (KeyFrom.z * (1.0 - SunFall.w * dark.a) * moonlight(place)) + from_windows(vec3(place, Floor.x), dark);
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
uniform vec4 Between;       // 0 without walls, or how much more light from everywhere they have than floors, how much gets into a corner, how much is
                            // thrown back, and how much a lamp's shadow takes of that from above
void see_walls(vec2 on, float high) {
    if (Between.x <= 0.0) return;
    kept_first = kept_on(on, 0.0);
    kept_second = kept_on(on, 1.0);
    thrown = thrown_on(on);
    // Close to the floor there is more of what comes back from it, and further up more of all other light.
    thrown.rgb *= Between.z * exp2(high * -0.06);
    thrown.a = mix(mix(Between.y, 1.0, min(high * 0.012, 0.4)), 1.0, smoothstep(0.30, 0.92, thrown.a));
    raised = mix(1.0, Between.x, min(high * 0.1, 1.0));
}
)";

// The same for the corners of what stands between walls, in the lighter qualities. A system may have no textures for them: there walls let all
// light through. Of what lies in the corners of a room only the mean is known.
constexpr const char* kKeptAtCorners = R"(
uniform vec4 Between;       // as above
#ifdef CORNERS_READ
uniform sampler2D Kept;
uniform vec4 OnKept;
float see_walls(vec2 at, float high) {
    if (Between.x <= 0.0) return 1.0;
    kept_first = texture2DLod(Kept, OnKept.xy + at * OnKept.zw, 0.0);
    kept_second = texture2DLod(Kept, OnKept.xy + vec2(0.5, 0.0) + at * OnKept.zw, 0.0);
    raised = mix(1.0, Between.x, min(high * 0.1, 1.0));
    return mix(mix(Between.y, 1.0, min(high * 0.012, 0.4)), 1.0, 0.35);
}
#else
float see_walls(vec2 at, float high) {
    if (Between.x > 0.0) raised = mix(1.0, Between.x, min(high * 0.1, 1.0));
    return 1.0;
}
#endif
)";

}  // namespace beyond
