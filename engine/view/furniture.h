// What stands in the houses and shops of the village and of the miners, built from shapes (modeller.h) in the colours of the paint box:
// tables and stools (furniture_tables.cpp), beds (furniture_beds.cpp), what has boards and doors (furniture_shelves.cpp), and stoves,
// barrels and what a smith needs (furniture_stoves.cpp). Each is as large as the picture of the game that it stands for. And what stands on
// tables and counters (furniture_things.cpp), and what nobody moves (furniture_heavy.cpp).
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include <initializer_list>

#include "view/fires.h"
#include "view/food.h"
#include "view/paint_box.h"
#include "view/village_models.h"

namespace beyond {

// By the first tile of their pieces (pieces.h). nullptr if it is none of them.
const VillageBody* find_table(int column, int row);
const VillageBody* find_bed(int column, int row);
const VillageBody* find_shelf(int column, int row);
const VillageBody* find_stove(int column, int row);
const VillageBody* find_heavy(int column, int row);
// By the first tile in kUponTable. Its foot is at 0, on the table, and `x`, `y`, `wide` and `deep` say where it darkens that.
const VillageBody* find_table_thing(int column, int row);

// A fire that burns in one of them, or iron that is still hot on a table: the middle of its drawing (fires.h) as seen from the upper left corner
// of the picture, and the foot of a flame that stands.
struct Hearth {
    int column, row;
    double x, y, z;
    RoomFire::Kind kind;
};
const Hearth* find_hearth(int column, int row);

// Between two corners, one about as large as `size`
void add_coals(Modeller& to, const Dot& from, const Dot& till, double z, double size, int seed, PaintBox::Colour black = PaintBox::kBlack);
// A smith's, `at` in its picture
void add_anvil(Modeller& to, const Vector& at, int seed);
// The half of a turned body that the viewer sees. Nobody sees more of what stands on a shelf, but for an eye that goes around it (all_around.h).
void add_half(Modeller& to, const Vector& foot, std::initializer_list<Modeller::Ring> rings, const Modeller::Paint& paint);
// Where somebody cooks (meals.h). The pan of a range may be empty: nullptr
using Cook = void (*)(Modeller& to, const food::Vessel& pan);
void add_fireplace(Modeller& to, int seed, Cook cook);
void add_stove(Modeller& to, int seed, Cook cook);
void add_range(Modeller& to, int seed, Cook cook);
// The publican draws beer from the keg beside the rack of mugs.
void add_tapped_keg(Modeller& to, int seed);
// A piece of a trunk with its bark on, sawn off and put up as a stool
void add_trunk_stool(Modeller& to, int seed);
// What people have at home, the same in every house. Both stand on `foot`: a round jug that one lifts by a ring, and beer.
void add_ring_jug(Modeller& to, const Vector& foot, double size, PaintBox::Colour ring = PaintBox::kRose);
void add_beer(Modeller& to, const Vector& foot, double turn = 0);

}  // namespace beyond
