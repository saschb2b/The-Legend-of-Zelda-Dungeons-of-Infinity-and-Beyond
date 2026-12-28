// What has come down onto the floors of the mines from what is over them (storey_mines.h), as a list for the ground (GroundTrace): rock where nobody has built a house,
// coal where the cart goes by, and water beside a fall. The ground lays what comes of it, and keeps it off ways, doors and holes.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <vector>

namespace beyond {

struct GroundTrace;
struct StoreySite;

void mark_the_mines(const StoreySite& site, std::vector<GroundTrace>& to);

}  // namespace beyond
