// What stands beside the door to a boss, as carvings (carvings.h).
//
// Plain data, so it can be tested by itself.
#pragma once

#include "view/carvings.h"

namespace beyond {

// The two of them beside each other: a pillar with an eye, or half of a head whose mouth is the door. It is one tile deeper than the wall.
const Carving& gate_guard(bool is_head);

}  // namespace beyond
