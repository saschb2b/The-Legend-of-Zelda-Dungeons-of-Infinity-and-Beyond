// The shader of the lava.
#pragma once

namespace beyond {

// Lava below the lower floor: heavy plates of dark crust that drift slowly, and what glows in the cracks between them. `place` is that in the room.
// On a display with HDR only these cracks, its bubbles and where it breaks are brighter than white. All of it would burn in the eyes.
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
    // Islands of what has just come up lie in a net of what is about to sink. Two layers of them move over each other, so none stays as it is.
    vec4 wide = noise(place / 150.0 + vec2(Time * 0.0003, Time * -0.0002));
    vec2 flow = wide.rg - 0.5, drift = place + flow * 22.0 + vec2(Time * 0.016, Time * 0.008);
    vec4 plates = noise(drift / 92.0);
    float net = plates.b, other = wide.b;
#ifndef SMALL
    other = noise((place - flow * 16.0) / 80.0 - vec2(Time * 0.00022, Time * 0.00013) + 0.37).b;
#endif
    float both = max(net, other * 0.92) + (plates.r - 0.5) * 0.35 + (wide.g - 0.5) * 0.30;
    // It cools where it meets the rock, and breaks right beside it.
    float far = shore.g + (flow.x - flow.y) * 0.05;
    both = max(both, 1.25 - 1.0 * smoothstep(0.52, 0.76, far + (net - 0.5) * 0.12));
    float cool = smoothstep(0.52, 0.80, both);
    vec3 colour = mix(mix(vec3(1.06, 0.58, 0.07), vec3(1.05, 0.38, 0.006), smoothstep(0.10, 0.34, both)), vec3(1.02, 0.030, 0.004), cool);
    colour = brighter(mix(colour, vec3(0.84, 0.012, 0.006), smoothstep(0.86, 1.06, both)), 1.5, 1.0 - smoothstep(0.26, 0.50, both));
    // A little crust drifts on it, thin and never large.
    float crust = smoothstep(0.87, 0.97, net) * smoothstep(0.54, 0.64, plates.g + (wide.b - 0.5) * 0.3);
    colour = mix(colour, vec3(0.34, 0.040, 0.026), 0.85 * crust);
#ifdef FULL
    vec3 blown = bubble(place + flow * 5.0);
    colour = mix(colour, brighter(vec3(1.02, 0.34 + 0.45 * blown.y, 0.02 + 0.25 * blown.y), 1.7, blown.y), blown.x * 0.85);
    colour = mix(colour, brighter(vec3(1.05, 0.62, 0.12), 1.6, 1.0), blown.z * 0.55);
#endif
    colour = mix(colour, brighter(vec3(1.05, 0.60, 0.12), 1.5, 1.0), (1.0 - smoothstep(0.515, 0.555, far)) * 0.75);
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
