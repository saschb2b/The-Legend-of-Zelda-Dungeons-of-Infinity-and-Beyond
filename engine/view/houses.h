// The houses of the village. The game's tiles say where one stands, what its roof is covered with, and where its front has a door and
// windows. All the rest is built here: walls of timber and plaster, of rubble or of cut blocks, hipped roofs of single tiles with a light
// ridge, chimneys, windows that glow (house_fronts.cpp, house_roofs.cpp).
//
// Nothing stands where the game lets somebody walk, and what reaches out from a wall lies over the line of its foot by a few pixels only.
#pragma once

#include <cstdint>
#include <vector>

#include "view/cells.h"
#include "view/modeller.h"
#include "view/prop_builder.h"
#include "view/props.h"
#include "view/vector.h"

namespace beyond {

struct House {
    enum class Cover : uint8_t { kBlue, kRed, kGreen, kGolden, kPlanks, kLeaves };
    enum class Front : uint8_t { kPlaster, kRubble, kBlocks, kWoven };
    static constexpr int kFrontRows = 2;
    static constexpr double kWall = kFrontRows * kTile * kPropRise;  // how high its eaves are

    int left = 0, top = 0, columns = 0, rows = 0;  // of the roof in the game's picture, in tiles. The front lies below it
    Cover cover = Cover::kBlue;
    Front front = Front::kPlaster;
    bool lower = true;                             // it stands on the lower floor
    int door = -1;                                 // where the opening of its door begins, in pixels from its left end. Below 0: there is none
    std::vector<int> windows, jars;                // the middle of each window and of each bottle on its wall, in the same way
    int seed = 0;                                  // makes one differ from the next
    double x = 0, y = 0, z = 0;                    // in the room: its upper left corner on the ground that it stands on

    double wide() const { return columns * kTile; }
    double deep() const { return rows * kTile; }
    bool overgrown() const { return cover == Cover::kLeaves; }
};

// All whose tiles are known. What has other ones stays as they are.
std::vector<House> find_houses(const Props& props);
// Its roofs, one behind the other if it is deep, counted from its upper left corner on the ground.
std::vector<Props::Roof> roofs_of(const House& house);

// Whoever builds one: its upper left corner on the ground is at 0, and the foot of its front at house.deep(). `shades` gets the shade below its
// eaves, which goes to the same place as what is built.
void add_front(Modeller& to, const House& house, std::vector<Corner>& shades);
Vector add_roof(Modeller& to, const House& house);  // gives the place where its smoke comes out, below 0 without a chimney

// Builds all of them, and says in `props` which tiles are theirs and where their roofs are.
void build_houses(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
