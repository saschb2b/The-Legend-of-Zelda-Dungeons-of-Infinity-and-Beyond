// Pictures that this program paints by itself, for the shaders of the view: noise, the fine structures of stone and wood, grass and
// leaves. All of them are 256 pixels high and go on at the other side of every edge.
#pragma once

#include "core/png.h"

namespace beyond {

constexpr int kPatternSide = 256;

// Each is made in parts, because on a slow processor a whole one would keep a picture of the game waiting. Without one it is made at once.
//
// Red and green change softly from place to place, blue is a net between cells, and alpha is another number for every pixel.
constexpr int kNoiseParts = 4;
Pixels make_noise();
void make_noise(Pixels& picture, int part);

// Eight pictures side by side. In the first one every channel is the light on a structure of its own: stone, wood, broken rock and cloth, 4
// pixels for each one of the game. In the next one blades of grass lie over each other. There red and green are the way in which one leans, blue how much
// light reaches it, and alpha is the same for all of it. The third one is for bark: it stays empty until that is painted (bark_picture.h) and lies there twice beside
// each other. The fourth one is a stone as a mason leaves it: how it falls to the right and to the next row, up to `kWorkedSteep`, how light it is, and how far its
// edges have chipped there. The other half has the bed of water and the light on that, which are painted later (bed_pictures.h). Until then it is plain sand.
constexpr double kWorkedSteep = 1.6;
constexpr int kGrainWidth = 8 * kPatternSide, kGrainParts = 9, kGrownBark = 2 * kPatternSide;
Pixels make_grain();
void make_grain(Pixels& picture, int part);

// Leaves that hang over each other in 16 rows of 16: across a leaf, along it, how much light reaches it, and one number for each.
constexpr int kLeavesParts = 4;
Pixels make_leaves();
void make_leaves(Pixels& picture, int part);

}  // namespace beyond
