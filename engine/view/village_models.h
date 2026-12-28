// What stands under the open sky of the village, built from shapes (modeller.h) in the colours of the paint box: guardians of stone and graves
// (village_stone.cpp), the weathercock and the gate of the square (village_square.cpp), troughs, benches and fences (village_wood.cpp), the palisade
// and the head of its gate (village_palisade.cpp, palisade_gate.cpp), and what lies in the desert (village_bones.cpp).
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include "view/modeller.h"

namespace beyond {

// `seed` makes one differ from the next.
using VillageModel = void (*)(Modeller& to, int seed);

struct VillageBody {
    int column, row;  // the tile of the sheet where the picture of the whole piece begins (pieces.h)
    VillageModel model;
    double x, y, wide, deep;  // where it darkens the ground: the middle and half of the size, in pixels from there. 0 wide: nowhere
    bool round;
    bool seat = false;  // Somebody sits in its middle, and has brushed the snow off it.
    VillageModel frozen = nullptr;  // what it is in winter instead, if there is water in it
    VillageModel around = nullptr;  // small things beside it, over which one walks
    int early = 0;                  // so many rows before its foot it comes in the order of drawing
    VillageModel snowed = nullptr;  // what it is in winter instead, if its snow is a part of it. Then it gets no other (snow_caps.h).
    VillageModel carved = nullptr;  // what it is at the end of October (pumpkins.h)
};
// nullptr if that piece has none.
const VillageBody* find_village_body(int column, int row);
const VillageBody* find_stone_body(int column, int row);
const VillageBody* find_square_body(int column, int row);
const VillageBody* find_wooden_body(int column, int row);
const VillageBody* find_bones(int column, int row);

// One stake of a palisade, so many tiles high in the game's picture. Its foot is at 0. `beside`: the one to its right, if there is one. It is dark between the two.
struct NextStake {
    int rows = 0, seed = 0;
};
void add_stake(Modeller& to, int rows, int seed, const NextStake& beside = {}, bool snows = false);
// The board over its gate, a drawing of 48 by 24 pixels, and the same with snow on its roof
void add_gate_board(Modeller& to, int seed);
void add_snowed_gate_board(Modeller& to, int seed);
// The rail from a corner post, when the two sides of the fence are drawn separately
void add_south_rail(Modeller& to, int seed);
// A round post, cut off above, on which one sees the rings of its years
void add_post(Modeller& to, double x, double y, double high);

}  // namespace beyond
