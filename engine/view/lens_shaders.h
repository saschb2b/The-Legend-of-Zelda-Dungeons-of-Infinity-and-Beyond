// The shaders for what happens to the finished scene.
#pragma once

namespace beyond {

// What a blur reads: a picture as it is,
constexpr const char* kReadPlain = R"(
uniform sampler2D gm_BaseTexture;
vec4 read(vec2 at) { return texture2D(gm_BaseTexture, at); }
)";
// the scene, and in alpha how much shines there,
constexpr const char* kReadScene = R"(
uniform sampler2D gm_BaseTexture;
vec4 read(vec2 at) {
    vec3 colour = texture2D(gm_BaseTexture, at).rgb;
    return vec4(colour, clamp((max(colour.r, max(colour.g, colour.b)) - 0.8) * 5.0, 0.0, 1.0));
}
)";
// or only what shines, in its colour.
constexpr const char* kReadGlow = R"(
uniform sampler2D gm_BaseTexture;
vec4 read(vec2 at) {
    vec4 colour = texture2D(gm_BaseTexture, at);
    return vec4(colour.rgb * (colour.a / max(max(colour.r, max(colour.g, colour.b)), 0.02)), 1.0);
}
)";
// One direction of a Gaussian blur with nine pixels in five samples, and one that is much wider.
constexpr const char* kBlur = R"(
varying vec2 place;
uniform vec2 Step;
vec4 spread() {
    vec4 sum = read(place) * 0.2270270;
    sum += (read(place + Step * 1.3846154) + read(place - Step * 1.3846154)) * 0.3162162;
    return sum + (read(place + Step * 3.2307692) + read(place - Step * 3.2307692)) * 0.0702703;
}
)";
constexpr const char* kWideBlur = R"(
varying vec2 place;
uniform vec2 Step;
vec4 spread() {
    vec4 sum = read(place) * 0.17 + (read(place + Step) + read(place - Step)) * 0.156;
    sum += (read(place + Step * 2.0) + read(place - Step * 2.0)) * 0.120;
    sum += (read(place + Step * 3.0) + read(place - Step * 3.0)) * 0.078;
    return sum + (read(place + Step * 4.0) + read(place - Step * 4.0)) * 0.043;
}
)";
constexpr const char* kBlurMain = "void main() { gl_FragColor = spread(); }\n";

// Everything that is in the air, on a small canvas: glow, the halos of the lamps and beams from above. Each only adds as much as is
// still missing to white. Alpha is how thick mist lies there, which is only seen where there is light.
constexpr const char* kAirMain = R"(
uniform vec4 HaloAt[8];     // the place in the picture, 1 / its size and its strength
uniform vec4 LampColour[8];
uniform vec4 Beams;         // colour and strength
uniform vec4 Drift;         // the corner of the picture in the room, in pictures, the time, and how strong the glow is
#ifdef FULL
uniform sampler2D Soft;
uniform vec4 Mist;          // colour and strength
#endif
float wave(float at) { return 0.5 + 0.5 * sin(at); }
void main() {
    vec3 glow = spread().rgb * Drift.w;
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a <= 0.0) continue;
        float near = max(1.0 - length((place - HaloAt[i].xy) * vec2(1.143, 1.0)) * HaloAt[i].z, 0.0);
        glow += LampColour[i].rgb * (near * near * near * HaloAt[i].w);
    }
    vec3 missing = exp(-glow);
    if (Beams.a > 0.0) {
        float slant = (place.x + Drift.x) * 2.2 - (place.y + Drift.y) * 1.1;
        float beam = 0.55 * smoothstep(0.35, 1.0, wave(slant * 6.2832 - 1.2 + 0.3 * sin(Drift.z * 0.004)));
        beam += 0.45 * smoothstep(0.45, 1.0, wave(slant * 15.1 + 0.8 + 0.4 * sin(Drift.z * 0.0057)));
        missing *= 1.0 - Beams.rgb * (beam * Beams.a * smoothstep(-0.05, 0.15, place.y) * (1.0 - smoothstep(0.25, 0.85, place.y)));
    }
    gl_FragColor = vec4(1.0 - missing, 0.0);
#ifdef FULL
    if (Mist.a > 0.0) {
        vec2 at = (place + Drift.xy) * vec2(1.143, 1.6);
        float drift = 0.62 * noise(at * 3.1 + Drift.z * vec2(0.0021, 0.0006)).r + 0.38 * noise(at * 7.3 - Drift.z * vec2(0.0017, -0.0009)).g;
        vec3 light = texture2D(Soft, place).rgb;
        float thick = Mist.a * smoothstep(0.38, 0.86, drift) * smoothstep(0.02, 0.25, max(light.r, max(light.g, light.b))) * (1.0 - 0.45 * smoothstep(0.0, 0.45, place.y));
        gl_FragColor += vec4((Mist.rgb * 0.9 + light * 0.5) * thick, thick);
    }
#endif
}
)";

// The rows that stay sharp, and how blurred another one is.
constexpr const char* kFocus = R"(
uniform vec4 Focus;     // the first and the last sharp row, the way to full blur, its strength
float blurred(float row) { return clamp(max(Focus.x - row, row - Focus.y) / Focus.z, 0.0, 1.0) * Focus.w; }
)";

// What changes so slowly over the picture that it is only worked out at the corners of some cells.
constexpr const char* kLensVertex = R"(
attribute vec2 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Look;
uniform vec4 Haze;
varying vec2 place;
varying vec2 slow;      // how much haze lies there, and how much light the corners keep
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
    vec2 edge = place - 0.5;
    slow = vec2((1.0 - smoothstep(0.0, 0.45, place.y)) * Haze.a, 1.0 - Look.y * smoothstep(0.12, 0.52, dot(edge, edge) * 1.15));
}
)";

// Warm light and cool shadow, and dark corners.
constexpr const char* kGrading = R"(
varying vec2 place;
varying vec2 slow;
uniform vec4 Look;      // glow, dark corners, saturation
uniform vec3 Darker;    // what dark colours are multiplied with, and how much more bright ones are
uniform vec3 Brighter;
vec3 graded(vec3 colour, float from, float to) {
    float grey = dot(colour, vec3(0.299, 0.587, 0.114));
    return mix(vec3(grey), colour, Look.z) * ((Darker + Brighter * smoothstep(from, to, grey)) * slow.y);
}
)";

// The lens of the smallest quality.
constexpr const char* kSmallLensMain = R"(
uniform sampler2D gm_BaseTexture;
uniform sampler2D Soft;
uniform sampler2D Wide;
void main() {
    vec3 sharp = texture2D(gm_BaseTexture, place).rgb;
    vec3 soft = texture2D(Soft, place).rgb;
    vec3 wide = texture2D(Wide, place).rgb;
    float blur = blurred(place.y);
    vec3 colour = mix(mix(sharp, soft, min(blur * 2.0, 1.0)), wide, max(blur * 2.0 - 1.0, 0.0));
    colour = 1.0 - (1.0 - colour) * (1.0 - max(wide - 0.45, 0.0) * Look.x);
    gl_FragColor = vec4(graded(colour, 0.1, 0.75), 1.0);
}
)";

constexpr const char* kLensMain = R"(
uniform sampler2D gm_BaseTexture;  // alpha is the row in which something stands
uniform sampler2D Soft;
uniform sampler2D Air;
uniform sampler2D Noise;
uniform vec4 Haze;                 // its colour at the far end
void main() {
    vec4 scene = texture2D(gm_BaseTexture, place);
    vec3 colour = mix(scene.rgb, texture2D(Soft, place).rgb, min(blurred(scene.a) * 2.0, 1.0)) * 1.25;
    colour = min(mix(colour, Haze.rgb, slow.x), 1.0);
    vec4 air = texture2D(Air, place);
    colour *= 1.0 - air.a;
    colour += air.rgb * (1.0 - colour);
    // A little noise against rings on plain floors.
    gl_FragColor = vec4(graded(colour, 0.05, 0.6) + (texture2D(Noise, gl_FragCoord.xy / 64.0).r - 0.5) * 0.007, 1.0);
}
)";

}  // namespace beyond
