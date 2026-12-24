// The shader of the fires in furniture (fires.h): what burns in a hearth below its kettle, behind the bars of a stove, on a hot plate, in a forge and
// on a candle. The furniture is a body (furniture.h). Here is what moves on it.
#pragma once

namespace beyond {

constexpr const char* kEmberVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec3 Middle, Along, Down;   // of the drawing in the room, and the ways of one of its pixels
uniform vec2 Reach;                 // half its size
varying vec2 on;                    // pixels from its middle
void main() {
    on = in_Position.xy * Reach;
    gl_Position = gm_Matrices[4] * vec4(Middle + Along * on.x + Down * on.y, 1.0);
}
)";

constexpr const char* kEmberFragment = R"(
varying vec2 on;
uniform vec4 How;       // time, what tells it from others, how strong it burns, and which one it is (RoomFire::Kind)
uniform vec2 Edge;      // half the size of the drawing
const vec3 kFire = vec3(1.0, 0.55, 0.14);
vec4 made = vec4(0.0);  // what is there up to now, from the back to the front
void lay(vec3 colour, float much) { made = mix(made, vec4(colour, 1.0), clamp(much, 0.0, 1.0)); }
void shine(vec3 colour) { made.rgb += colour * made.a; }
float random(vec2 cell) { return fract(sin(dot(cell, vec2(12.9898, 78.233)) + How.y) * 437.5453); }
// Coal glows from inside. Every piece has its own shape and a heat of its own, which comes and goes slowly, and a grey crust.
vec3 coals(vec2 at, vec2 size) {
    vec2 place = at / size, cell = floor(place);
    float nearest = 9.0, next = 9.0, own = 0.0;
    for (int i = 0; i < 9; i++) {
        vec2 there = cell + vec2(mod(float(i), 3.0), floor(float(i) / 3.0)) - 1.0;
        float number = random(there);
        vec2 off = there + 0.5 + 0.78 * (vec2(number, fract(number * 57.3)) - 0.5) - place;
        float far = dot(off, off);
        if (far < nearest) next = nearest, nearest = far, own = fract(number * 13.7);
        else next = min(next, far);
    }
    float gap = 1.0 - smoothstep(0.02, 0.30, sqrt(next) - sqrt(nearest)), heat = 0.10 + 0.75 * own * own + 0.15 * sin(How.x * 0.019 + own * 40.0);
    vec3 crust = mix(vec3(0.13, 0.07, 0.065), vec3(0.98, 0.33, 0.07), clamp(heat + 0.25 * nearest, 0.0, 1.0));
    return mix(crust, vec3(1.0, 0.50, 0.13) * (0.40 + 0.60 * own), gap);
}
float flame(vec2 foot, float high, float turn) { return tongue(vec2(on.x - foot.x, foot.y - on.y) / high, How.x * 0.10 + How.y + turn, 0.0); }

void glow(vec2 from, vec3 colour, float close) { made.rgb += colour * exp(-close * dot(on - from, on - from)) * (1.0 - smoothstep(0.70, 1.0, max(abs(on.x) / Edge.x, abs(on.y) / Edge.y))); }
// Its bed, the logs and the kettle over them are a body (furniture_stoves.cpp). The flames go around that.
void burn_in_hearth() {
    glow(vec2(0.0, 4.0), vec3(0.26, 0.10, 0.03) * (1.0 + 0.12 * sin(How.x * 0.17 + How.y) + 0.08 * sin(How.x * 0.41)), 0.022);
    float heat = max(max(flame(vec2(-5.4, 6.4), 6.2, 0.0), flame(vec2(5.0, 6.5), 7.0, 9.0)), max(flame(vec2(-1.9, 6.9), 4.6, 21.0), flame(vec2(1.7, 6.8), 4.0, 33.0)));
    heat = 0.80 * max(heat, 0.9 * flame(vec2(6.9, 6.7), 3.4, 15.0));
    lay(burning(heat, kFire) * 1.06, smoothstep(0.02, 0.24, heat));
}
void burn_in_stove() {
    // An arched door with bars
    float edge = max(length(vec2(on.x, max(-on.y - 0.2, 0.0) * 2.2)) - 5.6, on.y - 2.9), inside = 1.0 - smoothstep(-0.10, 0.10, edge);
    lay(vec3(0.10, 0.09, 0.10), 1.0 - smoothstep(0.55, 0.75, edge));
    lay(vec3(0.30, 0.09, 0.03) + vec3(0.65, 0.24, 0.06) * exp(-0.05 * dot(on, on)), inside);
    lay(coals(on, vec2(1.5, 1.0)), inside * smoothstep(-0.4, 0.5, on.y));
    float heat = max(max(flame(vec2(-2.6, 1.6), 3.6, 0.0), flame(vec2(2.4, 1.6), 3.9, 9.0)), flame(vec2(0.0, 1.8), 4.4, 21.0));
    lay(burning(heat, kFire) * 1.1, inside * smoothstep(0.02, 0.22, heat));
    float bar = abs(fract(on.x / 2.2) - 0.5) * 2.2;
    lay(vec3(0.09, 0.06, 0.06), inside * (1.0 - smoothstep(0.22, 0.36, bar)));
}
void burn_on_plate() {
    // The game's plate is black. It is just hot enough to glow within its ring, dull and red.
    float far = length(on), breath = 0.90 + 0.10 * sin(How.x * 0.021 + How.y), ring = 1.0 - smoothstep(0.25, 0.85, abs(far - 2.6));
    made = vec4(vec3(0.40, 0.06, 0.02) * ring * breath, ring * 0.5);
    made.rgb += vec3(0.16, 0.028, 0.008) * (1.0 - smoothstep(0.5, 4.2, far)) * breath;
}
// Its coals are bodies as well. The heat in them wanders.
void burn_in_forge() {
    for (int i = 0; i < 3; i++) {
        float own = float(i) * 2.4 + How.y;
        vec2 far = (on - vec2(9.0 * sin(How.x * 0.0061 + own), 1.4 * sin(How.x * 0.0093 + own * 1.7))) * vec2(0.24, 0.42);
        made.rgb += vec3(0.40, 0.14, 0.03) * exp(-dot(far, far)) * (0.65 + 0.35 * sin(How.x * 0.031 + own * 3.1));
    }
    made.rgb *= (1.0 - smoothstep(0.80, 1.0, abs(on.x) / Edge.x)) * (1.0 - smoothstep(0.60, 1.0, abs(on.y) / Edge.y));
}
void burn_on_candle() {
    float heat = flame(vec2(0.0, 4.4), 6.8, 0.0);
    lay(burning(heat, kFire), smoothstep(0.02, 0.22, heat));
    glow(vec2(0.0, 1.8), vec3(0.34, 0.17, 0.06), 0.24);
}
// Brass, round and polished: `turned` runs from -1 at its left edge to 1.
vec3 brass(float turned, float up) {
    float side = clamp(turned, -1.0, 1.0), facing = sqrt(1.0 - side * side * 0.96);
    float bright = 0.30 + 0.50 * facing + 0.75 * exp(-14.0 * (side + 0.42) * (side + 0.42)) - 0.25 * smoothstep(0.2, 0.7, side);
    return vec3(0.66, 0.43, 0.16) * bright + vec3(0.40, 0.22, 0.07) * up;
}
void burn_in_lamp() {
    // Its shade on the counter, a foot, the bowl with the oil, a collar with a ring to carry it by, and the flame in its glass
    float below = length((on - vec2(0.5, 7.5)) / vec2(4.6, 1.5));
    made = vec4(0.0, 0.0, 0.0, 0.42 * (1.0 - smoothstep(0.55, 1.0, below)));
    float ring = abs(length((on - vec2(3.4, 3.4)) / vec2(1.6, 1.9)) - 1.0) * 1.6;
    lay(brass(0.4, 0.1), 1.0 - smoothstep(0.28, 0.50, ring));
    float foot = max(length((on - vec2(0.0, 7.0)) / vec2(3.1, 1.25)) - 1.0, -10.0) * 1.6;
    lay(brass(on.x / 3.1, 0.0) * (0.75 + 0.35 * (1.0 - smoothstep(6.2, 7.4, on.y))), 1.0 - smoothstep(-0.15, 0.15, foot));
    lay(brass(on.x / 0.9, 0.0), (1.0 - smoothstep(0.75, 0.95, abs(on.x))) * step(4.8, on.y) * step(on.y, 6.8));
    vec2 bowl = (on - vec2(0.0, 3.6)) / vec2(2.9, 1.75);
    lay(brass(bowl.x, 0.35 * (1.0 - smoothstep(-0.9, 0.4, bowl.y))), 1.0 - smoothstep(0.92, 1.06, length(bowl)));
    lay(brass(on.x / 1.7, 0.6), (1.0 - smoothstep(1.6, 1.8, abs(on.x))) * step(1.2, on.y) * step(on.y, 2.4));
    float wide = 1.55 + 0.75 * (1.0 - smoothstep(-0.6, 1.4, on.y)) - 1.05 * (1.0 - smoothstep(-4.4, -0.9, on.y)), glass = abs(on.x) / wide;
    float inside = (1.0 - smoothstep(0.94, 1.06, glass)) * step(on.y, 1.4) * smoothstep(-7.4, -5.6, on.y);
    lay(vec3(0.95, 0.62, 0.28), inside * (0.16 + 0.26 * smoothstep(0.55, 1.0, glass)));
    float heat = flame(vec2(0.0, 1.0), 5.6, 0.0);
    lay(burning(heat, kFire), inside * smoothstep(0.02, 0.22, heat));
    made.rgb += vec3(0.60, 0.52, 0.42) * inside * exp(-30.0 * (on.x / wide + 0.58) * (on.x / wide + 0.58)) * smoothstep(-6.8, -4.0, on.y);
    glow(vec2(0.0, -1.2), vec3(0.42, 0.23, 0.08), 0.10);
}
void main() {
    if (How.w < 0.5) burn_in_hearth();
    else if (How.w < 1.5) burn_in_stove();
    else if (How.w < 2.5) burn_on_plate();
    else if (How.w < 3.5) burn_in_forge();
    else if (How.w < 4.5) burn_on_candle();
    else burn_in_lamp();
    gl_FragColor = vec4(made.rgb * How.z, made.a);
}
)";

}  // namespace beyond
