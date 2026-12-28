// The shader of the stair between two floors (stairwell.h). All of it is hewn stone, so no picture is needed: every stone is worked out from
// its place.
#pragma once

namespace beyond {

constexpr const char* kStairwellVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform float Side;      // 1 where the steps lead down to the left, -1 to the right
varying vec3 at;         // in the well, whose middle is 0
varying vec3 facing;
varying vec3 on;         // the place on a surface, and which of them it is
void main() {
    vec3 turned = vec3(Side, 1.0, 1.0);
    at = in_Position * turned;
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    facing = (in_Colour.rgb * 255.0 - 128.0) / 127.0 * turned;
    on = vec3(in_TextureCoord, floor(in_Colour.a * 255.0 + 0.5));
}
)";

constexpr const char* kStairwellFragment = R"(
varying vec3 at;
varying vec3 facing;
varying vec3 on;
uniform float Side;
uniform vec4 LightAt[3];   // from above, the hero's lamp, and from below: the place, and 1 / its reach
uniform vec3 LightOf[3];
uniform vec3 Ambient;
uniform vec4 Hero;         // where he stands, and how tall he is
uniform vec4 Below;        // the light in the depth, and how far down nothing else is to be seen
uniform vec3 StoneAbove, StoneBelow;  // the hue of the walls on the floor he leaves, and on the next one
uniform sampler2D Noise;
uniform vec4 LastStair;   // the eye and the way walked, or -1 on the other stairs
const float kRise = 6.0, kAround = 36.0, kTurn = 0.17453293, kThick = 11.0, kWide = 58.0, kHole = 54.0;
float chance(vec2 of) { return fract(sin(dot(of, vec2(12.9898, 78.233))) * 43758.5453); }

// One of many stones side by side: which way its rounded edge leans, how much of a joint this is, and a number of its own.
vec4 hewn(vec2 place, vec2 size, float shift, float round_by) {
    float row = floor(place.y / size.y);
    float along = place.x / size.x + row * shift + 0.35 * chance(vec2(row, 3.0));
    vec2 inside = vec2(fract(along), fract(place.y / size.y)) * size;
    vec2 edge = max(round_by - min(inside, size - inside), 0.0) / round_by;
    float joint = smoothstep(0.55, 1.05, length(edge));
    return vec4(edge * edge * sign(inside - size * 0.5), joint, chance(vec2(row, floor(along))));
}

// How much he keeps from the light that comes from above.
float shade(vec3 way) {
    vec2 to = Hero.xy - at.xy;
    float part = dot(to, way.xy) / max(dot(way.xy, way.xy), 1.0);
    float beside = length(to - way.xy * part), high = at.z + way.z * part - Hero.z, soft = 1.5 + 0.10 * length(to);
    float there = (1.0 - smoothstep(4.5 - 0.3 * soft, 4.5 + soft, beside)) * smoothstep(-3.0, 0.5, high) * (1.0 - smoothstep(Hero.w - 5.0, Hero.w + soft, high));
    return there * step(0.0, part) * step(part, 1.0);
}

void main() {
    vec3 normal = normalize(facing), across, down;
    vec2 slope;
    // The same grain on all of them, in pixels of the game. A step of the stair is so wide on the wall, on its top and on its inner side.
    vec2 grain = on.z < 0.5 ? vec2(on.x * 19.55, on.y) : on.z < 1.5 ? vec2(on.x, on.y * 15.0) : on.z < 2.5 ? on.xy : vec2(on.x * 9.42, on.y);
    vec4 rough = texture2D(Noise, grain * 0.021 + on.z * 0.31);
    vec4 fine = texture2D(Noise, grain.yx * 0.083 + on.z * 0.17);
    float joint, own, open = 1.0, bright;
    if (on.z < 0.5) {
        // The wall. on is the step, and the height.
        float step_at = on.x, over = mod(on.y + kRise * floor(step_at), kRise * kAround), under = kRise * kAround - kThick - over;
        vec4 cut = hewn(vec2(step_at * 19.55, -on.y), vec2(27.0, 13.0), 0.5, 1.9);
        slope = cut.xy;
        joint = cut.z;
        own = cut.w;
        across = vec3(normal.y, -normal.x, 0.0) * -Side;
        down = vec3(0.0, 0.0, -1.0);
        open = (1.0 - 0.55 * exp(-over * 0.22)) * (1.0 - 0.75 * exp(min(-under, 0.0) * 0.045));
        bright = 0.80;
    } else if (on.z < 1.5) {
        // A step from above. on is the way from its inner edge to the wall, and the step.
        float part = fract(on.y), number = floor(on.y), wide = (kHole + on.x) * kTurn, back = part * wide, front = (1.0 - part) * wide;
        across = normalize(vec3(at.xy, 0.0));
        down = vec3(-across.y, across.x, 0.0) * -Side;
        float seam = on.x - 21.0 - 15.0 * chance(vec2(number, 7.0)), worn = exp(-(on.x - 32.0) * (on.x - 32.0) / 210.0);
        float nose = max(2.4 - front, 0.0) / 2.4, rim = max(1.8 - on.x, 0.0) / 1.8, line = max(1.3 - abs(seam), 0.0) / 1.3;
        slope = vec2(line * line * sign(seam) * 0.8 - rim * rim, nose * nose * (0.9 + 0.5 * worn) - 0.10 * worn * (1.0 - part));
        joint = smoothstep(0.55, 1.0, line);
        own = chance(vec2(number, step(0.0, seam)));
        open = (1.0 - 0.62 * exp(-back * 0.42)) * (1.0 - 0.45 * exp((on.x - kWide) * 0.30));
        bright = 1.0 + 0.10 * worn + 0.16 * nose;
    } else if (on.z < 2.5) {
        // Its front, which faces the next one.
        across = vec3(-normal.y, normal.x, 0.0);
        down = vec3(0.0, 0.0, -1.0);
        slope = vec2(0.0, -0.5 * max(1.5 - on.y, 0.0));
        joint = 0.0;
        own = 0.5;
        open = max(0.75 - 0.35 * on.y / kRise, 0.15);
        bright = 0.80;
    } else {
        // Its side towards the middle. on is the step, and how far below its top this is.
        float number = floor(on.x), to_end = on.y - kThick - kRise * (on.x - number);
        across = vec3(normal.y, -normal.x, 0.0) * -Side;
        down = vec3(0.0, 0.0, -1.0);
        float side = fract(on.x) * 9.42, edge = max(1.4 - min(side, 9.42 - side), 0.0) / 1.4, top = max(1.6 - on.y, 0.0) / 1.6;
        slope = vec2(edge * edge * sign(side - 4.71), -top * top);
        joint = smoothstep(0.5, 1.05, edge) * step(0.5, fract(number * 0.5 + 0.25));
        slope.x *= step(0.5, fract(number * 0.5 + 0.25));
        own = chance(vec2(number, 11.0));
        open = 1.0 - 0.60 * smoothstep(-8.0, 0.0, to_end);
        bright = 0.72;
    }
    vec2 hewn_by = (rough.rg - 0.5) * 0.36 + (fine.rg - 0.5) * 0.24;
    normal = normalize(normal + across * (slope.x + hewn_by.x) + down * (slope.y + hewn_by.y));
    // Further down the stones are those of the next floor, one more and one less. They have soft spots, and a few of them a crack.
    vec3 hue = mix(StoneBelow, StoneAbove, smoothstep(-0.2, 0.2, (at.z + 62.0) / 110.0 + 0.6 * (own - 0.5)));
    vec3 stone = mix(vec3(0.50, 0.47, 0.44), vec3(0.42, 0.45, 0.47), own) * hue * (0.80 + 0.32 * own) * (0.92 + 0.34 * (rough.g - 0.5) + 0.22 * (fine.r - 0.5)) * bright;
    stone *= 1.0 - 0.40 * smoothstep(0.92, 0.99, rough.b) * step(0.72, own);
    stone *= 1.0 - 0.62 * joint;

    vec3 light = Ambient * open;
    for (int i = 0; i < 3; i++) {
        vec3 way = LightAt[i].xyz - at;
        float far = max(length(way), 1.0), near = far * LightAt[i].w, part = max(1.0 - near * near, 0.0);
        part *= part * (max((dot(normal, way) / far + 0.15) / 1.15, 0.0) * 0.85 + 0.15) * mix(open, 1.0, 0.35);
        if (i == 0) part *= 1.0 - 0.85 * shade(way);
        light += LightOf[i] * part;
    }
    vec2 foot = (at.xy - Hero.xy) * vec2(1.0, 1.35);
    light *= 1.0 - 0.55 * exp(-dot(foot, foot) * 0.035) * step(0.5, on.z) * step(on.z, 1.5) * step(abs(at.z - Hero.z), kRise + 0.5) * step(0.5, Hero.w);
    float most = max(light.r, max(light.g, light.b));
    vec3 seen = stone * light / (1.0 + 0.55 * max(most - 1.0, 0.0));
    // The deeper, the more of the light in the air one sees instead.
    float deep = clamp((Hero.z - at.z) / Below.w, 0.0, 1.0);
    seen = mix(seen, Below.rgb, 1.0 - exp(-deep * 2.6));
    // At the last turn the well opens. Stars seen through it are fixed to the sky, not to the passing stones.
    if (LastStair.w >= 0.0) {
        float wind = LastStair.w;
        vec3 ray = normalize(at-LastStair.xyz);
        vec2 sky = ray.xy/(1.0-ray.z);
        float mist = texture2D(Noise,sky*1.6-vec2(wind*0.0007,0.0)).r;
        float veil = texture2D(Noise,sky*vec2(1.7,4.7)-vec2(wind*0.0023,wind*0.0003)).g;
        float near = smoothstep(0.49,0.86,veil*0.54+mist*0.27+0.19*texture2D(Noise,sky*8.6+veil*0.025).r);
        vec3 night = vec3(0.025,0.055,0.145)+vec3(0.19,0.34,0.50)*mist*mist;
        night += night_stars(sky*1.53,wind)*1.25;
        float end = on.z<0.5 ? 13.0+13.0*floor(1.0+0.42*on.x+0.9*chance(vec2(floor(on.x),3.0))) : -166.0;
        float air = 1.0-smoothstep(end-7.0,end,at.z);
        float below = smoothstep(0.0,65.0,-at.z+32.0);
        seen = mix(seen,seen*vec3(0.57,0.82,1.16)+vec3(0.052,0.12,0.21)*(0.55+0.45*normal.z),below);
        seen = mix(seen,night,air);
        seen += vec3(0.17,0.25,0.34)*near*(0.25+0.75*below);
    }
    // At both sides it is dark. On a wide screen the picture ends there.
    seen *= 1.0 - 0.95 * smoothstep(62.0, 112.0, abs(at.x - Side * 4.0));
    gl_FragColor = vec4(shoulder(seen) * 0.8, 0.5 + 0.49 * smoothstep(0.08, 0.5, deep));
}
)";

}  // namespace beyond
