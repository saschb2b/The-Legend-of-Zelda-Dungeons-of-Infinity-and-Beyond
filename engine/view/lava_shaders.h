// The shader of the lava.
#pragma once

namespace beyond {

// Lava below the lower floor: veins of light between darker plates, and rafts of crust that drift on it. `place` is that in the room.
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
    vec4 wide = noise(place / 118.0 + vec2(Time * 0.0007, Time * -0.0004));
    vec2 flow = wide.rg - 0.5, drift = place + flow * 9.0 + vec2(Time * 0.030, Time * 0.014);
#ifdef SMALL
    vec4 fine = noise(drift / 120.0);
    float web = fine.b, broad = wide.g, rough = fine.r;
#else
    float web = noise(drift / 112.0).b, broad = noise(place / 190.0 - vec2(Time * 0.0004, Time * 0.0002)).g, rough = noise(drift / 128.0 + 0.37).r;
#endif
    float heat = 0.38 + 0.50 * (broad - 0.5) + 0.50 * smoothstep(0.46, 0.82, web) + 0.05 * sin(Time * 0.013 + broad * 9.0);
    vec3 colour = mix(vec3(0.52, 0.045, 0.02), vec3(0.93, 0.20, 0.025), smoothstep(0.22, 0.44, heat));
    colour = mix(colour, vec3(1.0, 0.48, 0.05), smoothstep(0.46, 0.62, heat));
    colour = mix(colour, vec3(1.0, 0.86, 0.40), smoothstep(0.70, 0.92, heat));
    // The crust is dark, with a glowing line around it.
    float cool = 0.16 * (0.5 - broad), crust = rough + cool, turned = 0.0;
#ifdef FULL
    vec3 blown = bubble(place + flow * 5.0);
    colour = mix(colour, vec3(1.0, 0.50, 0.07), blown.x * 0.85);
    colour = mix(colour, vec3(1.0, 0.93, 0.62), max(blown.y, blown.z * 0.8));
    // It is lighter where it turns to the light.
    turned = clamp((crust - cool - noise((drift - vec2(1.2, 1.7)) / 128.0 + 0.37).r) * 26.0, -0.55, 1.3);
#endif
    colour = mix(colour, vec3(1.0, 0.72, 0.22), smoothstep(0.575, 0.592, crust) * 0.7);
    vec3 stone = vec3(0.23, 0.075, 0.065) * (1.0 + turned) + vec3(0.42, 0.07, 0.01) * (1.0 - smoothstep(0.60, 0.68, crust));
    colour = mix(colour, mix(stone, vec3(1.0, 0.36, 0.05), smoothstep(0.62, 0.90, web) * 0.75), smoothstep(0.598, 0.618, crust));
    // Where it meets the shore it is hottest. What lies over it keeps off some of its light.
    colour = mix(colour, vec3(1.0, 0.84, 0.38), (1.0 - smoothstep(0.56, 0.66, shore.g + (flow.x + flow.y) * 0.10)) * 0.85);
    float under = above(vec2(-1.5, -2.6));
#ifndef SMALL
    under = max(under, 0.7 * above(vec2(-0.8, 1.2)));
#endif
    colour *= mix(vec3(1.0), vec3(0.62, 0.16, 0.20), under);
    gl_FragColor = shown(colour * Present, shore.r);
}
)";

}  // namespace beyond
