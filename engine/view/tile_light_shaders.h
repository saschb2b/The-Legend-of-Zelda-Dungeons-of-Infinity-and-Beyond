// The shader for tiles in the light of the game's lamps (tile_light.h).
#pragma once

namespace beyond {

// The numbers of the game's own shader (game/shaders/shd_PixelRender.fsh), which gives them on. 0 is the room, 1 the next one while the picture moves
// over to it. A place outside of both has no light of theirs and stays as it is drawn.
constexpr const char* kGameLamps = R"(
uniform bvec2 Lighting_Status;       // light at all, lamps
uniform bvec2 Lighting_RoomStatus;   // light in room 0, in room 1
uniform vec4 Lighting_RoomRGB0;      // what is there without lamps. The last one is the number of lamps
uniform vec4 Lighting_RoomRGB1;
varying vec2 picture;
varying vec2 place;                  // in the room
varying vec3 lamps_0, lamps_1;       // the light of all of them together
)";

constexpr const char* kTileCorner = R"(
#define MOST 48
attribute vec3 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
uniform vec3 Lighting_LightArray_Pos0[MOST];  // x, y, radius
uniform vec3 Lighting_LightArray_Pos1[MOST];
uniform vec3 Lighting_LightArray_RGB0[MOST];
uniform vec3 Lighting_LightArray_RGB1[MOST];
uniform vec3 Lighting_Link_Pos;
uniform vec3 Lighting_Link_RGB;
// However far away it is, a little of it gets everywhere.
vec3 lamp(vec3 at, vec3 colour) {
    const float kLeast = 0.0185;
    return at.z <= 0.0 ? kLeast * colour : max(2.2 / (1.0 + exp(length(at.xy - place) / (9.0 * at.z) - 2.0)), kLeast) * colour;
}
void main() {
    vec4 at = vec4(in_Position, 1.0);
    gl_Position = gm_Matrices[4] * at;
    picture = in_TextureCoord;
    place = (gm_Matrices[2] * at).xy;
    lamps_0 = lamps_1 = vec3(0.0);
    if (!Lighting_Status.x || !Lighting_Status.y) return;
    vec3 his = lamp(Lighting_Link_Pos, Lighting_Link_RGB);
    if (Lighting_RoomStatus.x) {
        lamps_0 = his;
        for (int i = 0; i < MOST; i++) {
            if (float(i) >= Lighting_RoomRGB0.w) break;
            lamps_0 += lamp(Lighting_LightArray_Pos0[i], Lighting_LightArray_RGB0[i]);
        }
    }
    if (Lighting_RoomStatus.y) {
        lamps_1 = his;
        for (int i = 0; i < MOST; i++) {
            if (float(i) >= Lighting_RoomRGB1.w) break;
            lamps_1 += lamp(Lighting_LightArray_Pos1[i], Lighting_LightArray_RGB1[i]);
        }
    }
}
)";

constexpr const char* kTileFragment = R"(
uniform sampler2D gm_BaseTexture;
uniform float Alpha;
uniform vec4 Lighting_RoomBoundary0;  // left, top, right, bottom
uniform vec4 Lighting_RoomBoundary1;
bool is_inside(vec4 room) { return place.x >= room.x && place.x <= room.z + 1.0 && place.y >= room.y && place.y <= room.w + 1.0; }
vec3 lit(vec3 colour, vec3 always, vec3 lamps) { return Lighting_Status.y ? (always * colour + lamps) * colour : always * colour; }
void main() {
    vec4 pixel = texture2D(gm_BaseTexture, picture);
    vec3 colour = pixel.rgb;
    if (Lighting_Status.x && Lighting_RoomStatus.y && is_inside(Lighting_RoomBoundary1)) colour = lit(colour, Lighting_RoomRGB1.rgb, lamps_1);
    if (Lighting_Status.x && Lighting_RoomStatus.x && is_inside(Lighting_RoomBoundary0)) colour = lit(colour, Lighting_RoomRGB0.rgb, lamps_0);
    gl_FragColor = vec4(colour, pixel.a * Alpha);
}
)";

}  // namespace beyond
