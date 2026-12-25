// Winter in the village (RoomModel::snows, NovaSeasons.gml). It is the same village, and one knows everything again: snow lies where it stays, on
// roofs, on whatever is level, on leaves and against the foot of walls, and what is walked on, cut, lifted or read looks out of it.
//
// Nobody has built anything anew for that. What is there gets its snow as it is made: the ground while it is painted (ground_snow.h), bodies after they
// are built (snow_caps.h), the roofs of houses with them (house_snow.cpp), and whatever grows with its leaves (snow_leaves.h).
#pragma once

#include <cstdint>

namespace beyond {

// Its colour without any light on it. In the winter's sun that is just white: what is brighter loses all light and shade (kShoulder in shaders.h), and snow
// would look like paint.
constexpr uint32_t kSnowColour = 0xC0C1C5;
constexpr uint32_t kTroddenSnowColour = 0xB2B4B9;  // where people have walked on it
constexpr uint32_t kIceColour = 0xA9C8DC;

// On what grows, from thin and shaded to thick. These are colours like those of plants (kPlantPalette).
constexpr float kSnowOnLeaves[3][3] = {{0.55f, 0.60f, 0.70f}, {0.72f, 0.74f, 0.78f}, {0.78f, 0.79f, 0.80f}};

}  // namespace beyond
