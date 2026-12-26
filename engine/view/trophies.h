// What the people of the village have hung on their walls: a portrait, the skull of a bull, the head of a demon and two masks.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/modeller.h"

namespace beyond {

class PropBuilder;
struct Relief;
struct RoomTiles;

struct Trophy {
    static constexpr int kKinds = 5, kBull = 1;  // its skull also lies in the desert (village_bones.cpp)
    static constexpr int kColumns = 4, kRows = 2;  // tiles
    int kind = 0;
    int column = 0, row = 0;  // of its upper left tile, from the room's corner

    static int tile(int kind, int at);  // of the sheet
};
// Only those that are whole and hang in a wall
std::vector<Trophy> find_trophies(const RoomTiles& tiles);
// As seen from the front, as large as its picture
void add_trophy(Modeller& to, int kind);
// `x` and `y` are the room's corner.
void add_trophies(PropBuilder& to, const std::vector<Trophy>& trophies, const Relief& relief, double x, double y);

}  // namespace beyond
