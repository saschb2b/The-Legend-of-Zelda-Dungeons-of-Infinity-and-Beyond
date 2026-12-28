// The shaders of the staged moments: light that is only added, and what the lens does besides (lens_shaders.h).
#pragma once

namespace beyond {

// Light in the air or on the floor (stage.h, Glow).
constexpr const char* kGlowFragment = R"(
varying vec2 place;
uniform vec4 Kind;      // which of them, the time, how far a ring is empty, whether a hole has a grate, how much further up a rise begins, whether somebody
                        // holds up what the rays come from (1) or it is free (2), or how much of a carpet's width its opening is, and whether that lies aside, how
                        // wide a shaft or a rise is for its height, or how far below the middle of rays the floor is
uniform vec3 Shine;
uniform vec2 Cast;      // for a carpet: how much of each of the two shadows is of its own light. In the best qualities every lamp has shadows of its own (fire_shadows.h):
uniform vec4 CastBy;    // which of four it is,
uniform float Second;   // and whether these are the last ones
uniform vec4 OnFloor;   // and where it lies on their canvas
uniform sampler2D Shadow;
#ifdef HDR
uniform float Above;    // 1 for only what is above 1, 0 for the rest of it (Glows::draw)
#endif
float edge(float from, float to, float at) { return 1.0 - smoothstep(from, to, at); }
float chance(float at) { return fract(sin(at * 12.9898 + 4.1) * 437.5453); }
// Rays side by side, each as wide, as long and as bright as chance wants it. Thin ones are so wide everywhere.
float rays(float turn, float far, float count, float seed, float thin) {
    float at = turn * count, cell = mod(floor(at), count), side = abs(fract(at) - 0.5), a = chance(cell + seed), b = chance(cell * 1.7 + seed + 31.0);
    float wide = thin > 0.0 ? thin / max(far, 0.05) : 0.16 + 0.22 * a;
    float ray = edge(wide * 0.35, wide, side) * edge(0.30 * (0.4 + b), 0.42 + 0.55 * b, far);
    return ray * (0.68 + 0.32 * sin(Kind.y * (0.02 + 0.03 * a) + b * 6.2832)) * step(0.25, b);
}
// The rim of a hole that has broken into a vault has eleven corners, none like the other, and is straight between them.
float moved(float corner) { return 0.6 * chance(corner + 11.0); }
vec2 corner(float at) {
    float one = mod(at, 11.0), turn = (one + moved(one)) * 0.571199 - 3.141593;
    return vec2(cos(turn), sin(turn)) * (0.64 + 0.30 * chance(one + 29.0));
}
// How far inside of it a place is.
float inside(vec2 way) {
    float turn = atan(way.y, way.x) * 1.750704 + 5.5, at = floor(turn);
    at -= step(fract(turn), moved(mod(at, 11.0)));
    vec2 from = corner(at), along = corner(at + 1.0) - from, to = way - from;
    return (along.x * to.y - along.y * to.x) / length(along);
}
void main() {
    vec2 way = place * 2.0 - 1.0;
    float far = length(way), up = 1.0 - place.y, much;
    vec3 shine = Shine;
    if (Kind.x < 0.5) {
        much = max(1.0 - far * far, 0.0);
        much *= much;
    } else if (Kind.x < 1.5) {
        much = smoothstep(Kind.z, mix(Kind.z, 1.0, 0.7), far) * edge(mix(Kind.z, 1.0, 0.7), 1.0, far);
    } else if (Kind.x < 2.5) {
        // Its edges get softer the further it falls.
        float wide = mix(Kind.z, 0.74, place.y), soft = mix(0.09, 0.26, place.y);
        much = edge(wide - soft, wide + soft, abs(way.x)) * up * up * smoothstep(0.0, 0.05, place.y) * (1.0 + 0.7 * exp(place.y * -7.0));
        vec2 there = Kind.w > 0.5 ? place.yx : place;
        if (Cast.x + Cast.y > 0.0) much *= 1.0 - min(dot(texture2D(Shadow, OnFloor.xy + there * OnFloor.zw).gb, Cast) * 1.2, 1.0);
#ifdef FULL
        there = OnFloor.xy + there * OnFloor.zw;
        if (dot(CastBy, vec4(1.0)) > 0.0) much *= 1.0 - dot(clamp(texture2D(Shadow, vec2((there.x + Second) * 0.5, 0.2666667 + there.y * 0.5)) * 2.0, 0.0, 1.0), CastBy);  // as kept_there has it on the floor
#endif
    } else if (Kind.x < 3.5) {
        // It is high up, so that its edge is soft. A grate has as many bars as those of the sewers (floor_light_shaders.h).
        vec2 bars = 0.22 + 0.78 * smoothstep(0.05, 0.15, abs(fract(way * 2.0) - 0.5));
        much = Kind.z > 0.5 ? edge(0.79, 0.93, far) * bars.x * bars.y : smoothstep(-0.05, 0.08, inside(way));
    } else if (Kind.x < 5.5) {
        bool falls = Kind.x < 4.5;
        float side = way.x / (falls ? 1.0 - 0.16 * up : 0.45 + 0.55 * up), round = max(1.0 - side * side, 0.0);
        float streaks = 0.78 + 0.22 * sin(side * 5.0 + Kind.y * 0.011) * sin(side * 13.0 - Kind.y * 0.007);
        much = round * round * streaks;
        // Its foot is a round place on the floor.
        much *= falls ? smoothstep(-0.02, 0.16 + 0.40 * Kind.w, up + 0.04 * round - 0.42 * Kind.w * side * side) * edge(0.25, 1.0, up)
                      : smoothstep(Kind.z - 0.03, Kind.z + 0.05 + 0.22 * Kind.w, up + 0.03 * round - 0.12 * Kind.w * side * side) * (1.0 - up) * (1.0 - up) * (1.0 + 0.3 * Kind.w);
    } else if (Kind.x < 6.5) {
        float turn = atan(way.y, way.x) * 0.1591549 + 0.5;
        float broad = rays(fract(turn + Kind.y * 0.00035), far, 19.0, 3.0, 0.0), thin = rays(fract(turn - Kind.y * 0.0002), far * 0.72, 11.0, 57.0, 0.022);
        // Who holds up what is in the middle stands right below it, and keeps most of what goes down from it. Or the middle is free, and what
        // is there keeps its colours.
        float is_free = step(1.5, Kind.z), holder = step(0.5, Kind.z) * (1.0 - is_free) * max(smoothstep(-0.02, 0.14, way.y) * edge(0.10, 0.24, abs(way.x)), 0.85 * smoothstep(-0.10, 0.50, way.y));
        vec3 pale = mix(shine, vec3(max(shine.r, max(shine.g, shine.b))), 0.45);
        shine = (shine * (0.75 * broad) + pale * ((0.9 - 0.65 * is_free) * thin)) * (smoothstep(0.03 + 0.09 * is_free, 0.16 + 0.44 * is_free, far) * (1.0 - 0.80 * holder))
              + pale * (exp(far * far * -42.0) * (1.0 - 0.75 * holder) * (1.0 - is_free));
        much = edge(Kind.w - 0.22, Kind.w, way.y);
    } else if (Kind.x < 7.5) {
        much = (exp(far * far * -60.0) + 0.26 * exp(far * far * -8.0)) * edge(0.75, 1.0, far);
    } else if (Kind.x < 8.5) {
        // Slabs of stone that go in under the wall, smaller the further they are away. The fire is behind them, and the wall's edge above
        // them stays dark.
        float deep = up * (1.0 + 0.9 * up) * 2.7, across = way.x * (1.9 + 1.2 * up) + 0.5 * mod(floor(deep), 2.0);
        float seams = smoothstep(0.0, 0.16, fract(deep)) * smoothstep(0.0, 0.09, abs(fract(across) - 0.5));
        float open = mix(0.80, 1.0, smoothstep(0.30, 0.62, up)), lit = smoothstep(0.05, 0.80, up), aside = way.x / open;
        much = edge(0.45, 1.0, abs(aside)) * smoothstep(0.0, 0.12, up) * edge(0.74, 0.96, up) * (0.10 + 1.25 * lit * lit * (1.0 - 0.45 * aside * aside)) * (0.55 + 0.45 * seams);
        shine *= mix(vec3(0.90, 0.46, 0.24), vec3(1.0, 1.06, 1.25), lit);
    } else {
        // The outline of the hole itself (blow_open in rampart_stones.cpp): narrow at its foot, where a sill stays light, and widest below the lintel, from
        // which a stone hangs.
        float side = abs(way.x), bulge = (up - 0.66) / 0.185, wide = 0.57 + 0.37 * exp(-bulge * bulge), top = mix(0.87, 0.95, smoothstep(0.24, 0.30, side));
        much = edge(wide - 0.12, wide, side) * smoothstep(0.03, 0.18, up) * edge(top - 0.06, top, up);
    }
    vec3 light = brighter(shine * much, 1.45, step(3.5, Kind.x));  // but not what lies on a floor
#ifdef HDR
    light = Above > 0.5 ? max(light - 1.0, 0.0) : min(light, 1.0);
#endif
    gl_FragColor = vec4(light, 1.0);
}
)";

// Around one place the picture stays as it is.
constexpr const char* kStaged = R"(
uniform vec4 Spot;      // that place in the picture, and 1 / how far its light reaches to the sides and up and down
uniform vec4 Outside;   // what the colours are multiplied with where it ends, and in which part of its reach it fades
uniform vec3 Beside;    // how blurred and how grey they are there, and how much longer red stays
uniform vec4 Veil;      // the light that swallows the picture from that place on, and how much of it
uniform vec3 VeilEdge;  // from where to where it ends, in the same measure, and how bright it is in the middle of all this
uniform vec4 Squares;   // how many squares there are across and down, how far four of them have become one, and how far the picture has fallen into them
uniform vec3 Gone;      // how many of them have gone out, how deep their edges are, and how far each has only one colour
uniform vec2 Shown;     // the size of the picture, in pixels of the game
float away = 0.0, spread = 0.0;  // from the middle: 0 in the light and 1 where it ends
float falls = 0.0, lit = 1.0;    // how far this place has fallen into a square, and how much light that has
vec3 stays = vec3(1.0);          // so much of the light
// The furthest go out first, and each a little before or after those beside it.
float light_of(vec2 one, vec2 middle) {
    float near = 1.0 - min(length(middle * Shown) / 190.0, 1.0);
    float gone = clamp(Gone.x * 2.2 - 0.85 * near - 0.35 * fract(dot(one, vec2(0.7549, 0.5698))), 0.0, 1.0);
    return 1.0 - gone * gone;
}
// Which edge of a square this is, from -1 to 1 both ways, and 0 between them.
vec2 edge_of(vec2 part, float wide) { return sign(part - 0.5) * smoothstep(0.5 - wide, 0.5, abs(part - 0.5)); }
// What is seen at a place: that itself, or the middle of its square.
vec2 seen_from(vec2 at) {
    vec2 way = at - Spot.xy;
    spread = length(way * Spot.zw);
    away = smoothstep(1.0 - Outside.w, 1.0, spread);
    if (Squares.w <= 0.0) return at;
    vec2 far = way * Shown, fine = way * Squares.xy, wide = fine * 0.5, one = floor(fine), four = floor(wide);
    vec2 of_one = (one + 0.5) / Squares.xy, of_four = (four + 0.5) * 2.0 / Squares.xy;
    float pixels = length(far);
    falls = Squares.w * smoothstep(11.0, 19.0, pixels);
    // They are cut like small stones, and the light comes from the middle.
    vec2 edge = mix(edge_of(fine - one, 0.30), edge_of(wide - four, 0.15), Squares.z);
    lit = mix(light_of(one, of_one), light_of(four, of_four), Squares.z) * (1.0 - Gone.y * dot(edge, far) / max(pixels, 1.0));
    lit = mix(1.0, lit, falls);
    return Spot.xy + mix(way, mix(of_one, of_four, Squares.z), falls);
}
vec3 staged(vec3 colour) {
    if (Beside.y > 0.0) colour = mix(colour, vec3(dot(colour, vec3(0.299, 0.587, 0.114))), Beside.y * away);
    vec3 gone = Beside.z > 0.0 ? vec3(mix(away, away * away, Beside.z), away, mix(away, sqrt(away), Beside.z)) : vec3(away);
    stays = mix(vec3(VeilEdge.z), Outside.rgb, gone) * lit;
    colour *= stays;
    // What is bright anyway gets white first.
    if (Veil.a > 0.0) {
        float veil = Veil.a * (1.0 - smoothstep(VeilEdge.x, VeilEdge.y, spread));
        return min(colour * (1.0 + 1.4 * veil) + Veil.rgb * (veil * veil), 1.0);
    }
    return colour;
}
)";

}  // namespace beyond
