// The shaders that work out what a figure is like from the picture that the game draws of it (figure_page.h).
//
// The drawings tell the parts of a body apart by black lines and by jumps from one tone to another. Lighter and darker pixels of the same
// tone belong together. `tint.r` says how many pixels in a row of a cell are one of the game, and `tint.g` whether some of it is metal.
#pragma once

namespace beyond {

constexpr const char* kPageReads = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform vec2 Canvas;    // 1 / its size
vec2 pixel_size = vec2(0.0);  // of the game
void begin() { pixel_size = floor(tint.r * 255.0 + 0.5) * Canvas; }
vec4 at(vec2 aside) { return texture2D(gm_BaseTexture, place + aside * pixel_size); }
float brightest(vec4 pixel) { return max(pixel.r, max(pixel.g, pixel.b)); }
)";

// How far each part stands out, as if it were blown up between its edges. In red the square of that, in green the same for all of the figure,
// in blue whether a pixel is more than a black line, and in alpha whether it is metal. `left` and `right` of a pixel its part goes on so far: in a disc the product of both is the
// square of a ball's height, and in a stripe the smaller product of row and column is that of a tube.
constexpr const char* kHeightFragment = R"(
vec3 tone(vec4 pixel) { return (pixel.rgb - min(pixel.r, min(pixel.g, pixel.b))) / max(brightest(pixel), 0.004); }
// Grey and gold are the colours of metal.
float metallic(vec4 pixel) {
    float high = max(brightest(pixel), 0.004), low = min(pixel.r, min(pixel.g, pixel.b)) / high;
    float gold = smoothstep(0.66, 0.74, pixel.g / high) * step(pixel.g, pixel.r) * (1.0 - smoothstep(0.34, 0.42, low));
    return max(smoothstep(0.72, 0.84, low), gold);
}
// How far the part goes on in a direction, the figure, and metal.
vec3 way(vec4 here, vec2 aside, float most) {
    vec3 far = vec3(0.5), there = vec3(1.0), last = tone(here);
    for (int i = 1; i < 9; i++) {
        vec4 next = at(aside * float(i));
        vec3 now = tone(next), other = abs(now - last);
        // Grey has no tone: a highlight does not end a part.
        float both = min(brightest(vec4(now, 0.0)), brightest(vec4(last, 0.0))), solid = smoothstep(0.24, 0.32, brightest(next) / most);
        there.y *= step(0.5, next.a);
        there.x *= there.y * solid * (1.0 - smoothstep(0.35, 0.7, (other.r + other.g + other.b) * both));
        there.z *= there.y * solid * metallic(next);
        far += there;
        last = now;
    }
    return far;
}
void main() {
    begin();
    vec4 here = at(vec2(0.0));
    if (here.a < 0.02) {
        gl_FragColor = vec4(0.0);
        return;
    }
    // In a dark room black is relative.
    float most = max(brightest(here), 0.02);
    for (int i = 1; i < 4; i++) {
        float far = float(i) * 2.0;
        most = max(most, max(max(brightest(at(vec2(far, 0.0))), brightest(at(vec2(-far, 0.0)))), max(brightest(at(vec2(0.0, far))), brightest(at(vec2(0.0, -far))))));
    }
    float solid = smoothstep(0.24, 0.32, brightest(here) / most);
    vec3 left = way(here, vec2(-1.0, 0.0), most), right = way(here, vec2(1.0, 0.0), most);
    vec3 up = way(here, vec2(0.0, -1.0), most), down = way(here, vec2(0.0, 1.0), most);
    vec2 square = min(left.xy * right.xy, up.xy * down.xy);
    // Something as small as an eye is none.
    float metal = tint.g > 0.5 ? metallic(here) * solid * smoothstep(3.2, 4.2, max(left.z + right.z, up.z + down.z)) : 0.0;
    gl_FragColor = vec4(square.x * solid / 81.0, square.y / 81.0, solid, metal);
}
)";

// The slopes of that across and down the picture in red and green, 0.5 for none, in blue how far a pixel lies above the lines around its part, and
// in alpha whether it is metal.
constexpr const char* kSlopeFragment = R"(
void main() {
    begin();
    vec4 here = at(vec2(0.0)), w = at(vec2(-1.0, 0.0)), e = at(vec2(1.0, 0.0)), n = at(vec2(0.0, -1.0)), s = at(vec2(0.0, 1.0));
    vec4 nw = at(vec2(-1.0, -1.0)), ne = at(vec2(1.0, -1.0)), sw = at(vec2(-1.0, 1.0)), se = at(vec2(1.0, 1.0));
    vec2 across = ((w - e) * 2.0 + nw - ne + sw - se).rg * (81.0 / 8.0), down = ((n - s) * 2.0 + nw - sw + ne - se).rg * (81.0 / 8.0);
    vec2 square = (here * 4.0 + (w + e + n + s) * 2.0 + nw + ne + sw + se).rg * (81.0 / 16.0);
    // A ball's normal is the way from its middle, and half the slope of the square of its height is that way.
    vec3 part = normalize(vec3(across.x, down.x, sqrt(square.x) * 2.0 + 1.4)), whole = normalize(vec3(across.y, down.y, sqrt(square.y) * 2.0 + 1.4));
    // A hair, a spark in an eye or a stud is too small for a slope. It looks at the eye, or the shade between the parts would swallow it.
    float small = here.b * (1.0 - smoothstep(0.4, 1.0, here.r * 81.0));
    vec2 slope = (part.xy * (0.7 * smoothstep(0.5, 3.0, square.x)) + whole.xy * 0.75) * (1.0 - 0.7 * small);
    gl_FragColor = vec4(clamp(slope, -1.0, 1.0) * 0.5 + 0.5, clamp(sqrt(square.x) / 5.0 + small, 0.0, 1.0), here.a);
}
)";

// The colours. A black line at the edge takes on a dark tone of what it surrounds, one between two parts only a little of it, and both that of
// the shade in this place.
constexpr const char* kPaintFragment = R"(
uniform vec3 Shade;     // its strongest part is 1
#ifdef SMALL
float is_solid(vec2 aside) { return smoothstep(0.24, 0.32, brightest(at(aside))); }
#else
uniform sampler2D Heights;
float is_solid(vec2 aside) { return texture2D(Heights, place + aside * pixel_size).b; }
#endif
vec4 sum = vec4(0.0);
float outside = 0.0;
void look(vec2 aside, float weight) {
    vec4 next = at(aside);
#ifdef SMALL
    sum += vec4(next.rgb, 1.0) * (smoothstep(0.24, 0.32, brightest(next)) * weight);
#else
    sum += vec4(next.rgb, 1.0) * (is_solid(aside) * weight);
#endif
    outside = max(outside, 1.0 - next.a);
}
void main() {
    begin();
    vec4 here = at(vec2(0.0));
    if (here.a < 0.02) {
        gl_FragColor = vec4(0.0);
        return;
    }
#ifdef SMALL
    float solid = smoothstep(0.24, 0.32, brightest(here));
#else
    float solid = is_solid(vec2(0.0));
#endif
    if (solid >= 1.0) {
        gl_FragColor = here;
        return;
    }
    sum = vec4(0.0);
    look(vec2(-1.0, 0.0), 1.0);
    look(vec2(1.0, 0.0), 1.0);
    look(vec2(0.0, -1.0), 1.0);
    look(vec2(0.0, 1.0), 1.0);
    look(vec2(-1.0, -1.0), 0.6);
    look(vec2(1.0, -1.0), 0.6);
    look(vec2(-1.0, 1.0), 0.6);
    look(vec2(1.0, 1.0), 0.6);
    // Where more than a line is black, it takes on a tone from further away.
    if (sum.a < 0.5) {
        float edge = outside;
        for (int i = 2; i < 5; i++) {
            float far = float(i);
            look(vec2(-far, 0.0), 0.3);
            look(vec2(far, 0.0), 0.3);
            look(vec2(0.0, -far), 0.5);
            look(vec2(0.0, far), 0.3);
        }
        outside = edge;
    }
    vec3 beside = sum.rgb / max(sum.a, 0.01);
    vec3 line = mix(max(here.rgb * 0.80, beside * 0.21), max(here.rgb * 0.55, beside * 0.32), outside);
    line = mix(line, Shade * brightest(vec4(line, 0.0)), 0.6);
    gl_FragColor = vec4(mix(here.rgb, line, (1.0 - solid) * min(sum.a, 1.0)), here.a);
}
)";

}  // namespace beyond
