// Leaves, wood and blades in the lighter qualities for an eye that goes around the player (all_around.h). The pictures of plants that these qualities have else
// (plant_page_shaders.h) were painted from the south, and would be flat cards from here. So every leaf and every blade is there, as in the full qualities. But
// their light is that of their corners, and a pixel only finds its shape and what shines on it.
#pragma once

namespace beyond {

// After kPlantShape
constexpr const char* kPlantAround = R"(
varying vec3 heart;
varying vec3 shed;       // the light on it
varying vec3 toward;     // the way to the eye
uniform float There;
)";
// After kWood
constexpr const char* kPlantAroundMain = R"(
const vec3 kGrey = vec3(0.30, 0.59, 0.11);
vec3 shining_on(vec3 lit, vec3 bright, float gloss) { return lit + (1.0 - 0.5 * lit) * (1.0 - exp(-bright * (gloss * Strength.y))); }  // as finished()
void show_wood() {
    vec3 even = normalize(facing.xyz), eye = normalize(toward);
    float size = Canvas.z * 460.0 / length(toward), soaked = Night.z + Soaked.x;  // as in kWoodFull
    find_wood(even, eye, soaked, size, clamp((size - 0.9) * 3.0, 0.0, 1.0));
    if (whole < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    // Its corners know the light on even wood. Here it lies on every plate and in every furrow.
    float air = dot(Ambient, kGrey) * Strength.z, main = dot(Key, kGrey), sun = dot(reflect(-eye, grain), KeyShine);
    float level = air + main * max(dot(even, KeyFrom), 0.0), uneven = air * (0.62 + 0.62 * grain.z + 0.96 * max(even.z, 0.0)) + main * max(dot(grain, KeyFrom), 0.0);
    vec3 lit = shoulder(hue * shed * (cleft * uneven / max(level, 0.001))), bright = Key * ((narrow(sun, 22.0) + 2.2 * soaked * narrow(sun, 200.0)) * facing.w * cleft);
    gl_FragColor = shown(shining_on(lit, bright, polish), whole * There);
}
void main() {
    if (on.z > 0.95 && on.z < 1.55) {
        show_wood();
        return;
    }
    float there = clamp(inside() * tint.a * Canvas.z + 0.5, 0.0, 1.0);
    if (there < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 normal = normalize(facing.xyz), eye = normalize(toward);
    float far = smoothstep(50.0, 200.0, length(toward)), open = facing.w * shade, soaked = Night.z + Soaked.x, sun = dot(reflect(-eye, normal), KeyShine);
    // A leaf on edge right before the lens is not there (kPlantFullMain).
    there *= max(smoothstep(0.16, 0.44, abs(dot(eye, normal))), far);
    vec3 lit = mix(tint.rgb, heart, spot) * shed * (shade * mix(shade, 1.0, 0.2)), bright = Key * (narrow(sun, 26.0) * mix(open, 1.0, 0.2));
    float gloss = on.z < 0.5 ? 0.55 : on.z < 2.5 ? 0.0 : on.z < 5.5 ? 0.12 : on.z < 6.5 ? 0.45 : 0.20;
    if (soaked > 0.0 && on.z < 0.5) {
        // Wet ones have a second, small and hard light, and show the sky, most of it where one looks along the leaf.
        float along = 1.0 - max(dot(eye, normal), 0.0);
        bright += Key * (2.5 * soaked * narrow(sun, 240.0)) + Ambient * (0.8 * soaked * open * (0.08 + 1.1 * along * along));
        lit *= 1.0 - 0.22 * soaked * open;
    }
    gl_FragColor = shown(shining_on(shoulder(lit), bright * (0.3 + 0.7 * far), gloss * open), there * There);
}
)";

// After kMeadowCorner. The light is that of a card of the meadow (kPlantNetVertex).
constexpr const char* kMeadowAroundVertex = R"(
uniform vec3 Lean;       // what a pixel of height adds to the place of what stands like a card
uniform vec4 OnFloor;    // a place in the room times the last two plus the first two is its place on a canvas of both floors, from 0 to 1
uniform float Level;     // whether a floor is there, and not the top of a wall
varying vec4 on;         // those two of kMeadowCorner,
varying vec4 card;
varying vec3 shed;       // the light on it,
varying vec3 ground;     // its root on that canvas, and whether that knows its light,
varying vec3 moonlit;    // and what falls on it through the crowns, which it does not know
void main() {
    vec3 at = unfold(Lean), root = in_Position + vec3(at.x - in_Position.x, 0.0, 2.0), tint = vec3(1.0 + 0.20 * sheen * corner.y);
    gl_Position = gm_Matrices[4] * vec4(at, 1.0);
    on = spread;
    card = sizes;
    float open = in_Colour.g * Strength.z;
    ground = vec3(OnFloor.xy + root.xy * OnFloor.zw, Level * step(0.5, Strength.z));
    shed = tint * (2.5 * open);
    moonlit = vec3(0.0);
    if (Night.z > 0.0) {
        shed *= dappled_card(vec2(at.x, root.y), Key * open, open, corner.y, moonlit);
        moonlit *= tint * (1.4 * Strength.x);
    }
    if (ground.z > 0.5) return;
    leveled = 1.0;
    shed = tint * 1.25 * limited(dull_light(root, vec3(0.0, 0.30, 0.954), open, mix(open, 1.0, 0.4) * moonlight(root.xy), 0.35) + sun_on(root));
}
)";
// After kMeadowShape
constexpr const char* kMeadowAroundMain = R"(
varying vec3 shed;
varying vec3 ground;
varying vec3 moonlit;
uniform sampler2D Light; // on the floors
void main() {
    vec4 seen = drawn();
    if (seen.a < 0.004) {
        gl_FragColor = vec4(0.0);
        return;
    }
    vec3 much = shed;
    if (ground.z > 0.5) much = much * texture2D(Light, ground.xy).rgb + moonlit;
    much = mix(much, vec3(dot(much, vec3(0.30, 0.59, 0.11))), 0.8 * keeps);
    vec3 colour = toned(seen.rgb, vec3(1.0 - 0.75 * keeps, 1.0, 1.0));
    colour += (vec3(0.17, 0.24, 0.28) + colour * 0.5) * (glint * 0.5 * Rain);  // Wet blades show the sky.
    gl_FragColor = shown(shoulder(colour * (much * 0.8 + glows)), seen.a);
}
)";

}  // namespace beyond
