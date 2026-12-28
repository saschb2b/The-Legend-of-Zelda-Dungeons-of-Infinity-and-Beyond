// The soot on a wall (wall_soot.h). What is drawn there already is multiplied with it, so it lies in the light of its wall and shows its stones.
#pragma once

namespace beyond {

constexpr const char* kSootVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 place;     // from the middle of the fire, in parts of how far it reached: along the wall, and away from there
varying vec3 stain;     // how much of it is there, whether a blast threw it, and what tells it from others
varying vec3 world;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 1.0);
    place = in_TextureCoord;
    stain = in_Colour.rgb;
    world = in_Position;
}
)";

// A blast throws it in rays, and from a fire it rises in tongues, which are black up to their edge.
constexpr const char* kSootFragment = R"(
varying vec2 place;
varying vec3 stain;
varying vec3 world;
// It opens with its wall (kFloorStays).
#define CAN_OPEN (world.z > Opens.y + 0.5 && dot(world.xy, Beyond.xy) < Beyond.z + (abs(dot(world.xy, abs(Beyond.yx)) - Within.x) < Within.y ? 12.0 : 0.0))
uniform sampler2D Noise;
uniform float Takes;    // of the light at most
void main() {
    float far = max(length(place), 0.05);
    vec2 ray = place / far * 0.17 + vec2(0.0, far * 0.015), tongue = vec2(place.x * 0.21, place.y * 0.055);
    float rough = texture2D(Noise, mix(tongue, ray, stain.y) + stain.z * vec2(1.0, 1.7)).r;
    vec2 fine = texture2D(Noise, place * vec2(0.62, 0.40) + stain.z * vec2(1.0, 0.7)).rg;
    vec4 kind = mix(vec4(1.2, 0.45, 0.60, 0.55), vec4(1.7, 0.32, 0.45, 0.80), stain.y);
    float reach = max(1.0 + kind.x * (rough - 0.5) + 0.25 * (fine.g - 0.5), 0.3);
    float part = clamp((far / reach - kind.y) / (0.95 - kind.y), 0.0, 1.0);
    float soot = Takes * stain.x * (1.0 - part * part * (3.0 - 2.0 * part)) * (kind.z + kind.w * fine.r);
    gl_FragColor = vec4(1.0 - soot * vec3(0.90, 0.95, 1.0), 1.0);
}
)";

}  // namespace beyond
