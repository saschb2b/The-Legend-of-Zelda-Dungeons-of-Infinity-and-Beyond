// What rises over the rooms of the mines (floor 10): the town of the dwarves goes on up there, cut into the mountain. On the ledge of the rock lies a street, low houses
// stand in the boulders behind it, and the rock over them carries the next street, a little further back, until the dark takes them. A few panes shine, in the rooms that
// the game keeps dark as well. Now and then a miner pushes his cart along the lowest street, with a lantern on it, and its light runs over boards and doors that nobody
// has seen before.
//
// It tells nothing: there is no ladder and no opening, nothing below the ledge gets any of that light, and no pane and no lantern is ever as low as the player.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

#include "view/lamps.h"
#include "view/upper_storey.h"

namespace beyond {

struct Hall;
const Hall& hall_of_the_mines();

// The wall along which the cart rolls, or nullptr for a room that has none like that. None goes through a fall.
const UpperStorey::Run* find_street_of_cart(const std::vector<UpperStorey::Run>& runs, const std::vector<UpperStorey::Mark>& marks);
// Where its lantern is so many steps after it has come. False: it has gone by (StoreyMoment::Habit)
bool roll_cart(const UpperStorey& storey, int times, int age, Lamp& lamp);

}  // namespace beyond
