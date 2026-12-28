// The six sides of the light of a tall window in the air (shafts.h), for an eye that goes around the player and can stand in it. Each is to be seen from inside
// only (Graphics::kOneSided), so it goes around as a floor does for whoever stands on that.
#pragma once

#include <array>

#include "draw/graphics.h"

namespace beyond {

// Across the window and down it, from -1 to 1, and on the way of its light from the glass (0) to the floor (1), as in shaft_shaders.h
inline std::array<Corner, 24> shaft_sides() {
    constexpr uint32_t kWhite = 0xffffffff;
    return {{{-1, -1, 0, kWhite, 0, 0}, {1, -1, 0, kWhite, 0, 0},  {1, -1, 1, kWhite, 0, 0},  {-1, -1, 1, kWhite, 0, 0},   // the upper one,
             {-1, -1, 0, kWhite, 0, 0}, {-1, -1, 1, kWhite, 0, 0}, {-1, 1, 1, kWhite, 0, 0},  {-1, 1, 0, kWhite, 0, 0},    // the left one,
             {1, -1, 0, kWhite, 0, 0},  {1, 1, 0, kWhite, 0, 0},   {1, 1, 1, kWhite, 0, 0},   {1, -1, 1, kWhite, 0, 0},    // the right one,
             {-1, 1, 0, kWhite, 0, 0},  {-1, 1, 1, kWhite, 0, 0},  {1, 1, 1, kWhite, 0, 0},   {1, 1, 0, kWhite, 0, 0},     // the lower one,
             {-1, -1, 0, kWhite, 0, 0}, {-1, 1, 0, kWhite, 0, 0},  {1, 1, 0, kWhite, 0, 0},   {1, -1, 0, kWhite, 0, 0},    // the glass
             {-1, -1, 1, kWhite, 0, 0}, {1, -1, 1, kWhite, 0, 0},  {1, 1, 1, kWhite, 0, 0},   {-1, 1, 1, kWhite, 0, 0}}};  // and the floor
}

}  // namespace beyond
