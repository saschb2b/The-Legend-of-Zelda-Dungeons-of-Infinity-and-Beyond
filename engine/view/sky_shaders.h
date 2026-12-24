// The shaders of what lies behind the title's place (backdrop.h), and of the light on its water (vista.h).
#pragma once

namespace beyond {

// The night, brighter towards the horizon and around the moon.
constexpr const char* kNightFragment = R"(
varying vec2 place;
uniform vec4 Moon;      // where it is in the picture, 1 / how far its light reaches in heights of the picture, and how much of it comes through
uniform vec4 High;      // the colour above, and the row of the horizon
uniform vec4 Low;       // and there, and how much wider than high the picture is
uniform vec4 Stars;     // pixels of the game across and down, the time, and how bright they are
uniform vec3 Glow;      // the moon's colour
uniform vec3 Shift;     // how far the sky has moved since the camera left its home, and how large the smallest stars are
#ifndef SMALL
uniform sampler2D Noise;
#endif
void main() {
    float down = min(place.y / High.a, 1.0);
    vec3 colour = mix(High.rgb, Low.rgb, down * down);
    float near = exp(-length((place - Moon.xy) * vec2(Low.a, 1.0)) * Moon.z);
    colour += Glow * ((0.55 * near + 0.45 * near * near * near) * Moon.w);
#ifndef SMALL
    // In every other square of six pixels stands a star, most of them small.
    vec2 at = (place * Stars.xy - Shift.xy) / 6.0, square = floor(at);
    float chance = texture2D(Noise, (square + 0.5) / 256.0).a;
    vec4 own = fract(chance * vec4(61.7, 97.3, 151.9, 211.1));
    float bright = own.z * own.z * own.z, far = length(at - square - 0.2 - 0.6 * own.xy) * 6.0;
    float star = smoothstep(1.0, 0.15, far / (Shift.z + 0.75 * bright)) * (0.22 + 0.78 * bright) + 0.16 * bright * exp(-far * 1.6);
    star *= step(0.5, chance) * (0.82 + 0.18 * sin(Stars.z * 0.05 + own.w * 60.0));
    colour += vec3(0.62, 0.74, 0.95) * (star * Stars.w * (1.0 - smoothstep(0.35, 0.95, down)));
#endif
    gl_FragColor = vec4(colour * 0.8, 1.0);
}
)";

// Lies between what is far away. Below it is thick, above it ends in rags.
constexpr const char* kMistFragment = R"(
varying vec2 place;
uniform vec4 Shine;     // its colour, and how much of it there is
uniform vec4 Drift;     // the first place in the noise, how much of that is seen across, and how it changes by itself
#ifndef SMALL
uniform sampler2D Noise;
#endif
void main() {
    float thick = smoothstep(0.0, 0.62, place.y) * (1.0 - 0.75 * smoothstep(0.80, 1.0, place.y));
#ifndef SMALL
    vec2 at = Drift.xy + vec2(place.x * Drift.z, place.y * 0.16);
    float rags = 0.6 * texture2D(Noise, at).r + 0.4 * texture2D(Noise, at * vec2(1.9, 2.3) + vec2(-Drift.w, Drift.w)).g;
    thick *= smoothstep(0.10, 0.75, rags + 0.35 * place.y);
#else
    thick *= 0.8;
#endif
    float much = thick * Shine.a;
    gl_FragColor = vec4(Shine.rgb * (0.8 * much), much);
}
)";

// Clouds, mountains and woods: red is how much of the moon's light falls on a pixel, green how bright it is by itself. Clouds that BREAK
// do so around the moon first and in rags, and those before it shine where they are thin.
constexpr const char* kDistantFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform vec3 Own, Lit;
uniform vec4 Haze;      // what lies before it, and how much of that
uniform float There;
#ifdef BREAK
uniform sampler2D Noise;
uniform vec2 Size;      // of the picture in pixels of the game
uniform vec4 Gap;       // where the moon is in it, how far they have broken up, and how far they have travelled
#endif
void main() {
    vec4 pixel = texture2D(gm_BaseTexture, place);
    vec3 colour = mix(Own * pixel.g + Lit * pixel.r, Haze.rgb * pixel.a, Haze.a);
#ifdef BREAK
    // Measured from the moon, so that one sees nothing where the picture begins again.
    vec2 away = place * Size - Gap.xy, at = away + vec2(Gap.w, 0.0);
    float thick = 0.62 * texture2D(Noise, at * vec2(0.0070, 0.0125)).r + 0.38 * texture2D(Noise, at * vec2(0.021, 0.034)).g;
    thick += length(away * vec2(0.0030, 0.0042)) - Gap.z;
    float left = smoothstep(0.0, 0.32, thick);
    colour = (colour + Lit * (pixel.a * 0.75 * (1.0 - left) * exp(-0.012 * length(away)))) * left;
    pixel.a *= left;
#endif
    gl_FragColor = vec4(colour * 0.8, pixel.a) * There;
}
)";

// Fire over dark water: dashes of light, one below the other, that never stand still. Beside them the waves throw back something of the
// wall that the fire shines on.
constexpr const char* kGleamVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 on;        // from its middle and from its first row, and the place
varying vec4 shine;     // and whether there is a wall
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    on = vec4(in_TextureCoord, in_Position.xy);
    shine = in_Colour;
}
)";
constexpr const char* kGleamFragment = R"(
varying vec4 on;
varying vec4 shine;
uniform vec2 Time;      // and how strong all of it is
void main() {
    // Waves lie closer to each other further away. Each is a little crooked.
    float down = on.y, high = on.w * 0.5 + 0.35 * sin(on.z * 0.21 + on.w * 0.4 + Time.x * 0.031), row = floor(high), part = high - row;
    float sway = sin(row * 2.7 + Time.x * 0.071) + sin(row * 1.3 - Time.x * 0.047 + 2.0);
    float wide = (3.0 + down * 9.0) * (0.42 + 0.29 * sin(row * 4.1 + Time.x * 0.063) + 0.29 * sin(row * 7.7 - Time.x * 0.093));
    float aside = abs(on.x - sway * (0.6 + 2.2 * down)), crest = part * (1.0 - part) * 4.0;
    // Pointed at both ends
    float dash = smoothstep(0.0, 0.5, crest - aside / max(wide, 0.5)), core = smoothstep(0.0, 0.5, crest - aside / max(wide * 0.45, 0.3));
    float much = (0.55 * dash + 0.75 * core) * (1.0 - down * down) * smoothstep(0.0, 0.10, down);
    much += 0.20 * exp(-aside * aside / 90.0) * (1.0 - down);
    // Those that the wall lights are longer and lie beside each other.
    float broad = on.w * 0.34 + 0.32 * sin(on.z * 0.11 - Time.x * 0.019), line = floor(broad), along = on.z / 26.0 + line * 0.618 + sin(line * 2.1 + Time.x * 0.013) * 0.25;
    float swell = broad - line, far = abs(fract(along) - 0.5) * 2.0, kept = 0.75 + 0.45 * sin(floor(along) * 5.3 + line * 3.7 + Time.x * 0.029);
    float wave = smoothstep(-0.10, 0.75, swell * (1.0 - swell) * 4.0 - far / max(kept, 0.2));
    much += (0.07 + 0.20 * wave) * shine.a * exp(-on.x * on.x / 800.0) * (1.0 - down * down);
    gl_FragColor = vec4(shine.rgb * (much * Time.y), 0.0);
}
)";

}  // namespace beyond
