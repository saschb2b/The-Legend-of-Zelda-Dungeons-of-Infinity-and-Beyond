// The one question that every shader asks about shadows: how much of the main light gets to a place, and how much light from everywhere. room_shade.h
// says how that was found out.
#pragma once

namespace beyond {

// Behind kLight. `high` is the height above the floor of that map.
constexpr const char* kStill = R"(
uniform sampler2D Still;    // what stands still in a room keeps from its floor
uniform vec4 OnStill;       // a place in the room times the last two plus the first two is its place on that, from 0 to 1
vec2 still_comes = vec2(0.0);  // between these two heights the main light comes back there
// How much of the main light arrives there, and how much of the light from everywhere the floor below it has. `own`: what looks up is itself in that map, so
// only what is that much higher throws a shadow on it. Otherwise a roof would have steps of its own, and the more the lower the sun stands.
vec2 still_over(vec2 place, float high, float own) {
    if (OnStill.z <= 0.0) return vec2(1.0);  // there is no map
    vec4 code = texture2D(Still, OnStill.xy + place * OnStill.zw);
    float level = code.r * 2.0 - 1.0, lit = max(level, 0.0), begins = max(-level, 0.0) * 128.0;
    still_comes = vec2(begins, code.g * 128.0);
    lit += (1.0 - lit) * clamp((high + own - begins) / max(code.g * 128.0 - begins, 1.0), 0.0, 1.0);
    return vec2(lit, mix(code.b, 1.0, clamp(high * 0.2, 0.0, 1.0)));
}
vec2 still_at(vec2 place, float high) { return still_over(place, high, 0.0); }
uniform float OfPanes;      // So much further down there it has what keeps the light of windows from the room (window_shade.h). 0: nothing does
// How much of that light arrives there
float comes_in(vec2 place, float high) {
    if (OfPanes <= 0.0) return 1.0;
    vec2 code = texture2D(Still, vec2(OnStill.x, OnStill.y + OfPanes) + place * OnStill.zw).rg;
    float level = code.r * 2.0 - 1.0, lit = max(level, 0.0), begins = max(-level, 0.0) * 128.0;
    return lit + (1.0 - lit) * clamp((high - begins) / max(code.g * 128.0 - begins, 1.0), 0.0, 1.0);
}
)";

// What flies over the top of a wall has its mark there. What only stands beside that makes no difference.
constexpr const char* kMarkOnTop = "float mark_on_top(float dark) { return smoothstep(0.42, 0.85, dark); }\n";
// So it has on the tops of bodies and on plants, which know of it from here and not from a canvas (air_marks.h). For either half of a shader.
constexpr const char* kMarkAbove = R"(
uniform vec4 Above[4];  // of each mark there: the middle, 1 / half its width, and how dark it is. 0: no more
float mark_above(vec2 place) {
    float dark = 0.0;
    for (int i = 0; i < 4; i++) {
        if (Above[i].w <= 0.0) break;
        dark = max(dark, Above[i].w * (1.0 - smoothstep(1.0 - 2.2 * Above[i].z, 1.0, length((place - Above[i].xy) * Above[i].z * vec2(1.0, 1.9)))));
    }
    return dark;
}
)";

// The shadows of who moves (moving_shade.h). `Bodies` has four times four numbers for each: the middle of its feet, half of its depth and its height; where its
// picture is; where that ends, or whether it is round, half its width, and half that of its feet; and how the light falls.
constexpr const char* kMovingShadeVertex = R"(
attribute vec2 in_Position;
attribute vec4 in_Colour;        // how much of which light it takes
attribute vec2 in_TextureCoord;  // which of them it is
uniform mat4 gm_Matrices[5];
uniform vec4 Bodies[64];
varying vec2 on;
varying vec4 body, picture, ends, fall, much;
#ifdef SMALL
uniform vec4 OnStill;
varying vec2 still;     // where on that picture
#endif
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
#ifdef SMALL
    still = OnStill.xy + in_Position * OnStill.zw;
#endif
    int first = int(in_TextureCoord.x + 0.5) * 4;
    body = Bodies[first];
    picture = Bodies[first + 1];
    ends = Bodies[first + 2];
    fall = Bodies[first + 3];
    on = in_Position - body.xy;
    much = in_Colour;
}
)";
constexpr const char* kShadeOfSolid = R"(
varying vec2 on;
varying vec4 body, picture, ends, fall, much;
uniform sampler2D gm_BaseTexture;  // the page of figures
vec2 way_back(vec2 light) { return mix(light, vec2(0.006), step(abs(light), vec2(0.005))); }
// A box, or something round. On the way back to the middle of the light that is looked for which lies deepest in it, or closest to it. The higher that is, the wider
// is the edge of the shadow, because so wide is the light as seen from there.
float covered(vec2 light, vec2 size, float up) {
    vec2 at = on - light * up, inside = size - abs(at);
    float deep = ends.y > 0.5 ? (1.0 - length(at / size)) * min(size.x, size.y) : min(inside.x, inside.y);
    return deep / (2.0 * fall.z * up + 1.0) + 0.5;
}
float kept_by_solid() {
    vec2 light = way_back(fall.xy), size = vec2(ends.z, body.z), one = (on - size) / light, other = (on + size) / light;
    vec2 enters = min(one, other), leaves = max(one, other), way = light / size;
    float from = max(enters.x, enters.y), nearest = ends.y > 0.5 ? dot(on / size, way) / dot(way, way) : 0.5 * (from + min(leaves.x, leaves.y));
    vec3 ups = clamp(vec3(on / light, nearest), 0.0, body.w);
    float most = max(max(covered(light, size, ups.x), covered(light, size, ups.y)), covered(light, size, ups.z));
    return clamp(most, 0.0, 1.0) * (1.0 - fall.w * clamp(from / body.w, 0.0, 1.0));
}
)";
constexpr const char* kMovingShadeFragment = R"(
#ifdef SMALL
uniform sampler2D Still;           // what stands still. Its shade lies on the floor already
varying vec2 still;
#endif
#ifdef FULL
#define STEPS 5
#else
#define STEPS 3
#endif
// How much of the light from one of its points a figure keeps from here, on the way back to that through all heights where its depth is.
float kept_from(vec2 light) {
    light = way_back(light);
    float one = (on.y - body.z) / light.y, other = (on.y + body.z) / light.y;
    float from = max(min(one, other), 0.0), till = min(max(one, other), body.w), most = 0.0;
    if (from >= till) return 0.0;
    for (int i = 0; i < STEPS; i++) {
        float up = mix(from, till, (float(i) + 0.5) / float(STEPS));
        vec2 at = on - light * up;
        float across = at.x / sqrt(max(1.0 - at.y * at.y / (body.z * body.z), 0.08));
        most = max(most, texture2D(gm_BaseTexture, vec2(clamp(picture.x + across * picture.z, ends.x, ends.y), picture.y - up * picture.w)).a * (1.0 - fall.w * up / body.w));
    }
    return most;
}
void main() {
    float all;
    if (picture.z <= 0.0) all = kept_by_solid();
    else {
        vec2 aside = vec2(0.80, 0.34) * fall.z, turned = vec2(-aside.y, aside.x);
#ifdef FULL
        all = 0.25 * (kept_from(fall.xy + aside) + kept_from(fall.xy - aside) + kept_from(fall.xy + turned) + kept_from(fall.xy - turned));
#else
        all = 0.5 * (kept_from(fall.xy + aside) + kept_from(fall.xy - aside));
#endif
    }
#ifdef SMALL
    all *= texture2D(Still, still).a;
#endif
    gl_FragColor = much * all;
}
)";
// The same in the light of a window. That is wide, so the shade of somebody is dark and sharp at his feet, and the further it falls the wider, softer and paler it gets, until
// the pattern of the panes is there again and it only hints at his head. His picture is turned to that light, as it is to a lamp's.
constexpr const char* kShadeInWindowFragment = R"(
#ifdef FULL
#define TAPS 16
#else
#define TAPS 6
#endif
void main() {
    float all;
    if (picture.z <= 0.0) all = kept_by_solid();
    else {
        float all_of_it = length(fall.xy), far = max(all_of_it, 0.1), among = 0.0;
        vec2 way = fall.xy / all_of_it, place = vec2(on.x * way.y - on.y * way.x, dot(on, way) / far), feet = on / vec2(ends.w, body.z);
        // So wide is the light as seen from there. The places in it lie on a spiral.
        float part = clamp(place.y / body.w, 0.0, 1.0), wide = 0.5 + fall.z * body.w * part;
        vec2 turn = vec2(wide, 0.0);
        for (int i = 0; i < TAPS; i++) {
            vec2 at = place + turn * sqrt((float(i) + 0.5) / float(TAPS)) * vec2(1.0, 1.0 / far);
            among += texture2D(gm_BaseTexture, vec2(clamp(picture.x + at.x * picture.z, ends.x, ends.y), picture.y - clamp(at.y, 0.5, body.w) * picture.w)).a;
            turn = mat2(-0.7374, 0.6755, -0.6755, -0.7374) * turn;
        }
        all = among / float(TAPS) * smoothstep(-0.5, 0.5, place.y * far) * mix(1.0 - fall.w, 1.0, (1.0 - part));
        all = max(all, clamp((1.0 - length(feet)) * body.z + 0.5, 0.0, 1.0));
    }
    gl_FragColor = much * all;
}
)";
// Dark in its middle, with an edge as soft as green says, and for a box alpha from north to south. The corners are those of kTouchVertex.
constexpr const char* kMarkVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec2 on;
varying vec4 how;       // how dark, how much of it is the core, whether it is round, and how much is the core from north to south
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position.xy, 0.0, 1.0);
    on = in_TextureCoord;
    how = in_Colour;
}
)";
constexpr const char* kMarkFragment = R"(
varying vec2 on;
varying vec4 how;
void main() {
    vec2 way = (abs(on) - how.yw) / (1.0 - how.yw);
    float far = how.z > 0.5 ? (length(on) - how.y) / (1.0 - how.y) : length(max(way, 0.0));
    gl_FragColor = vec4(how.x * (1.0 - smoothstep(0.0, 1.0, far)), 0.0, 0.0, 0.0);
}
)";

// Something large that swims far above (passing_shade.h), in strips.
constexpr const char* kPassingFragment = R"(
varying vec2 place;     // 0 where its edge begins, and 1 where it is all there
varying vec4 tint;
void main() {
    float part = clamp(place.x, 0.0, 1.0);
    gl_FragColor = vec4(0.0, 0.0, 0.0, tint.a * part * part * (3.0 - 2.0 * part));
}
)";

// For the lighter qualities, whose canvas of the shadows says all of it at once: red how much of all light is gone, and alpha how much of the main light, on top
// of whatever stands there.
constexpr const char* kStillOnFloorFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;  // one of the pictures of room_shade.h
void main() {
    vec4 code = texture2D(gm_BaseTexture, place);
    gl_FragColor = vec4(0.9 - 0.9 * code.b, 0.0, 0.0, 1.0 - code.a);
}
)";
// And how high over a floor the light of a window ends on something on its way there (WindowShade::take)
constexpr const char* kStillInLightFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
void main() { gl_FragColor = vec4(texture2D(gm_BaseTexture, place).b, 0.0, 0.0, 0.0); }
)";
// The smallest one has it in the brightness of the skins (structure.h). That goes from a third to more than one, so less of it is left than of all light.
constexpr const char* kStillOnSkinFragment = R"(
varying vec2 place;
uniform sampler2D gm_BaseTexture;
uniform float Darker;              // so much of a floor's brightness is gone where nothing of the main light arrives
void main() {
    vec4 code = texture2D(gm_BaseTexture, place);
    float left = (1.0 - Darker * (1.0 - code.a)) * (1.0 - (0.36 + 0.36 * code.a) * (1.0 - code.b));
    gl_FragColor = vec4(1.0, clamp(left * 1.5 - 0.5, 0.0, 1.0), 1.0, 1.0);
}
)";

}  // namespace beyond
