// How the trees of the forest differ for an eye that stands among them (all_around.h). From above their crowns tell one kind from another (forest_crowns.h). Down there one
// sees trunks, and six plans for all of them (wood_plans.h) are a row of columns: so each tree has a stature of its own there. The same wood is made slimmer or thicker over
// its roots, taller or lower, and leans. Its roots stay where they are, because they show what stops Link.
#pragma once

#include <vector>

#include "view/forest_trees.h"
#include "view/plants.h"
#include "view/vector.h"
#include "view/wood.h"

namespace beyond {

struct Stature {
    double thick = 1;                    // its trunk over the roots, beside that of the game's tree
    double forks = 52, top = 93;         // so high its first bough leaves it, and there the last one ends
    double spread = 1;                   // how far these reach out
    double leans = 0, toward = 0;        // so far to one side with every pixel of height, and to which: from the east to the south, in degrees
    double bows = 0;                     // and so far its middle stands out to the other one
    double high = 87.5, wide = 1, tall = 1, turned = 0;  // the middle of its crown, how large that is beside the one that was grown, and how far it is turned around
    bool is_round = false;               // It has no ribs, and one trunk up to its tip.
    bool is_twin = false;                // Two trunks stand on the same roots.
    double bough = 0, bough_to = 0;      // a heavy bough far down: how long it is, and which way it goes
};

// How large the crown of such a tree is grown for that eye, and what the one at this place is like
Tree tree_around(const Tree& tree);
Stature stature_at(const Tree& tree, double x, double y);

// The wood and the crown of a tree whose trunk has its middle there: they are in the room already, and as they were grown. `kind`: that of what has to be added,
// which for shadows is plain.
void shape_wood(std::vector<Corner>& wood, const Stature& stature, const Tree& tree, const Vector& foot, bool coarse, WoodKind kind = WoodKind::kBark);
// One cloud of leaves (grow_cloud) with its middle at that place, over a floor of this height
void put_cloud(const std::vector<Corner>& cloud, const Tree& tree, const Vector& middle, double floor, std::vector<Corner>& to);
void shape_crown(std::vector<Corner>& crown, const Stature& stature, const Tree& tree, const Vector& foot, const PlantSight& sight);

}  // namespace beyond
