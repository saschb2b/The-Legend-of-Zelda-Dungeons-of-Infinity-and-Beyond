// The shaders of what lies out of reach behind the wall of the title's place (heights.h). What far_builder.h has worked out for every
// corner of the castle only gets its colours here, so ten thousand stones cost one read for a pixel. As everywhere the canvas holds four
// fifths of a colour.
#pragma once

namespace beyond {

// The clouds of the storm and of all banks, painted once: how thick they are, how light from above falls on them, and their broad shapes alone. The
// picture goes on past its edges.
constexpr const char* kCloudsFragment = R"(
varying vec2 place;
uniform sampler2D Noise;
void main() {
    float broad = texture2D(Noise, place).r, small = texture2D(Noise, place * vec2(3.0, 2.0)).g, beside = texture2D(Noise, place + vec2(0.018, -0.050)).r;
    gl_FragColor = vec4(broad * 0.66 + small * 0.34, 0.5 + broad - beside, broad, 1.0);
}
)";

// The storm above the castle, by the way in which one looks. It goes on below the horizon, for whoever is up among the clouds.
constexpr const char* kStormFragment = R"(
varying vec2 place;
uniform vec4 Ray;       // how far the picture reaches across and down at the distance 1, and the sine and cosine of the camera's tilt
uniform vec4 Low, High; // the colours at the horizon and above, and how high above the horizon each of them is
uniform vec4 Cloud;     // the colour of clouds, and how much one sees of them
uniform vec4 Strike;    // where lightning is, how strong, and 1 / how far it shines
uniform vec3 Glow;      // its colour
uniform float Mark;     // the row for the lens
uniform vec2 Drift;     // how far the wind has driven the clouds
#ifndef SMALL
uniform sampler2D Clouds;
#endif
void main() {
    vec2 at = (place * 2.0 - 1.0) * Ray.xy;
    // As on a wall that stands at the distance 1 in the north
    vec2 sky = vec2(at.x, -Ray.w - at.y * Ray.z) / max(Ray.z - at.y * Ray.w, 0.05);
    vec3 colour = mix(Low.rgb, High.rgb, smoothstep(Low.a, High.a, sky.y));
    float thick = 0.5;
#ifndef SMALL
    vec4 cloud = texture2D(Clouds, sky * vec2(0.62, 1.75) + Drift);
    thick = smoothstep(0.36, 0.72, cloud.r);
    // A little light falls on them from above.
    colour = mix(colour, Cloud.rgb * max(2.2 * cloud.g - 0.1, 0.3), thick * Cloud.a);
#endif
    float near = exp(-length((sky - Strike.xy) * vec2(1.0, 1.5)) * Strike.w);
    colour += Glow * (Strike.z * near * (0.45 + 0.75 * thick));
    gl_FragColor = vec4(colour * 0.8, Mark);
}
)";

// The whole number before the point of the first texture coordinate says what it is: FarBuilder::Kind.
constexpr const char* kHeightsVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Air;       // how thick it is before the first towers, how much thicker it gets, how much of it lies on the ground, 1 / how high
uniform vec3 Moon, Around, Haze;
uniform vec3 EyeAt;     // in the measure of the castle
uniform vec2 Moves;     // the time, and how bright the windows are
uniform float Fires[16];  // how strong lights are at this moment. Each burns as one of these does, or every corner of the castle would have to find that out
uniform vec4 Name;      // the middle of our logo in parts of the picture, and 1 / half its size
uniform vec2 Ends;      // from which height on towers are lost in the clouds, and 1 / so much further up nothing is left of them
varying vec2 at;
varying vec3 shed;      // the light on it, as much of it as the air lets through
varying vec4 air;       // the light of the air before it, and whether it is there
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    float kind = floor(in_TextureCoord.x), own = in_Colour.a, there = 1.0;
    at = vec2(in_TextureCoord.x - kind, in_TextureCoord.y);
    float fog = 1.0 - exp(in_Position.y * Air.y - Air.x);
    fog += (1.0 - fog) * Air.z * exp(-max(in_Position.z, 0.0) * Air.w);
    if (kind < 0.5) {
        shed = Moon * in_Colour.r + Around * in_Colour.g;
    } else {
        // Now and then somebody puts out a light, or lights one.
        there = smoothstep(0.0, 0.01, abs(fract(Moves.x / 6400.0 + own * 7.3) - 0.5) - 0.09);
        // Right behind our logo nobody lights one: it would be read as a part of a letter.
        vec2 beside = abs(gl_Position.xy / gl_Position.w * 0.5 + 0.5 - Name.xy) * Name.zw;
        there *= smoothstep(1.05, 1.15, max(beside.x, beside.y));
        shed = vec3(Moves.y * Fires[int(fract(own * 15.9375 + 0.03125) * 16.0)]);
        fog *= 0.62;
    }
    there *= 1.0 - clamp((in_Position.z - Ends.x) * Ends.y, 0.0, 1.0);
    shed *= 0.8 * (1.0 - fog);
    // High over the horizon the sky is darker, and the air before a tower is never brighter than the sky behind it.
    float up = (in_Position.z - EyeAt.z) / max(EyeAt.y - in_Position.y, 1.0);
    air = vec4(Haze * (0.8 * fog * (1.0 - 0.62 * smoothstep(0.0, 0.20, up))), there);
}
)";
constexpr const char* kHeightsFragment = R"(
varying vec2 at;
varying vec3 shed;
varying vec4 air;
uniform sampler2D gm_BaseTexture;
void main() {
    vec4 pixel = texture2D(gm_BaseTexture, at);
    gl_FragColor = vec4(pixel.rgb * shed + pixel.a * air.rgb, pixel.a) * air.a;
}
)";

// A bank of clouds between two layers of towers: thick in its middle, with rags at both edges.
constexpr const char* kBankFragment = R"(
varying vec2 place;
uniform vec4 Shine;     // its colour, and how much of it there is
uniform vec4 Drift;     // the first place in the picture of the clouds, and how much of that is seen across and down
uniform vec2 Edges;     // how much of its height is an edge, above and below
#ifndef SMALL
uniform sampler2D Clouds;
#endif
void main() {
    float thick = smoothstep(0.0, Edges.x, place.y) * (1.0 - smoothstep(1.0 - Edges.y, 1.0, place.y));
    float light = 1.0;
#ifndef SMALL
    vec4 cloud = texture2D(Clouds, Drift.xy + place * Drift.zw);
    thick = smoothstep(0.50, 1.22, cloud.r + 0.74 * thick) * smoothstep(0.0, 0.22, thick);
    light = 0.86 + 0.34 * cloud.b;
#else
    thick *= 0.7;
#endif
    float much = thick * Shine.a;
    gl_FragColor = vec4(Shine.rgb * (0.8 * light * much), much);
}
)";

}  // namespace beyond
