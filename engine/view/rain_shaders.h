// The shader of rain (rain_drawing.h). Everything of it is drawn with one call, so the corners say what they belong to. All of it is as
// fine as the canvas can show it, and ends softly: water that falls has no pixels.
#pragma once

namespace beyond {

// u holds what this is and how far its life has gone, v a number that tells it from others, both with the side on which this corner is.
constexpr const char* kRainVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 on;        // from -1 to 1
varying vec4 tint;
varying vec3 how;       // kind, age, seed
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    vec2 number = floor(in_TextureCoord * 0.5);
    on = (in_TextureCoord - number * 2.0) * 2.0 - 1.0;
    how = vec3(mod(number.x, 8.0), floor(number.x / 8.0) / 255.0, number.y);
    tint = in_Colour;
}
)";

constexpr const char* kRainFragment = R"(
varying vec2 on;
varying vec4 tint;
varying vec3 how;
float line(float away, float wide) { return 1.0 - smoothstep(0.0, wide, abs(away)); }
void main() {
    float much, age = how.y, side = max(1.0 - on.x * on.x, 0.0);
    if (how.x < 0.5) {
        // A drop on its way. Its lower end is the brighter one.
        much = side * side * smoothstep(-1.0, 0.3, on.y) * (1.0 - smoothstep(0.80, 1.0, on.y));
    } else if (how.x < 1.5) {
        // Anything small
        much = max(1.0 - dot(on, on), 0.0);
        much *= much;
    } else if (how.x < 2.5) {
        // A ring that opens on wet ground, with a second one inside
        float far = length(on), wide = 0.10 + 0.05 * age, gone = 1.0 - age;
        much = line(far - age * 0.88, wide) + 0.55 * line(far - age * 0.88 + 0.30, wide) * step(0.3, age);
        much *= gone * gone * (0.62 - 0.38 * on.y / max(far, 0.05));
    } else if (how.x > 3.5) {
        // A wave that runs out on water, and a smaller one behind it: light where it leans towards the sky, dark on its other side
        float far = length(on), lead = far - age * 0.80, gone = 1.0 - age;
        float wave = sin(clamp(lead * 5.0, -1.0, 1.0) * 3.1416) + 0.5 * sin(clamp(lead * 5.0 + 2.1, -1.0, 1.0) * 3.1416) * step(0.52, age);
        float bright = -dot(on, vec2(0.45, 0.90)) / max(far, 0.05) * wave * gone;
        gl_FragColor = vec4(tint.rgb * max(bright, 0.0), max(-bright, 0.0) * 0.8) * tint.a;
        return;
    } else {
        // Water that rises once in the middle of a ring, wide at its foot and thin at its tip.
        float high = 0.5 - 0.5 * on.y, up = 0.94 * sin(3.1416 * age), part = clamp(high / max(up, 0.05), 0.0, 1.0);
        much = line(on.x, 0.16 + 0.70 * (1.0 - part) * (1.0 - part)) * (1.0 - smoothstep(0.60, 1.0, part)) * (1.0 - age * age) * 0.55;
    }
    gl_FragColor = vec4(tint.rgb, 0.45) * (much * tint.a);
}
)";

// Fine water in the air over the ground, where much rain is thrown up. It drifts with the wind and shines in the light of a lamp.
constexpr const char* kMistVertex = R"(
attribute vec2 in_Position;
uniform mat4 gm_Matrices[5];
uniform float Height;   // over the floor
uniform vec3 From;      // the row in which it begins. Or a column beside which it is everywhere, and to which side of that
uniform float Time;
varying vec4 at;        // two places in the patches of mist, which the wind moves
varying vec4 colour;    // where it is thick
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, Height, 1.0);
    vec2 way = kDownwind * Time;
    at = vec4((in_Position - way * 0.9) / vec2(260.0, 120.0), (in_Position - way * 1.7) / vec2(110.0, 64.0));
    vec3 light = limited(dull_light(vec3(in_Position, Height + 2.0), vec3(0.0, 0.0, 1.0), 1.0, 1.0, 1.0));
    // Gusts are much wider than the cells between the corners.
    colour = vec4(shoulder(light * vec3(0.66, 0.74, 0.80)) * 0.8, 1.0) * (0.36 * downpour(in_Position, Time) * smoothstep(0.0, 40.0, max(in_Position.y - From.x, (in_Position.x - From.y) * From.z)));
}
)";
constexpr const char* kMistFragment = R"(
varying vec4 at;
varying vec4 colour;
uniform sampler2D Noise;
void main() {
    float thick = 0.6 * texture2D(Noise, at.xy).r + 0.4 * texture2D(Noise, at.zw).g;
    gl_FragColor = colour * smoothstep(0.42, 0.74, thick);
}
)";

}  // namespace beyond
