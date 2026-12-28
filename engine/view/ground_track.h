// Where something large has crawled for years: the track that it has worn into a floor of bare rock (GroundStyle::track). It is always one line that closes in
// itself, a ring, or an eight in a long room, and keeps two tiles and more away from every wall. This game has walls that are hollow, and a track that ends at one
// would say where. So it only knows how a room is shaped, and nothing of what is in it. One that is too narrow has none.
#pragma once

#include <vector>

#include "view/ground_use.h"

namespace beyond {

// How much of it a place has, from 0 beside it to 1 on it, for each number of GroundUse. Empty: there is none.
std::vector<float> find_track(const GroundUse& use);

}  // namespace beyond
