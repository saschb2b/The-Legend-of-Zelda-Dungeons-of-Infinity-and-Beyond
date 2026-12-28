// The shaders of what is around and above the floors: the glow behind the rooms, the night sky, and light that falls on something found.
#pragma once

#include "view/last_night.h"

namespace beyond {

// What a room stands in (kBehind in distant_shaders.h). Alpha is the row in the picture, which says the lens how far away it is.
constexpr const char* kBackVertex = R"(
attribute vec2 in_Position;
attribute vec2 in_TextureCoord;
uniform mat4 gm_Matrices[5];
varying vec4 colour;
void main() {
    gl_Position = gm_Matrices[4] * vec4(in_Position, 0.0, 1.0);
    colour = vec4(behind(in_TextureCoord), in_TextureCoord.y);
}
)";
constexpr const char* kBackFragment = "varying vec4 colour;\nvoid main() { gl_FragColor = colour; }\n";

constexpr const char* kStarsFragment = kLastNight;

}  // namespace beyond
