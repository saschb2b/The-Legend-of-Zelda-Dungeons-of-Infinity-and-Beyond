// The kinds of trees in the forest, and which one stands where.
//
// The game has one large tree there. Here some of them are oaks, limes, willows and firs, in groups as they grow in a real wood, and one is very old. Each
// stands on the same foot as the game's: its trunk, its roots and what stops Link lie where they always did. What kind one is comes from its place, so it is the
// same on the title, on the way down to him and in the game.
#pragma once

#include "view/plants.h"

namespace beyond {

enum class ForestKind : uint8_t {
    kRound,   // that of the game's own picture
    kOak,     // wide, of separate clouds of leaves with dark boughs between them
    kLime,    // tall, with small leaves and a smooth trunk
    kWillow,  // its twigs hang down
    kFir,
    kAncient, // half of it is dead
};
constexpr int kForestKinds = 6;
const Tree& forest_tree(ForestKind kind);
bool is_of_forest(const Tree& tree);  // any of these

// Whether this trunk (wood_plans.h) suits it. All of them do for the game's own one.
bool suits(const Tree& tree, int trunk);
// Some have a trunk that one sees going on inside of their crown, so what it goes on from may not lean away from there.
bool can_stand_on(const Tree& tree, int trunk);
// Its foot has a picture of each of those (kPlantCells): the trunk on it, and the picture that is most like a trunk.
int trunk_on_picture(const Tree& tree, int number);
int picture_of_trunk(const Tree& tree, int trunk);

// `x` and `y`: the middle of its trunk
ForestKind forest_kind_at(double x, double y);

}  // namespace beyond
