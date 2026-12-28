// The inside of a passage. From the doorway to the meeting of the two halves, in world pixels.
// Until the second room wakes, the same mesh carries on in reverse to a dark end.
#pragma once

#include "view/wall_frame.h"

namespace beyond {

void build_gate_vault(const WallFrame& frame, double half, bool whole, bool fine, std::vector<Corner>& to, double size, bool broken = false);

}  // namespace beyond
