// The crowns of the forest's other trees (forest_trees.h). Each is made in its own way, as such a tree grows: an oak of separate clouds of leaves with dark boughs
// between them, a lime as an egg with leaves like scales, a willow of strands that hang, a fir of tiers of twigs, and the oldest one of a few clouds that
// are left on dead boughs.
//
// All of them take a sight and leave out what is not seen from there, so the same tree stands on the title, in the game and before an eye that goes around it.
#pragma once

#include <vector>

#include "view/plants.h"

namespace beyond {

// Four corners for each leaf and each piece of a bough, from the back to the front.
std::vector<Corner> grow_oak(const Tree& tree, int seed, const PlantSight& sight);
std::vector<Corner> grow_lime(const Tree& tree, int seed, const PlantSight& sight);
std::vector<Corner> grow_willow(const Tree& tree, int seed, const PlantSight& sight);
std::vector<Corner> grow_fir(const Tree& tree, int seed, const PlantSight& sight);
std::vector<Corner> grow_ancient(const Tree& tree, int seed, const PlantSight& sight);
// A cloud of an oak by itself, half so wide and half so high
std::vector<Corner> grow_cloud(const Tree& tree, int seed, const PlantSight& sight, double wide, double tall);

}  // namespace beyond
