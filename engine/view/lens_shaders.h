// The shaders for what happens to the finished scene.
#pragma once

namespace beyond {

// What a blur reads: a picture as it is,
constexpr const char* kReadPlain = R"(
uniform sampler2D gm_BaseTexture;  // for HDR also one with what is brighter than white
vec4 read(vec2 at) { return texture2D(gm_BaseTexture, at); }
)";
// the scene, and in alpha how much shines there: nothing that is merely lit gets so bright (kShoulder in shaders.h),
constexpr const char* kReadScene = R"(
uniform sampler2D gm_BaseTexture;
vec4 read(vec2 at) {
    vec4 scene = texture2D(gm_BaseTexture, at);
    vec3 colour = scene.rgb;
#ifdef HDR
    colour = clamp(colour, 0.0, 1.0);
#endif
    float shines = smoothstep(0.69, 0.80, max(colour.r, max(colour.g, colour.b)));
#ifdef FAR
    // The air belongs to each thing, so it has to be there before they are blurred. Otherwise the outline of what stands before it stays sharp.
    colour = mix(colour, Before.rgb * 0.8, Before.a * far(scene.a) * (1.0 - shines));  // The lens makes everything 1.25 times as bright.
#endif
    return vec4(colour, shines);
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
// For HDR: only what is brighter than white, and by how much, which is `Most` at most.
constexpr const char* kReadLight = R"(
uniform sampler2D gm_BaseTexture;
uniform float Most;
vec4 read(vec2 at) { return vec4(clamp(texture2D(gm_BaseTexture, at).rgb - 1.0, 0.0, Most), 1.0); }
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
// Everything that a pixel of a much smaller picture covers, so that nothing between the samples gets lost.
constexpr const char* kReduce = R"(
varying vec2 place;
uniform vec2 Step;      // a third of such a pixel
vec4 spread() {
    vec4 sum = vec4(0.0);
    for (int row = -1; row < 2; row++) {
        for (int column = -1; column < 2; column++) sum += read(place + vec2(float(column), float(row)) * Step);
    }
    return sum / 9.0;
}
)";
constexpr const char* kBlurMain = "void main() { gl_FragColor = spread(); }\n";

// Everything that is in the air, on a small canvas: glow, the halos of the lamps and beams from above. Each only adds as much as is
// still missing to white. Alpha is how thick mist lies there. All but the glow needs something bright behind it to be seen.
constexpr const char* kAirMain = R"(
uniform sampler2D Soft;
uniform vec4 HaloAt[8];     // the place in the picture, 1 / its size and its strength
uniform vec4 LampColour[8];
uniform vec4 Pillars[2];    // the columns that stand before a hall: their left and their right edge in the first row of the picture, and both in its last one
uniform float HasPillars;
uniform vec4 Beams;         // colour and strength
uniform vec4 Drift;         // the corner of the picture in the room, in pictures, the time, and how strong the glow is
uniform float Aspect;       // how much wider than high the picture is
#ifdef FULL
uniform sampler2D Noise;
uniform float Mist;
#endif
#ifdef AROUND
uniform sampler2D Depths;   // of the scene. There the alpha of a lamp's colour is the depth of the lamp.
// How much of it the eye sees past all that stands before it
float seen(vec2 at, float depth) {
    vec2 wide = vec2(0.008 / Aspect, 0.008);
    float sum = step(depth, texture2D(Depths, at).r) + step(depth, texture2D(Depths, at + wide).r) + step(depth, texture2D(Depths, at - wide).r);
    return (sum + step(depth, texture2D(Depths, at + vec2(wide.x, -wide.y)).r) + step(depth, texture2D(Depths, at + vec2(-wide.x, wide.y)).r)) * 0.2;
}
#endif
float wave(float at) { return 0.5 + 0.5 * sin(at); }
void main() {
    vec3 around = vec3(0.0);
    for (int i = 0; i < 8; i++) {
        if (LampColour[i].a <= 0.0) break;
        float near = max(1.0 - length((place - HaloAt[i].xy) * vec2(Aspect, 1.0)) * HaloAt[i].z, 0.0);
#ifdef AROUND
        if (near > 0.0) near *= sqrt(seen(HaloAt[i].xy, LampColour[i].a));
#endif
        around += LampColour[i].rgb * (near * near * near * HaloAt[i].w);
    }
    if (HasPillars > 0.0) {
        for (int i = 0; i < 2; i++) {
            vec2 edges = mix(Pillars[i].xy, Pillars[i].zw, place.y), inside = clamp(vec2(place.x - edges.x, edges.y - place.x) * 110.0 + 0.5, 0.0, 1.0);
            around *= 1.0 - inside.x * inside.y;
        }
    }
    vec3 glow = (Drift.w > 0.0 ? spread().rgb * Drift.w : vec3(0.0)) + around;
    vec3 missing = exp(-glow);
    float thick = 0.0;
#ifdef FULL
    if (Beams.a > 0.0 || Mist > 0.0) {
        vec3 behind = texture2D(Soft, place).rgb;
        float bright = max(behind.r, max(behind.g, behind.b));
        if (Beams.a > 0.0) {
            float slant = (place.x + Drift.x) * 2.2 - (place.y + Drift.y) * 1.1;
            float beam = 0.55 * smoothstep(0.35, 1.0, wave(slant * 6.2832 - 1.2 + 0.3 * sin(Drift.z * 0.004)));
            beam += 0.45 * smoothstep(0.45, 1.0, wave(slant * 15.1 + 0.8 + 0.4 * sin(Drift.z * 0.0057)));
            beam *= (0.25 + 0.75 * smoothstep(0.02, 0.13, bright)) * smoothstep(-0.05, 0.15, place.y) * (1.0 - smoothstep(0.25, 0.85, place.y));
            missing *= 1.0 - Beams.rgb * (beam * Beams.a);
        }
        if (Mist > 0.0) {
            vec2 at = (place + Drift.xy) * vec2(Aspect, 1.6);
            float drift = 0.62 * texture2D(Noise, at * 0.39 + Drift.z * vec2(0.00026, 0.00008)).r +
                          0.38 * texture2D(Noise, at * 0.91 - Drift.z * vec2(0.00021, -0.00011)).g;
            thick = Mist * smoothstep(0.38, 0.86, drift) * smoothstep(0.02, 0.20, bright) * (1.0 - 0.45 * smoothstep(0.0, 0.45, place.y));
        }
    }
#else
    if (Beams.a > 0.0) {
        vec3 behind = texture2D(Soft, place).rgb;
        float bright = max(behind.r, max(behind.g, behind.b));
        float slant = (place.x + Drift.x) * 2.2 - (place.y + Drift.y) * 1.1;
        float beam = 0.55 * smoothstep(0.35, 1.0, wave(slant * 6.2832 - 1.2 + 0.3 * sin(Drift.z * 0.004)));
        beam += 0.45 * smoothstep(0.45, 1.0, wave(slant * 15.1 + 0.8 + 0.4 * sin(Drift.z * 0.0057)));
        beam *= (0.25 + 0.75 * smoothstep(0.02, 0.13, bright)) * smoothstep(-0.05, 0.15, place.y) * (1.0 - smoothstep(0.25, 0.85, place.y));
        missing *= 1.0 - Beams.rgb * (beam * Beams.a);
    }
#endif
    gl_FragColor = vec4(1.0 - missing, thick);
}
)";

// A finished picture with few pixels, larger.
constexpr const char* kEnlargedFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
void main() { gl_FragColor = texture2D(gm_BaseTexture, sharp_at(place / Canvas.xy, Canvas.zw) * Canvas.xy); }  // for HDR with what is brighter than white
)";

// For a camera that looks far over the land (valley.h): how much of the light of the air lies before what stands in this row.
constexpr const char* kFarAway = R"(
uniform vec4 Rows;      // TiltedCamera::Rows
uniform vec4 Before;    // the light of the air before what is far away, and how much of it there is
uniform vec4 Clear;     // up to which row of the land there is none, and 1 / so many rows. Then the row of the picture in which the land begins, and
                        // 1 / so many up to the castle's wall
uniform vec2 Edge;      // the row of what lies behind the land and has air of its own, and 1 / so many up to that wall
float behind(float row) { return (row - Clear.z) * Clear.w; }
float far(float row) {
    float land = (Rows.y - row * Rows.w) / min(row * Rows.z - Rows.x, -0.01);
    return (1.0 - exp(min(land - Clear.x, 0.0) * Clear.y)) * clamp((row - Edge.x) * Edge.y, 0.0, 1.0);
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
uniform float Frame;    // Whoever looks along a way through trees sees the nearest ones as a dark frame at both sides of it.
varying vec2 place;
varying vec3 slow;      // how much haze lies there, how much light the corners keep, and how blurred a row of the picture is
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    place = in_TextureCoord;
    vec2 edge = place - 0.5;
    slow = vec3((1.0 - smoothstep(0.0, 0.45, place.y)) * Haze.a, 1.0 - Look.y * smoothstep(0.12, 0.52, dot(edge, edge) * 1.15), blurred(place.y));
    slow.y *= 1.0 - Frame * smoothstep(0.42, 1.0, place.y) * smoothstep(0.20, 0.62, abs(edge.x));
}
)";

// Warm light and cool shadow, and dark corners.
constexpr const char* kGrading = R"(
varying vec2 place;
varying vec3 slow;
uniform vec4 Look;      // glow, dark corners, saturation, and night
uniform vec3 Darker;    // what dark colours are multiplied with, and how much more bright ones are
uniform vec3 Brighter;
vec3 graded(vec3 colour, float from, float to) {
    float grey = dot(colour, vec3(0.299, 0.587, 0.114)), much = slow.y;
    if (Look.w > 0.0) {
        // At night eyes see few colours but those that a lamp lights, and the green of the meadow.
        float blind = Look.w * 0.60 * (1.0 - smoothstep(0.12, 0.70, grey)) * (1.0 - smoothstep(-0.02, 0.10, colour.r - colour.b));
        blind *= 1.0 - 0.75 * smoothstep(-0.30, 0.10, (colour.g - colour.b) / (grey + 0.01));
        colour = mix(colour, grey * vec3(0.50, 1.03, 1.28), blind);
        // They are used to the dark: only what is darkest gets lighter, so that it can still be read on a small screen in a bright room.
        float known = grey * slow.y * 10.0;
        much *= 1.0 + Look.w * 0.90 / (1.0 + known * known);
    }
    return mix(vec3(grey), colour, Look.z) * ((Darker + Brighter * smoothstep(from, to, grey)) * much);
}
#ifdef HDR
// The same for light that is brighter than white
vec3 graded_light(vec3 light) { return max(mix(vec3(dot(light, vec3(0.299, 0.587, 0.114))), light, Look.z), 0.0) * (Darker + Brighter) * slow.y; }
#endif
)";

constexpr const char* kLensMain = R"(
uniform sampler2D gm_BaseTexture;  // alpha is the row in which something stands
uniform sampler2D Soft;
uniform sampler2D Air;
uniform float Lift;
uniform vec4 Haze;                 // its colour at the far end
#ifdef HDR
uniform sampler2D Light;           // what is brighter than white, as blurred as Soft
uniform float Stroke;              // so much brighter everything is in lightning
uniform float Most;                // so far above white anything is
#endif
#ifdef STAGED
uniform sampler2D Softer;
#endif
#ifdef AROUND
uniform sampler2D Depths;          // of the scene
uniform vec2 ByDepth;              // TiltedCamera::Depths
uniform vec4 Range;                // how far away it begins to get soft, and 1 / the way until all of that is there. The same for the air
uniform vec4 Strikes[3];           // strikes.h: a place on the edge of the picture, how much shadow and how much light comes from there,
uniform float Struck;              // and how much wider than high the picture is, or 0 if there is none of that
#endif
void main() {
    vec2 at = place;
#ifdef STAGED
    at = seen_from(at);
#endif
    vec4 scene = texture2D(gm_BaseTexture, at), air = texture2D(Air, at);
#ifdef HDR
    // What the canvas of any other display cannot hold is taken away here and comes on top of the finished picture. So the rest is what it is there.
    vec3 light = clamp(scene.rgb - 1.0, 0.0, Most);
    scene.rgb = clamp(scene.rgb, 0.0, 1.0);
#endif
    float bare = 1.0;
#ifdef SMALL
    float blur = slow.z;
#else
#ifdef AROUND
    float depth = texture2D(Depths, at).r, there = ByDepth.x / (depth + ByDepth.y), is_land = 1.0 - step(0.99999, depth);  // or the sky
    float blur = clamp((there - Range.x) * Range.y, 0.0, 1.0) * Focus.w * is_land, airy = (1.0 - exp(min(Range.z - there, 0.0) * Range.w)) * Haze.a * is_land;
#else
    float blur = blurred(scene.a);
#endif
#ifdef STAGED
#ifndef AROUND
    // What is held up has the last row for itself. It is sharp, and what shines around it does not lie before its colours.
    float held = step(0.998, scene.a);
    blur *= 1.0 - held;
    bare = 1.0 - 0.85 * held;
#endif
#endif
#endif
#ifdef STAGED
    vec3 soft = texture2D(Soft, at).rgb;
#else
    // Where nothing is blurred and nothing glows it makes no difference.
    vec3 soft = scene.rgb;
    if (max(max(blur, air.a), max(air.r, max(air.g, air.b))) > 0.008) soft = texture2D(Soft, at).rgb;
#endif
    float softly = min(blur * 2.0, 1.0);
    vec3 colour = mix(scene.rgb, soft, softly) * 1.25;
#ifdef HDR
    if (blur > 0.0) light = mix(light, texture2D(Light, at).rgb, softly);
#endif
#ifdef STAGED
    if (Beside.x > 0.0 || Squares.w > 0.0) {
        float much = max(Beside.x * away * 2.0, falls * Gone.z);  // a large square has the colour of all that lies in it
        colour = mix(colour, soft * 1.25, min(much, 1.0));
        if (Beside.x > 0.5 && much > 1.0) colour = mix(colour, texture2D(Softer, at).rgb * 1.25, much - 1.0);
    }
#endif
    // The cold air of an area does not lie before the warm one around a flame.
    float cold = 1.0 - min(2.4 * max(air.r - air.b, 0.0), 0.85);
#ifndef AROUND
    float airy = slow.x;
#endif
    colour = mix(colour, Haze.rgb, airy * bare * cold);
#ifdef HDR
    light *= 1.0 - airy * bare * cold;
#endif
#ifdef FAR
    // What is blurred has that light already (kReadScene).
    float distant = Before.a * far(scene.a) * cold * (1.0 - softly);
    colour = mix(colour, Before.rgb, distant);
#ifdef HDR
    light *= 1.0 - distant;
#endif
    // Crowns before the light at the far end are dark shapes.
    float shape = smoothstep(1.1, 1.9, behind(scene.a)) * (1.0 - smoothstep(1.8, 5.0, behind(place.y)));
    air.rgb *= 1.0 - Before.a * 0.60 * (1.0 - softly) * max(shape, smoothstep(0.05, 0.14, scene.a - place.y));
#endif
#ifdef FULL
    colour = mix(colour, Haze.rgb * 0.9 + soft * 0.94, air.a * bare);
#ifdef HDR
    light *= 1.0 - air.a * bare;
#endif
#endif
    colour = min(colour, 1.0);
    // Before something bright its glow does not lie like a veil over what is dark, and least of all over the lines of a figure.
#ifdef FAR
    // Far away these are small, like the crack in the castle's wall between two torches.
    vec3 clear = mix(vec3(0.05, 0.40, 0.70), vec3(0.01, 0.12, 0.88), Before.a);
#else
    const vec3 clear = vec3(0.05, 0.40, 0.70);
#endif
    colour += air.rgb * bare * (1.0 - colour) * (1.0 - clear.z * smoothstep(clear.x, clear.y, dot(soft - colour, vec3(0.4))));
    colour = graded(colour, 0.05, 0.6);
    // Only what the game already shows. No light reaches a pixel that was black, and a lamp keeps its highlights.
    if (Lift > 0.0) {
        float visible = max(colour.r, max(colour.g, colour.b));
        float shade = 1.0 + 8.0 * visible;
        colour *= 1.0 + 3.0 * Lift * smoothstep(0.008, 0.030, visible) / (shade * shade);
    }
#ifdef FAR
    // Most of this picture is a forest at night, so its darkest places get a little lighter still.
    float known = dot(colour, vec3(2.4, 4.7, 0.9));
    colour *= 1.0 + 0.16 * Before.a / (1.0 + known * known);
#endif
#ifdef STAGED
    colour = staged(colour);
#endif
#ifdef AROUND
    if (Struck > 0.0) {
        for (int i = 0; i < 3; i++) {
            vec2 off = (place - Strikes[i].xy) * vec2(Struck, 1.0);
            float near = exp(-dot(off, off) * 15.0);
            colour = colour * mix(vec3(1.0), vec3(0.16, 0.18, 0.28), near * Strikes[i].z) + vec3(1.0, 0.50, 0.18) * (near * Strikes[i].w);
        }
    }
#endif
#ifndef SMALL
    // A little noise against rings on plain floors. With gl_FragCoord itself many chips would count in 16 bits, too coarse for it.
    vec2 pixel = gl_FragCoord.xy;
    colour += (fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5) * 0.007;
#endif
#ifdef HDR
    light = graded_light(light);
#ifdef STAGED
    light *= stays;
#endif
    colour = clamp(colour, 0.0, 1.0) * (1.0 + Stroke) + light * 1.25;
#endif
    gl_FragColor = vec4(colour, 1.0);
}
)";

}  // namespace beyond
