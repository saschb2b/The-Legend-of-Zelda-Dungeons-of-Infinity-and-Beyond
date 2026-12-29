// The shaders that draw a hero of our own (hero_figure.h): his body with bones, twice, and what a figure's cell gets out of that.
#pragma once

namespace beyond {

// Each corner hangs on up to three bones (hero_body.h says how its colour tells which). Each bone is a dual quaternion, and what lies between bones goes around their joint (HeroBody::turns).
constexpr const char* kHeroVertex = R"(
attribute vec3 in_Position;
attribute vec4 in_Colour;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec4 Bones[92];
uniform vec4 Right, Up, Eye;  // Of the picture. Up in w: how much taller it is than he. Eye in w: 1 / how far something may be from his middle
uniform vec4 Grows[3];        // What hangs on one of three bones may be larger: around this place, and by so much.
uniform vec3 Grown;           // Those bones
varying vec2 on;
#ifdef SLOPES
varying vec3 across, above, towards;
vec3 back(vec3 way, vec4 turn) { return way + 2.0 * cross(turn.xyz, cross(turn.xyz, way) - turn.w * way); }
#endif
void main() {
    vec4 hung = floor(in_Colour * 255.0 + 0.5), high = floor(hung / vec4(64.0, 64.0, 128.0, 128.0));
    hung -= high * vec4(64.0, 64.0, 128.0, 128.0);
    ivec3 bone = ivec3(vec3(hung.xy, dot(high, vec4(1.0, 4.0, 16.0, 32.0))) * 2.0 + 0.5);
    vec3 much = vec3(127.0 - hung.z - hung.w, hung.zw);
    vec4 turn = Bones[bone.x] * much.x + Bones[bone.y] * much.y + Bones[bone.z] * much.z;
    vec4 way = Bones[bone.x + 1] * much.x + Bones[bone.y + 1] * much.y + Bones[bone.z + 1] * much.z;
    float size = inversesqrt(dot(turn, turn));
    turn *= size;
    way *= size;
    vec3 larger = vec3(lessThan(abs(hung.xxx - Grown), vec3(0.5))) * vec3(Grows[0].w, Grows[1].w, Grows[2].w);
    vec3 at = in_Position + (in_Position - Grows[0].xyz) * larger.x + (in_Position - Grows[1].xyz) * larger.y + (in_Position - Grows[2].xyz) * larger.z;
    vec3 there = at + 2.0 * (cross(turn.xyz, cross(turn.xyz, at) + turn.w * at + way.xyz) + turn.w * way.xyz - way.w * turn.xyz);
    gl_Position = gm_Matrices[4] * vec4(dot(there, Right.xyz), -dot(there, Up.xyz) * Up.w, 0.0, 1.0);
    gl_Position.z = -dot(there, Eye.xyz) * Eye.w * gl_Position.w;
    on = in_TextureCoord;
#ifdef SLOPES
    across = back(Right.xyz, turn);
    above = back(Up.xyz, turn);
    towards = back(Eye.xyz, turn);
#endif
}
)";

// His colours, with how open each place is in alpha. Or the way of his surface across and down the picture, whether he covers this pixel, and what it is made
// of. In the file that way has z up, and he looks to the front.
constexpr const char* kHeroFragment = R"(
varying vec2 on;
uniform sampler2D gm_BaseTexture;
#ifdef SLOPES
varying vec3 across, above, towards;
void main() {
    vec4 shape = texture2D(gm_BaseTexture, on);
    vec3 way = vec3(shape.r, shape.b, 1.0 - shape.g) * 2.0 - 1.0, seen = vec3(dot(across, way), dot(above, way), dot(towards, way));
    seen /= max(length(seen), 0.01);
    seen *= seen.z < -0.15 ? -1.0 : 1.0;  // cloth has two sides
    gl_FragColor = vec4(seen.x * 0.5 + 0.5, 0.5 - seen.y * 0.5, 1.0, shape.a);
}
#else
void main() { gl_FragColor = texture2D(gm_BaseTexture, on); }
#endif
)";

// Into the cell: his own shade in steps, and the lines around and inside of him, where something is much nearer than what is beside it.
constexpr const char* kHeroPaintFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Slopes;
uniform sampler2D Depths;
uniform vec4 Lines;       // so wide they are around him, across and down, and inside of him
uniform float Step;       // so much nearer is something that has a line
uniform float Flash;      // 1 in a picture in which lightning goes through him: light lines on a dark body
float far_at(vec2 aside) { return texture2D(Depths, place + aside).r; }
float nearest(vec2 wide) {
    vec2 aslant = wide * 0.7071;
    float straight = min(min(far_at(vec2(wide.x, 0.0)), far_at(vec2(-wide.x, 0.0))), min(far_at(vec2(0.0, wide.y)), far_at(vec2(0.0, -wide.y))));
    return min(straight, min(min(far_at(aslant), far_at(-aslant)), min(far_at(vec2(aslant.x, -aslant.y)), far_at(vec2(-aslant.x, aslant.y)))));
}
void main() {
    vec4 slope = texture2D(Slopes, place);
    if (slope.b < 0.5) {
        gl_FragColor = min(nearest(Lines.xy), nearest(Lines.xy * 0.5)) < 0.999 ? vec4(mix(vec3(0.065, 0.05, 0.065), vec3(1.0, 0.93, 0.55), Flash), 1.0) : vec4(0.0);
        return;
    }
    vec4 here = texture2D(gm_BaseTexture, place);
    float open = here.a, much = open < 0.20 ? 0.24 : open < 0.42 ? 0.72 : 1.0;
    vec3 colour = here.rgb * (slope.a > 0.92 ? vec3(1.0) : much * (much < 1.0 ? vec3(0.95, 0.96, 1.05) : vec3(1.0)));
    bool is_line = far_at(vec2(0.0)) - nearest(Lines.zw) > Step;
    if (Flash > 0.5) colour = is_line ? vec3(1.0, 0.93, 0.55) : vec3(0.10, 0.09, 0.26) + 0.16 * dot(colour, vec3(0.3, 0.6, 0.1));
    else if (is_line) colour *= 0.16;
    gl_FragColor = vec4(colour, 1.0);
}
)";

constexpr const char* kHeroShapeFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Slopes;
uniform sampler2D Painted;
uniform vec4 OnPage;      // where the cell is there
void main() {
    vec4 slope = texture2D(Slopes, place), painted = texture2D(Painted, OnPage.xy + place * OnPage.zw);
    if (slope.b < 0.5) {
        gl_FragColor = vec4(0.5, 0.5, 1.0, 0.0);
        return;
    }
    float open = texture2D(gm_BaseTexture, place).a, lit = max(painted.r, max(painted.g, painted.b));
    gl_FragColor = vec4(slope.rg, min(open * 1.5, 1.0), lit > 0.09 ? slope.a : 0.0);
}
)";

// In the flat picture: the colour that most of sixteen samples have
constexpr const char* kHeroPixelsFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform sampler2D Slopes;
uniform float Sample;     // from one to the next
uniform float Flash;
uniform vec4 Eyes[2];     // the upper left pixel of each, to which side its white is, and whether it is to be seen: 1 open, 2 shut
void main() {
    vec3 seen[16];
    float there = 0.0;
    for (int i = 0; i < 16; i++) {
        float row = floor(float(i) * 0.25);
        vec2 at = place + Sample * (vec2(float(i) - 4.0 * row, row) - 1.5);
        vec4 slope = texture2D(Slopes, at), here = texture2D(gm_BaseTexture, at);
        float much = slope.a > 0.92 ? 1.0 : here.a < 0.20 ? 0.44 : here.a < 0.42 ? 0.76 : 1.0;
        vec3 colour = here.rgb * much * (much < 1.0 ? vec3(0.95, 0.96, 1.05) : vec3(1.0));
        if (Flash > 0.5) colour = vec3(0.10, 0.09, 0.26) + 0.3 * dot(colour, vec3(0.3, 0.6, 0.1));
        seen[i] = slope.b < 0.5 ? vec3(-9.0) : floor(colour * 31.0 + 0.5) / 31.0;
        there += step(0.5, slope.b);
    }
    vec3 best = vec3(0.0);
    float most = 0.0;
    for (int i = 0; i < 16; i++) {
        float same = 0.0;
        for (int k = 0; k < 16; k++) {
            vec3 apart = seen[i] - seen[k];
            same += step(dot(apart, apart), 0.01);
        }
        if (seen[i].r >= 0.0 && same > most) {
            most = same;
            best = seen[i];
        }
    }
    // The pupil, two pixels high, and beside it the white
    vec2 pixel = floor(place / (4.0 * Sample));
    for (int i = 0; i < 2; i++) {
        vec2 at = (pixel - Eyes[i].xy) * vec2(Eyes[i].z, 1.0);
        if (Eyes[i].w < 0.5 || at.x < -0.5 || at.x > 1.5 || at.y < -0.5 || at.y > 1.5) continue;
        if (Eyes[i].w > 1.5 && at.y < 0.5) continue;
        best = at.x < 0.5 || Eyes[i].w > 1.5 ? vec3(0.09, 0.06, 0.10) : vec3(0.93, 0.88, 0.80);
    }
    gl_FragColor = there < 7.5 ? vec4(0.0) : vec4(best, 1.0);
}
)";

constexpr const char* kHeroBorderFragment = R"(
varying vec2 place;
varying vec4 tint;
uniform sampler2D gm_BaseTexture;
uniform float Pixel;
uniform float Flash;
float there(vec2 aside) { return texture2D(gm_BaseTexture, place + aside).a; }
void main() {
    vec4 here = texture2D(gm_BaseTexture, place);
    float beside = max(max(there(vec2(Pixel, 0.0)), there(vec2(-Pixel, 0.0))), max(there(vec2(0.0, Pixel)), there(vec2(0.0, -Pixel))));
    gl_FragColor = here.a > 0.5 ? here : beside > 0.5 ? vec4(mix(vec3(0.09, 0.07, 0.10), vec3(1.0, 0.93, 0.55), Flash), 1.0) : vec4(0.0);
}
)";

}  // namespace beyond
