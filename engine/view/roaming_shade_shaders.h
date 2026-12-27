// The shader of what keeps the light of lamps that go about (roaming_shade.h).
#pragma once

namespace beyond {

constexpr const char* kRoamingVertex = R"(
attribute vec2 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 at;                   // in the room
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    at = in_Position;
}
)";
// Up to which height the light of that lamp does not arrive (kKeptThere). From some points of its flame, side by side as seen from here, a ray goes out and meets what stands
// there at places that are the same for all that lies behind these. So the end of a shadow is a smooth line. RoamingShade::until does the same, only not as finely.
constexpr const char* kRoamingFragment = R"(
varying vec2 at;
uniform sampler2D gm_BaseTexture;  // how far up and down it goes, in 255ths of 127.5 pixels
uniform vec4 OnHeights;            // a place in the room times the last two plus the first two is its place there
uniform vec4 Lamp;                 // where it is, how high over that floor, and how far it reaches
uniform vec4 Whose;                // which one it is, times how much of it counts
uniform float Begins;              // so close to it nothing is in its way
#ifdef BEST
#define TAPS 5
#else
#define TAPS 3
#endif
void main() {
    vec2 way = at - Lamp.xy;
    // Under a high lamp only what stands close to a place keeps light from it, because nothing here is higher than 64.
    float close = min(64.0 / max(Lamp.z, 1.0), 1.0);
    float far = max(length(way), 1.0), apart = max(Lamp.w * close / 36.0, 2.0), covered = 0.0, until = 0.0;
    if (far >= Lamp.w || Lamp.z <= 0.0) {
        gl_FragColor = Whose * step(far, Lamp.w);  // Nothing of a lamp below that floor comes up to it.
        return;
    }
    for (int i = 0; i < TAPS; i++) {
        vec2 from = Lamp.xy + vec2(-way.y, way.x) * (4.0 / far * (float(i) * 2.0 / float(TAPS - 1) - 1.0)), along = (at - from) / far;
        float one = 0.0, gone = Begins + floor(max(far * (1.0 - close) - Begins, 0.0) / apart) * apart;
        for (int j = 0; j < 40; j++) {
            float counts = min((far - 2.5 - gone) / apart + 1.0, 1.0);
            if (counts <= 0.0) break;
            vec2 high = texture2D(gm_BaseTexture, OnHeights.xy + (from + along * gone) * OnHeights.zw).rg * 127.5, ends = Lamp.z + (high - Lamp.z) * (far / gone);
            one = max(one, min(min(ends.x, high.x < 32.0 ? high.x - 0.4 * (far - gone) : 64.0), 64.0) * (clamp(1.5 - ends.y * 0.5, 0.0, 1.0) * counts));
            gone += apart;
        }
        float there = min(one * 0.2, 1.0);
        covered += there;
        until += one * there;
    }
    until /= max(covered, 0.01);
    covered /= float(TAPS);
    gl_FragColor = Whose * kept_until(until, covered, 1.0);
}
)";

// And what keeps the light of lamps that stand still (lamp_shade.h), as it lies on their canvas. A flame is never still, so each of the four leans a little with its own.
constexpr const char* kSwayingFragment = R"(
varying vec2 at;
uniform sampler2D gm_BaseTexture;
uniform vec4 OnShade;              // a place in the room times the last two plus the first two is its place there. Below that are the same for flames that lean
uniform vec4 Parts, Right, Front;  // which of the four count, and how far they lean, as parts of how far those do
void main() {
    vec2 here = OnShade.xy + at * OnShade.zw;
    vec4 still = texture2D(gm_BaseTexture, here), right = texture2D(gm_BaseTexture, here + vec2(0.0, 1.0 / 3.0)), front = texture2D(gm_BaseTexture, here + vec2(0.0, 2.0 / 3.0));
    gl_FragColor = (still + (right - still) * Right + (front - still) * Front) * Parts;
}
)";

}  // namespace beyond
