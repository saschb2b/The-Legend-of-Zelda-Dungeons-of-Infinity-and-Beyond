// The shader of the lava.
#pragma once

namespace beyond {

// Lava below the lower floor: heavy plates of dark crust that drift slowly, and what glows in the cracks between them. `place` is that in the room.
constexpr const char* kLavaFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;  // the flat pictures
uniform sampler2D Water;           // its shape and its shore
uniform vec4 OnWater;              // a place in the room times the last two plus the first two is its place there
uniform vec4 Flat;                 // the part of the room that the flat pictures show begins here, and there on their canvas, in its pixels
uniform float Time;
uniform float Present;             // how much of the room is there
#ifdef FULL
// Bubbles swell and burst. In x how much of one is there, in y its light side, in z the ring that it leaves.
vec3 bubble(vec2 at) {
    vec2 size = vec2(37.0, 29.0), cell = floor(at / size), on = at - cell * size;
    float a = noise((cell + 0.5) / 256.0).a, b = fract(a * 91.7), turn = Time / (170.0 + 110.0 * b) + a * 9.0, age = fract(turn), count = floor(turn);
    vec2 way = on - vec2(9.0 + 19.0 * fract(b * 13.1 + count * 0.37), 8.0 + 13.0 * fract(a * 37.3 + count * 0.61));
    float far = length(way * vec2(1.0, 1.15)), wide = (2.2 + 2.0 * b) * smoothstep(0.0, 0.55, age), old = clamp((age - 0.62) / 0.25, 0.0, 1.0);
    float there = (1.0 - smoothstep(wide - 0.7, wide + 0.1, far)) * step(age, 0.62) * step(0.03, age);
    return vec3(there, there * (1.0 - smoothstep(0.2, 0.9, length(way + vec2(0.30, 0.42) * wide) / max(wide * 0.6, 0.1))),
                step(0.62, age) * (1.0 - old) * (1.0 - smoothstep(0.5, 1.3, abs(far - wide - old * 4.0))));
}
#endif
float above(vec2 aside) { return texture2D(gm_BaseTexture, (place + aside - Flat.xy + Flat.zw) * Canvas.xy).a; }
void main() {
    vec4 shore = texture2D(Water, OnWater.xy + place * OnWater.zw);
    if (shore.r < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec4 wide = noise(place / 118.0 + vec2(Time * 0.0003, Time * -0.0002));
    vec2 flow = wide.rg - 0.5, drift = place + flow * 16.0 + vec2(Time * 0.016, Time * 0.008);
    vec4 plates = noise(drift / 150.0);
#ifndef SMALL
    wide = noise(place / 210.0 - vec2(Time * 0.0003, Time * 0.0002));
#endif
    // How hot it is: in the cracks between the plates, and everywhere where it wells up.
    float heat = plates.b * 0.95 + (wide.g - 0.5) * 0.95 + (plates.r - 0.5) * 0.35 - 0.10, turned = 0.0;
    // It cools where it meets the rock, and breaks right beside it.
    float far = shore.g + (flow.x - flow.y) * 0.05;
    heat += 0.40 * (1.0 - smoothstep(0.51, 0.555, far)) - 0.26 * smoothstep(0.52, 0.56, far) * (1.0 - smoothstep(0.60, 0.76, far));
#ifdef FULL
    vec3 blown = bubble(place + flow * 5.0);
    heat = mix(heat, 0.74 + 0.4 * blown.y, blown.x * 0.8) + blown.z * 0.25;
    // The crust is lighter where it turns to the light.
    turned = clamp((plates.r - noise((drift - vec2(1.4, 2.0)) / 150.0).r) * 20.0, -0.5, 1.1);
#endif
    float under = smoothstep(0.16, 0.66, heat);
    vec3 colour = vec3(0.115, 0.052, 0.050) * (1.0 + turned) + vec3(0.50, 0.055, 0.012) * (under * under);
    colour = mix(colour, vec3(0.90, 0.20, 0.025), smoothstep(0.56, 0.72, heat));
    colour = mix(colour, vec3(1.0, 0.50, 0.07), smoothstep(0.70, 0.86, heat));
    colour = mix(colour, vec3(1.0, 0.80, 0.36), smoothstep(0.88, 1.10, heat));
    // What lies over it keeps off some of its light.
    float covered = above(vec2(-1.5, -2.6));
#ifndef SMALL
    covered = max(covered, 0.7 * above(vec2(-0.8, 1.2)));
#endif
    colour *= mix(vec3(1.0), vec3(0.62, 0.16, 0.20), covered);
    gl_FragColor = shown(colour * Present, shore.r);
}
)";

}  // namespace beyond
