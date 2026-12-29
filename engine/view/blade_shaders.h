// How shaders show whatever has points: the blades in a floor, blocks with spikes and rollers (Matter::kBlade).
//
// Who plays has to see them from the other end of the room. The game draws them nearly white on black, and that is what they are here: polished steel
// in which one sees the whole room and not the light of one lamp. So it takes on neither the tone of an area nor the colour of any light, and in the
// dusk it is still bright. The paint of a roller is never darker than the game's either, but stands in the light of its room. Where the game is dark
// all of them are as dark as there, because its pictures are.
#pragma once

namespace beyond {

constexpr const char* kPolished = R"(
bool is_steel(vec4 family) { return family.x < 0.0; }
// So much more or less of its colour one sees in this light. What is white gleams the more, the darker the room is around it.
float on_steel(vec3 light, vec3 colour) {
    float grey = dot(light, vec3(0.30, 0.59, 0.11));
    return clamp(grey, 0.92, 1.15) + 0.28 * smoothstep(0.50, 0.85, colour.g) * (1.0 - smoothstep(0.35, 1.0, grey));
}
#ifndef RELIEF_FLOOR
// Paint on something round: its own colour above and on its left, dark red on the other side, and one light line along it.
vec3 on_paint(vec3 colour, vec3 normal, vec3 light, float open) {
    float turned = clamp(1.30 * dot(normal, vec3(-0.46, -0.40, 0.79)) - 0.08, 0.0, 1.0), grey = dot(light, vec3(0.30, 0.59, 0.11));
    float line = max(max(dot(normal, vec3(0.0, -0.42, 0.907)), dot(normal, vec3(-0.50, 0.0, 0.866))), 0.0);
    line *= line;
    line *= line;
    line *= line;
    line *= line;
    line *= line;
    vec3 shade = mix(vec3(0.58, 0.30, 0.12), vec3(1.10, 0.98, 0.85), turned) * mix(vec3(1.0), light / max(grey, 0.05), 0.35);
    return colour * shade * (clamp(grey, 1.0, 1.15) * (0.40 + 0.60 * open)) + vec3(0.18, 0.18, 0.28) * (line * open);
}
// A side of a body. It is light from above, from the left and from us, wherever the lamps of the room are, and edges between two sides flash.
vec3 steel(vec3 colour, vec3 normal, vec3 light, float open) {
    // Paint is what has much more red than blue, and not only where there is light. Or a roller would change its colour in one step on its way out of the dark.
    if (colour.r - colour.b > max(0.5 * colour.r, 0.04)) return on_paint(colour, normal, light, open);
    float turned = max(dot(normal, vec3(-0.43, 0.50, 0.75)), 0.0), flash = max(dot(normal, vec3(-0.26, 0.62, 0.74)), 0.0);
    flash *= flash;
    flash *= flash;
    flash *= flash;
    // White sides stay white wherever they turn. What is dark or painted shows by its shades how round it is.
    vec2 turns = mix(vec2(0.30, 0.56) + 0.10 * smoothstep(0.40, 0.70, colour.r), vec2(0.62, 0.54), smoothstep(0.35, 0.75, colour.b));
    float bright = max(colour.r, max(colour.g, colour.b));
    colour *= vec3(0.97, 1.0, 1.04) * ((turns.x + turns.y * turned) * on_steel(light, colour) * (0.40 + 0.60 * open));
    return min(colour, 1.2) + (1.0 - 0.5 * min(colour, 1.0)) * (0.36 * flash * flash * bright * open);
}
#endif
)";

// An upright blade that turns its broad side to us, on a quad that is a little larger (ReliefBuilder::add_blades). `drawn` is the pixel that has the
// colour of its steel, right above its foot, and shade.y how far up on the quad this is. Its left half is in the light and its right half is not, but
// for the point, where both are. Beside it lies a thin line of shade.
constexpr const char* kBladeInFloor = R"(
vec4 blade(vec3 light) {
    vec4 pixel = flat_at(its_pixel());
    float up = shade.y * BLADE_QUAD, part = clamp(up / BLADE_HIGH, 0.0, 1.0), aside = world.x - drawn.x;
    // Like the head of a spear: it is widest a little above its foot, and its edges run to the point almost straight.
    float far = clamp(part * 1.25 - 0.25, 0.0, 1.0), wide = (1.32 - 1.24 * far + 0.36 * far * (1.0 - far)) * (0.66 + 0.34 * min(part * 5.0, 1.0));
    vec2 soft = vec2(1.0, 1.8) / Canvas.zw;  // a pixel of the target
    // Its edge in the middle is nearer to us than its sides, so it ends a little lower.
    float inside = clamp((wide - abs(aside)) / soft.x + 0.5, 0.0, 1.0) * clamp((BLADE_HIGH - up) / soft.y + 0.5, 0.0, 1.0) * clamp((up - 0.7 * abs(aside)) / soft.y + 0.5, 0.0, 1.0);
    float beside = clamp((wide + 0.40 - abs(aside - 0.15)) / (soft.x + 0.25) + 0.5, 0.0, 1.0) * clamp((BLADE_HIGH + 0.5 - up) / (soft.y + 0.5) + 0.5, 0.0, 1.0);
    float turned = clamp((aside - 0.05) / soft.x + 0.5, 0.0, 1.0) * (1.0 - smoothstep(0.60, 0.92, part));
    vec3 lit = min(pixel.rgb * vec3(0.97, 1.0, 1.04) * (mix(1.12, 0.60, turned) * mix(0.60, 1.0, smoothstep(0.0, 0.5, part)) * on_steel(light, pixel.rgb)), 1.2);
    // What glints on its point is wider than that.
    vec2 off = vec2(aside, (up - BLADE_HIGH * 0.94) * 0.56);
    float glint = exp(dot(off * off, vec2(-5.0, -2.2))) * pixel.g;
    return vec4((lit * inside + (1.0 - 0.6 * inside) * 0.62 * glint) * 0.8, max(inside, 0.75 * beside));
}
)";

}  // namespace beyond
