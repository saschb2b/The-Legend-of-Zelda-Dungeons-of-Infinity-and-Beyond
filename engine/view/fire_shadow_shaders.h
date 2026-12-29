// The shaders of the shadows that lamps throw behind who moves (fire_shadows.h).
#pragma once

namespace beyond {

// Between which heights there is something of somebody in each column of his picture: one row for everybody, in 64ths of 64 pixels, the upper one in red and the lower one in
// green. A foot that he lifts and the hem of his coat stand on the floor, or his shadow would be another one with each step. The corners carry the upper edge of his picture on the
// page of figures, how many rows it has there, and how many of these are one of the game.
constexpr const char* kOutlineFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;  // the page of figures
uniform vec3 Canvas;               // 1 / its size, and the height of a pixel that stands
void main() {
    const float kFeet = 5.0;
    float rows = tint.r * 255.0;
    vec2 ends = vec2(0.0, rows);
    for (int i = 0; i < 24; i++) {
        float up = (float(i) + 0.5) / 24.0 * rows, there = step(0.5, texture2D(gm_BaseTexture, vec2(place.x, place.y + (rows - up) * Canvas.y)).a);
        ends = vec2(max(ends.x, there * up), min(ends.y, mix(rows, up, there)));
    }
    gl_FragColor = vec4(max(ends / max(tint.g * 255.0, 1.0) * Canvas.z - vec2(0.0, kFeet), 0.0) / 64.0, 0.0, 1.0);
}
)";

// `Thrown` has four times four numbers for each shadow: the lamp's place, its height and that of the body over the floor. The body as seen from the lamp: its middle and
// half its size, or for a figure its row, how much of a row a pixel is, how much more its own side counts than the other one, and half its width. How steeply the edges of
// the shadow part, how far these are from the lamp, and whether it is a box, something round or a figure, with how much it has to climb after the point. And the way
// through the middle, how far from the lamp begins what it climbs, and how strong the shadow is. In the lighter qualities nothing climbs. There the third number says by how
// much more it takes on its way (FireShadows::Taken).
constexpr const char* kFireShadowVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;        // which lamp it is of, or in the lighter qualities in red how much of all light it takes there, in green whether that is its end, in blue a quarter of
                                 // how much light that is without the windows, and in alpha how much of the soft light is that of the fires
attribute vec2 in_TextureCoord;  // which shadow it is, and how high the foot of its body is in the air
uniform mat4 gm_Matrices[5];
uniform vec4 Thrown[64];
varying vec3 on;                 // from the lamp, and that height
varying vec4 heights, body, edges, way, whose;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    int first = int(in_TextureCoord.x + 0.5) * 4;
    heights = Thrown[first];
    body = Thrown[first + 1];
    edges = Thrown[first + 2];
    way = Thrown[first + 3];
    on = vec3(in_Position - heights.xy, in_TextureCoord.y);
    whose = in_Colour;
}
)";
// Up to which height the light of that lamp does not arrive (kKeptThere). At its edge a flame that is as large as a hand is only half hidden, and further away from the
// body such an edge is wider.
constexpr const char* kFireShadowFragment = R"(
varying vec3 on;
varying vec4 heights, body, edges, way, whose;
uniform sampler2D gm_BaseTexture;  // the outlines of figures
const float kFlame = 2.5;          // half of its size (ThrownShadow)
#ifdef BEST
#define TAPS 9
#else
#define TAPS 5
#endif
#ifndef FULL
uniform vec2 Plain;                // where the day comes in something of a shadow is to be seen from here on, and here all of it (FireShadows::limits)
// It takes only the light of its lamp, and beside that of a window this is a small part of all. Where it is too little nobody sees it (light_up in shaders.h).
float taken_there(vec2 at) {
    const float kDaylight = 5.0;
    float others = max(whose.b * 4.0, 0.02), part = others / (others + kDaylight * by_pictures(at).x), much = (whose.r + way.z * whose.g * (1.0 - whose.g)) * part;
    return much * mix(smoothstep(Plain.x, Plain.y, much), 1.0, whose.a * part);
}
#endif
// So high the shadow of something with this height reaches so far behind it.
vec2 reaches(vec2 tall, float further) { return min(heights.zz + (tall - heights.zz) * further, 64.0); }
void main() {
    float far = max(dot(on.xy, way.xy), 0.5), turned = dot(on.xy, vec2(-way.y, way.x)) / far, covered = 0.0, until = 0.0, gone = 0.0;
    // Below who is in the air light gets through and arrives on the floor behind him, but not on a wall that his shadow climbs.
#ifdef FULL
    float climbs = clamp((fract(edges.w) - 0.1) / 0.3, 0.0, 1.0), top = heights.w + on.z, foot = on.z * (1.0 - climbs * smoothstep(way.z - 6.0, way.z, far));
#else
    const float climbs = 0.0;
    float top = heights.w + on.z, foot = on.z;
#endif
    float away = heights.z / (heights.z - foot);
    if (edges.w < 1.5) {
        vec2 near = edges.yz / far, soft = max(kFlame * (1.0 - near), 1.5 * near);
        vec2 sides = clamp(vec2(edges.x + turned, edges.x - turned) * edges.yz / (2.0 * soft) + 0.5, 0.0, 1.0);
        covered = max(sides.x + sides.y - 1.0, 0.0);
        // The ray from the lamp to this place enters the body and leaves it again. One that only comes close to it is taken for one that does.
        vec2 ray = way.xy + clamp(turned, -0.97 * edges.x, 0.97 * edges.x) * vec2(-way.y, way.x);
        float enters, leaves;
        if (edges.w < 0.5) {
            ray = mix(ray, vec2(0.001), step(abs(ray), vec2(0.001)));
            vec2 one = (body.xy - body.zw) / ray, other = (body.xy + body.zw) / ray, first = min(one, other), last = max(one, other);
            enters = max(first.x, first.y);
            leaves = min(last.x, last.y);
        } else {
            vec2 middle = body.xy / body.zw, through = ray / body.zw;
            float steep = dot(through, through), along = dot(middle, through), root = sqrt(max(along * along - steep * (dot(middle, middle) - 1.0), 0.0));
            enters = (along - root) / steep;
            leaves = (along + root) / steep;
        }
        until = reaches(vec2(top), far / (heights.z > top ? min(far, leaves) : max(enters, 1.0))).x;
        covered *= smoothstep(1.0, 3.0, far - enters) * clamp(1.5 - reaches(vec2(foot), far / max(enters, 1.0)).x * 0.5, 0.0, 1.0);
        gone = far - leaves * away;
    } else {
        float near = edges.y / far, soft = max(kFlame * (1.0 - near), 1.5 * near);
#ifdef FULL
        // So it does below what is held out.
        for (int i = 0; i < TAPS; i++) {
            float aside = (turned * edges.y + soft * (float(i) * 2.0 / float(TAPS - 1) - 1.0)) * body.y;
            vec4 ends = vec4(texture2D(gm_BaseTexture, vec2(0.5 + aside, body.x)).rg, texture2D(gm_BaseTexture, vec2(0.5 - aside, body.x)).rg) * 64.0;
            vec2 above = max(reaches(ends.xz + on.z, far / edges.y), 0.0) * step(0.5, ends.xz) * clamp(1.5 - reaches(ends.yw + foot, far / edges.y) * 0.5, 0.0, 1.0);
            float one = mix(above.y, above.x, body.z), there = min(one * 0.2, 1.0);
            covered += there;
            until += one * there;
        }
        until /= max(covered, 0.01);
        covered *= smoothstep(-1.5, 1.0, far - edges.y) / float(TAPS);
#else
        // Somebody is as high in his middle as his picture, and round at the top.
        float beside = abs(turned * edges.y), side = min(beside / body.w, 1.0);
        covered = clamp((body.w - beside) / (2.0 * soft) + 0.5, 0.0, 1.0) * smoothstep(-1.5, 1.0, far - edges.y);
        until = reaches(heights.ww * sqrt(1.0 - 0.75 * side * side) + on.z, far / edges.y).x;
        if (on.z > 0.0) covered *= clamp(1.5 - reaches(vec2(foot), far / edges.y).x * 0.5, 0.0, 1.0);
#endif
        gone = far - edges.y * away;
    }
    float fades = clamp((2.5 - gone / heights.w) / (2.5 - mix(0.9, 1.5, climbs)), 0.0, 1.0);
    covered *= way.w * fades * mix(0.7 + 0.3 * fades, 1.0, climbs);
    until = clamp(until, 0.0, mix(5.0, 64.0, climbs));
#ifdef FULL
    gl_FragColor = whose * kept_until(until, covered, climbs);
#else
    gl_FragColor = vec4(taken_there(on.xy + heights.xy) * covered * min(until * 0.2, 1.0), 0.0, 0.0, 0.0);
#endif
}
)";

}  // namespace beyond
