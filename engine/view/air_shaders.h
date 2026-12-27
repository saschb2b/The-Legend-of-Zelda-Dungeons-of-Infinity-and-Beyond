// The shaders of what is around and above the floors: the glow behind the rooms, the night sky, and light that falls on something found.
#pragma once

namespace beyond {

// What a room stands in (kBehind in distant_shaders.h). Alpha is the row in the picture, which says the lens how far away it is.
constexpr const char* kBackVertex = R"(
attribute vec2 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 colour;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    colour = vec4(behind(in_TextureCoord), in_TextureCoord.y);
}
)";
constexpr const char* kBackFragment = "varying vec4 colour;\nvoid main() { gl_FragColor = colour; }\n";

// Under the open sky at night: clouds of light far away, and stars before them that twinkle. They pass by slowly, as if all this was rising,
// and now and then one falls.
constexpr const char* kStarsFragment = R"(
varying vec2 place;
uniform sampler2D Noise;
uniform vec4 Sky;       // the corner of the picture in the room, in pictures, the time, and how bright they are
void main() {
    vec2 at = place * vec2(1.143, 1.0) + Sky.xy * 0.30;
    float broad = texture2D(Noise, at * 0.33 + vec2(Sky.z * 0.00004, 0.0)).r, fine = texture2D(Noise, at * 0.85 - vec2(Sky.z * 0.00007, 0.0)).g;
    vec3 sum = vec3(0.020, 0.018, 0.055) + mix(vec3(0.10, 0.06, 0.26), vec3(0.10, 0.22, 0.38), fine) * smoothstep(0.42, 0.80, broad * 0.65 + fine * 0.35);
    for (int i = 0; i < 2; i++) {
        vec2 cell = (at - vec2(0.0, Sky.z * (0.00022 - 0.00010 * float(i)))) * (17.0 + 16.0 * float(i)) + 3.7 * float(i);
        float a = fract(sin(dot(floor(cell), vec2(12.9898, 78.233))) * 437.5453), b = fract(a * 91.7);
        float near = length(fract(cell) - 0.2 - 0.6 * vec2(fract(a * 57.3), b)), size = (0.035 + 0.055 * b * b) * (1.0 + float(i));
        float star = (1.0 - smoothstep(size * 0.4, size, near)) + 0.22 * exp(near * near * -90.0) * step(0.8, b);
        star *= step(0.40, a) * (0.62 + 0.38 * sin(Sky.z * (0.03 + 0.05 * b) + a * 40.0));
        sum += brighter(mix(vec3(0.70, 0.82, 1.0), vec3(1.0, 0.90, 0.72), fract(a * 13.7)), 1.6, star * star) * star;
    }
    float turn = Sky.z / 330.0, fell = fract(turn) * 6.0, dice = fract(sin(floor(turn) * 12.9898 + 0.7) * 437.5453);
    vec2 way = vec2(dice > 0.5 ? 0.55 : -0.55, 0.835), off = place - vec2(dice, fract(dice * 57.3) * 0.6) - way * (fell * 0.34);
    float along = dot(off, way), side = abs(off.x * way.y - off.y * way.x), tail = max(1.0 + along * 7.0, 0.0) * step(along, 0.0);
    sum += vec3(0.85, 0.92, 1.0) * (tail * tail * (1.0 - smoothstep(0.0, 0.0022, side)) * max(1.0 - fell, 0.0));
    gl_FragColor = vec4(sum * (0.8 * Sky.w), 1.0);
}
)";

}  // namespace beyond
