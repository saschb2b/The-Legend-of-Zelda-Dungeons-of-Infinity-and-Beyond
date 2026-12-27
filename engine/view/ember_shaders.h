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
uniform vec4 Shape, Flow;
uniform vec4 Bent;      // and how high its flames are, compared with those of a calm moment
const vec3 kFire = vec3(1.0, 0.55, 0.14);
vec4 made = vec4(0.0);  // what is there up to now, from the back to the front
void lay(vec3 colour, float much) { made = mix(made, vec4(colour, 1.0), clamp(much, 0.0, 1.0)); }
void shine(vec3 colour) { made.rgb += colour * made.a; }
// One of its flames: where its foot is, how high it is in calm air and half as wide as that, what tells it from the others, and how hot its heart is. They run
// into each other, so `fire` is how hot it is in the hottest of them, and how much of any of them is there.
vec2 fire = vec2(0.0);
void burn(vec2 foot, float tall, float wide, float turn, float heart) {
    vec2 at = vec2(on.x - foot.x, foot.y - on.y) / (tall * Bent.w);
    vec3 inside = flame(at, vec4(wide, Shape.yzw), Bent.xyz, Flow + turn * vec4(0.37, 0.21, 0.53, 0.71));
    inside.xy -= smoothstep(0.76, 1.0, abs(on.x) / Edge.x);  // the bricks on both sides hold it
    float there = there_in(inside) * step(-0.11, at.y);
    fire = max(fire, vec2(min(heat_in(inside, max(at.y, 0.0)), heart) * there, there));
}
void lay_fire() { lay(burning(fire.x, kFire), fire.y); }
void glow(vec2 from, vec3 colour, float close) { made.rgb += colour * exp(-close * dot(on - from, on - from)) * (1.0 - smoothstep(0.70, 1.0, max(abs(on.x) / Edge.x, abs(on.y) / Edge.y))); }
// Its bed, the logs and the kettle over them are a body (furniture_stoves.cpp). The flames run along the wood and lick up on both sides of the iron.
void burn_in_hearth() {
    glow(vec2(0.0, 4.0), vec3(0.26, 0.10, 0.03) * How.z, 0.022);
    burn(vec2(-5.6, 6.8), 8.0, 0.36, 1.0, 0.50);
    burn(vec2(5.0, 6.8), 9.8, 0.40, 2.0, 1.0);
    burn(vec2(-0.6, 7.2), 5.2, 1.40, 0.0, 0.26);
    lay_fire();
}
void burn_in_stove() {
    // An arched door with bars
    float edge = max(length(vec2(on.x, max(-on.y - 0.2, 0.0) * 2.2)) - 5.6, on.y - 2.9), inside = 1.0 - smoothstep(-0.10, 0.10, edge);
    lay(vec3(0.10, 0.09, 0.10), 1.0 - smoothstep(0.55, 0.75, edge));
    lay(vec3(0.30, 0.09, 0.03) + vec3(0.65, 0.24, 0.06) * exp(-0.05 * dot(on, on)), inside);
    lay(coals(on * vec2(1.0, 1.4) + How.y * 7.0, 0.85 - 0.10 * abs(on.x), How.x), inside * smoothstep(-0.4, 0.5, on.y));
    vec4 behind = made;
    burn(vec2(0.0, 2.2), 4.6, 1.05, 0.0, 1.0);
    lay_fire();
    made = mix(behind, made, inside);
    float bar = abs(fract(on.x / 2.2) - 0.5) * 2.2;
    lay(vec3(0.09, 0.06, 0.06), inside * (1.0 - smoothstep(0.22, 0.36, bar)));
}
void burn_on_plate() {
    // The game's plate is black. It is just hot enough to glow within its ring, dull and red, and that wanders around.
    float far = length(on), warm = 1.0 + 0.7 * wandering(on * 3.0 + How.y * 7.0, How.x), ring = 1.0 - smoothstep(0.25, 0.85, abs(far - 2.6));
    made = vec4(vec3(0.40, 0.06, 0.02) * ring * warm, ring * 0.5);
    made.rgb += vec3(0.16, 0.028, 0.008) * (1.0 - smoothstep(0.5, 4.2, far)) * warm;
}
// Its coals are bodies as well. The heat in them wanders: here they glow brighter, and there they go out a little.
void burn_in_forge() {
    float heat = 2.4 * wandering(on * 2.0 + How.y * 7.0, How.x), cools = max(-heat, 0.0);
    made = vec4(vec3(0.62, 0.24, 0.05) * max(heat, 0.0) + vec3(0.26, 0.03, 0.01) * cools, 0.80 * cools);
    made *= (1.0 - smoothstep(0.80, 1.0, abs(on.x) / Edge.x)) * (1.0 - smoothstep(0.60, 1.0, abs(on.y) / Edge.y));
}
void burn_on_candle() {
    glow(vec2(0.0, 1.8), vec3(0.34, 0.17, 0.06), 0.24);
    // Its lowest part is clear, with a breath of blue around the wick.
    vec2 foot = vec2(on.x, 4.2 - on.y);
    burn(vec2(0.0, 4.0), 6.8, Shape.x * 1.18, 0.0, 1.0);
    // It is paler than a wild fire. That is what says candle where the whole flame is eight pixels high.
    lay(burning(fire.x, vec3(1.0, 0.62, 0.18)), fire.y);
    lay(vec3(0.16, 0.24, 0.62), 0.75 * (1.0 - smoothstep(0.5, 1.5, foot.y)) * (1.0 - smoothstep(0.5, 1.2, abs(foot.x))) * smoothstep(-0.3, 0.1, foot.y));
    lay(vec3(0.10, 0.05, 0.04), (1.0 - smoothstep(0.15, 0.40, abs(foot.x))) * smoothstep(-0.9, -0.5, foot.y) * (1.0 - smoothstep(0.7, 1.2, foot.y)));
}
void main() {
    if (How.w < 0.5) burn_in_hearth();
    else if (How.w < 1.5) burn_in_stove();
    else if (How.w < 2.5) burn_on_plate();
    else if (How.w < 3.5) burn_in_forge();
    else burn_on_candle();
    gl_FragColor = vec4(made.rgb * How.z, made.a);
}
)";

}  // namespace beyond
