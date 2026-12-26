// The way behind the opening of a door. There is no model of it: a plane lies in the opening, and for each of its pixels this follows the
// eye's ray further on, to the floor of the way or to one of its sides.
#pragma once

namespace beyond {

constexpr const char* kWayVertex = R"(
attribute vec3 in_Position;
uniform mat4 gm_Matrices[5];
uniform vec3 Stands;    // the corner of the door's drawing. The opening is given from there
uniform vec4 Side;      // where the two sides of the way are, where it starts on the way out, and the height of its floor
uniform vec4 Out;       // the way out; 1 if the next room is lit, 2 if its light falls through into this one; 1 if stairs go down there, 2 if the hero came up them
varying vec3 from, way; // the place in the opening, and the ray to there
varying vec3 light;     // where the way starts
void main() {
    from = in_Position + Stands;
    gl_Position = gm_Matrices[4] * vec4(from, 1.0);
    way = from - EyeAt;
    vec2 along = abs(Out.yx);
    vec3 foot = vec3(along * (Side.x + Side.y) * 0.5 + Out.xy * (Side.z - 6.0), Side.w);
    light = limited(dull_light(foot, vec3(0.0, 0.0, 1.0), 0.80, 0.55, 0.35));
}
)";

constexpr const char* kWayFragment = R"(
varying vec3 from, way;
varying vec3 light;
uniform vec4 Side, Out;
uniform vec2 Post;      // where the door's drawing starts beside the way, and its rows for a pixel of height
uniform vec4 Flat;      // the picture of the floor,
uniform vec2 Frames;    // and where that of the door is on the same canvas
uniform vec3 Next;      // the light of the next room
uniform vec4 Stair;     // the stone of the walls, and how much of it the game shows there
uniform sampler2D gm_BaseTexture;
const float kFalls = 0.5;  // of stairs
void main() {
    vec2 aside = abs(Out.yx);
    float along = dot(from.xy, aside), turn = dot(way.xy, aside), leads = dot(way.xy, Out.xy), start = dot(from.xy, Out.xy) - Side.z;
    turn += turn < 0.0 ? -0.001 : 0.001;
    float falls = min(Out.w, 1.0) * kFalls;
    float to_floor = (Side.w - falls * start - from.z) / min(way.z + falls * leads, -0.001);
    float to_side = ((turn < 0.0 ? Side.x : Side.y) - along) / turn;
    bool lies = to_floor < to_side;
    vec3 at = from + way * min(to_floor, to_side);
    float deep = max(dot(at.xy, Out.xy) - Side.z, 0.0), high = at.z - Side.w, across = dot(at.xy, aside);
    // The game has a floor there too, two by two tiles. The sides go on with the stones of the posts.
    float tile = Post.x + 8.2 + (across - Side.x) / (Side.y - Side.x) * 15.6;
    vec2 spot = aside * tile + Out.xy * (Side.z + clamp(mod(deep, 16.0), 0.2, 15.8)) - Flat.xy + Flat.zw;
    if (!lies) {
        float stone = 1.0 + mod(deep, 5.0);
        spot = aside * (Post.x + (turn < 0.0 ? stone : 32.0 - stone)) + Out.xy * (Side.z + high * Post.y) - Flat.xy + Frames;
    }
    vec4 pixel = texture2D(gm_BaseTexture, sharp_at(spot, Canvas.zw) * Canvas.xy);
    vec3 colour = toned(mix(vec3(0.20, 0.18, 0.20), pixel.rgb / max(pixel.a, 0.004), step(0.5, pixel.a)), vec3(1.0));
    // Little light gets where floor and sides meet, and the less the deeper.
    float corner = lies ? min(across - Side.x, Side.y - across) : max(high, 0.0);
    float open = 0.45 + 0.55 * smoothstep(0.0, 5.0, corner), fade = 0.70 * exp2(deep * -0.26), far = deep / 26.0;
    // Where light falls through, it is seen at the far end, and the near one stays dark: so it is a way, and no door of the floor's colour.
    float through = max(Out.z - 1.0, 0.0);
    vec3 lit = (light * fade * (1.0 - 0.75 * through) + Next * (min(Out.z, 1.0) * min(far * far * (0.7 + 0.6 * through), 0.5 + 0.4 * through))) * (lies ? 1.0 : 0.80);
    // As in the drawing they wind down to the left, and those that he came up to the right: each step is a wedge with a pale worn edge, and the next one
    // begins in its shadow. Of a way to the south one sees no more than its first eleven pixels. So its steps are narrow, turn around a place far
    // behind the post, and keep their light.
    if (Out.w > 0.5 && lies) {
        bool ahead = Out.y > 0.5, right = (Out.y > Out.x) ^^ (Out.w > 1.5);
        float turns = ahead ? 0.11 : 0.42, behind = ahead ? 14.0 : 1.0;
        vec2 from_post = vec2((right ? Side.y - across : across - Side.x) + behind, deep + (ahead ? 0.0 : 1.5));
        float wide = length(from_post), turned = atan(from_post.y, from_post.x) / turns, stair = floor(turned), part = turned - stair, pale = min(1.1, 0.42 * turns * wide);
        float edge = 1.0 - smoothstep(pale - 0.2, pale + 0.2, (1.0 - part) * turns * wide + (ahead ? 0.12 : 0.25) * sin(wide * 1.9 + stair * 4.0));
        vec3 stone = toned(Stair.rgb, vec3(1.0));
        colour = mix(stone * mix(1.0, 0.35 + 0.65 * smoothstep(0.05, 0.45, part), min(stair, 1.0)), mix(stone, vec3(dot(stone, vec3(0.30, 0.59, 0.11))), 0.4) * 1.7, edge);
        lit = light * (Stair.a * (ahead ? exp2(-0.2 * stair) : 0.8 * exp2(-0.8 * stair)));
        open = 1.0;
    }
    gl_FragColor = vec4(shoulder(colour * lit * open) * 0.8, 1.0);
}
)";

}  // namespace beyond
