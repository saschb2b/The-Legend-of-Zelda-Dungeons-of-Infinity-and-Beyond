// Stone in the shaders: what a mason has left on it, and all about the stones of a wall that is finer than their faces.
#pragma once

namespace beyond {

// That of plain bodies and of walls (made_pictures.h). `at` counts the pixels of the game to the right and up. How it falls there, how much lighter
// it is, and how far its edges have chipped.
constexpr const char* kWorkedStone = R"(
vec4 worked_stone(vec2 at) {
    vec4 stone = pattern_at(at / 64.0, 3.0);
    return vec4((stone.rg * 2.0 - 1.0) * 1.6, stone.b - 0.5, stone.a);
}
)";

// Where on its stone a place of a wall is (WallCourses::kPlain): from 0 to 1 along it, pixels above its upper edge or behind that, pixels to the
// next joint, and to the next edge.
constexpr const char* kOnStone = R"(
uniform vec2 Laid;  // 1, 1: something is at the foot of every stone, not on its ledge, and small ones are pebbles, not bricks
float dome = 1.0;   // how much light a pebble has there: it falls away on all sides
vec4 on_stone(bool crown) {
    vec2 on = (fract(drawn.xy) - 0.04) / 0.92;
    float side = (0.5 - abs(on.x - 0.5)) * 16.0;
    // A brick that lies on the wall around a lower floor (wall_tops.cpp) has a joint and an edge on all of its sides.
    if (shade.y > 0.53 && shade.y < 0.71) {
        if (Laid.y > 0.5) {
            // Two pebbles lie in its place, the first one as long as it likes.
            float first = 4.5 + 7.0 * fract(floor(shade.y * 255.0 + 0.5) * 0.618), along = on.x * 16.0;
            vec2 from = vec2(along < first ? 0.0 : first, 0.0), reach = vec2(along < first ? first : 16.0 - first, 8.0) * 0.5;
            vec2 way = abs(vec2(along, on.y * 8.0) - from - reach) - reach + min(reach.x, 4.0);
            side = min(reach.x, 4.0) - length(max(way, 0.0)) - min(max(way.x, way.y), 0.0);
            dome = 0.66 + 0.34 * smoothstep(0.0, 3.0, side);
            return vec4(on.x, on.y * 8.0, side + 0.8, 9.0);
        }
        side = min(side, (0.5 - abs(on.y - 0.5)) * 8.0);
        return vec4(on.x, on.y * 8.0, side, max(side - 1.0, 0.0));
    }
    float up = on.y * 2.0 - 1.0, ledge = crown ? 19.0 : 4.0, over = up < 0.0 ? up * 10.0 : up * ledge;
    return vec4(on.x, over, min(side, min((up + 1.0) * 10.0, (1.0 - up) * ledge)), abs(over));
}
vec2 its_pixel() { return floor(drawn.xy) + 0.5 + at.xy - drawn.xy; }
)";

// The game draws the cliffs of the village light on all sides. So those that turn their back to the late sun have what the warm ground throws back.
constexpr const char* kShadeOfCliffs = R"(
uniform float Crag;   // how light it is where no mason has laid it (crags.h), and 0 for stones
vec3 in_its_shade(vec3 normal) { return Crag > 1.2 ? mix(vec3(1.0), vec3(1.80, 1.38, 0.92), smoothstep(0.1, 0.8, normal.x)) : vec3(1.0); }
)";

// The joints are deep and not straight, edges have chipped, and here and there something grows or lies.
constexpr const char* kStoneOfWall = R"(
uniform vec4 Growth;  // its colour against that of the stones, and how much there is
uniform float Rough;  // 1 as from the quarry, 0 smooth
const float kLying = 1.12;  // so light is at most what lies on top, where the sun falls on it
// How the stone falls to the right and down
vec2 work_stone(bool crown, float uneven, inout vec3 colour, inout vec3 normal, inout float open) {
    vec4 on = on_stone(crown);
    // Every stone has marks of its own. Over a course without joints they go on (StoneCut::seamless). The upper half of a pebble is longer than
    // the ledge of a block. A crag knows only how far its joints are, and its boulders have marks of their own, too.
    float longer = Laid.y > 0.5 && !crown && on.y > 0.0 ? 2.0 : 1.0;
    vec4 worked = worked_stone((Crag > 0.5 || shade.y > 0.998 ? vec2(world.x + world.y, world.z + 0.6 * (world.y - world.x)) : vec2(on.x * 16.0, on.y * longer)) + floor(shade.y * 255.0 + 0.5) * vec2(23.7, 38.9));
    worked.w *= 0.15 + 0.85 * Rough;
    float gap = on.z - worked.w * 1.1 * Rough, deep = 1.0 - smoothstep(-0.1, 0.5 + 0.4 * Rough, gap), edge = on.w;
    float bite = smoothstep(0.0, 0.45, worked.w * 3.2 - 0.9 - edge) * (1.0 - deep), worn = (1.0 - smoothstep(0.2, 1.6, edge)) * (1.0 - bite);
    float rough = min(uneven, 1.2) * Rough;
    if (Crag > 0.5) {
        colour *= in_its_shade(normal) * (crown ? min(Crag, kLying) : Crag);
        rough *= 0.65;  // its faces are drawn smooth
    }
    colour *= (1.0 + 1.35 * rough * worked.z) * (1.0 - 0.68 * deep) * (1.0 + 0.24 * worn + 0.12 * bite) * dome;
    float grey = dot(colour, vec3(0.3, 0.6, 0.1)), damp = sin(world.x * 0.13 + 1.7 * sin(world.y * 0.11 + world.z * 0.09)) * sin(world.y * 0.17 - world.z * 0.12 + 1.3 * sin(world.x * 0.08));
    float level = mix(smoothstep(-1.0, 1.0, on.y), 1.0 - smoothstep(-9.0, -3.0, on.y), Laid.x), grown = smoothstep(0.30, 0.65, 0.45 * damp + 0.40 * level + 0.45 * (1.0 - smoothstep(0.0, 2.6, gap)) + 0.35 * worked.w);
    grown *= Growth.a * (1.0 - 0.6 * deep);
    colour = mix(colour, Growth.rgb * (grey * (1.0 + 0.8 * worked.z)), grown);
    open *= 1.0 - 0.4 * deep;
    vec2 fall = worked.xy * (0.85 * rough * (1.0 - deep) * (1.0 - 0.5 * grown));
    vec2 slope = normal.z < 0.75 && abs(normal.x) > abs(normal.y) ? vec2(normal.x > 0.0 ? -fall.y : fall.y, fall.x) : vec2(fall.x, normal.y < 0.0 ? fall.y : -fall.y);
    normal = normalize(normal + vec3(0.0, 0.0, 0.8 * bite));
    return slope;
}
)";
// Of all that the lighter qualities have the joints and the lighter edges.
constexpr const char* kStoneOfWallPlain = R"(
uniform float Rough;
uniform float Crag;
const float kLying = 1.12;
float worked_stone(bool crown) {
    vec4 on = on_stone(crown);
    // Slow and uneven waves along a joint: what comes back at every pixel would look like the teeth of a saw.
    float chipped = (0.5 + 0.27 * sin(on.y * 0.9 + 1.6 * sin(on.y * 0.43 + shade.y * 500.0) + shade.y * 900.0) + 0.23 * sin(on.x * 13.0 + 1.6 * sin(on.x * 7.0) + shade.y * 1700.0)) * Rough;
    return (0.36 + 0.64 * smoothstep(-0.1, 0.5 + 0.4 * Rough, on.z - 0.8 * chipped)) * (1.0 + 0.22 * (1.0 - smoothstep(0.2, 1.6, on.w))) * dome * clamp(Crag, 1.0, crown ? kLying : 2.0);
}
)";

}  // namespace beyond
