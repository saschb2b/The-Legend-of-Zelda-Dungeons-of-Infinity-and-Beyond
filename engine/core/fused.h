// a * b + c for doubles, rounded once, as the player's processor does it for GameMaker. Some C libraries, that of MinGW for one, only
// come close. The one for floats is in core/single.h.
#pragma once

namespace beyond {

double fused(double a, double b, double c);

}  // namespace beyond
