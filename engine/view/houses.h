// The houses of the village. The game's tiles say where one stands, what its roof is covered with, and where its front has a door and
// windows. The rest is built here after its drawings: a thick rim of wood around calm slopes and a raised field, and below it a low light front
// (house_roofs.cpp, house_fronts.cpp). The design is the game's, the making is ours.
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
    static constexpr int kFallenKinds = 4;
    struct Fallen { double x, y; uint8_t from; };  // on its roof, counted from the same corner: a leaf, or a petal that is pink, red or golden
    std::vector<Fallen> fallen;
    std::vector<int> windows, jars;                // the middle of each window and of each bottle on its wall, in the same way
    int seed = 0;                                  // makes one differ from the next
    double x = 0, y = 0, z = 0;                    // in the room: its upper left corner on the ground that it stands on

    double wide() const { return columns * kTile; }
    double deep() const { return rows * kTile; }
    bool overgrown() const { return cover == Cover::kLeaves; }
};

// All whose tiles are known. What has other ones stays as they are.
std::vector<House> find_houses(const Props& props);
// Where its roof is, counted from its upper left corner on the ground.
std::vector<Props::Roof> roofs_of(const House& house);

// Whoever builds one: its upper left corner on the ground is at 0, and the foot of its front at house.deep(). `shades` gets the shade below its
// eaves, which goes to the same place as what is built.
void add_front(Modeller& to, const House& house, std::vector<Corner>& shades);
Vector add_roof(Modeller& to, const House& house, std::vector<Corner>& shades);  // gives the place where its smoke comes out, below 0 if it has none

// Builds all of them, and says in `props` which tiles are theirs and where their roofs are.
void build_houses(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
