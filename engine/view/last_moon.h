// The moon to the right and behind a traveller crossing the bridge.
// The visible disc is low on the horizon. Diffuse light comes from the bright sky above it.
#pragma once

#include "view/lighting.h"

namespace beyond {

constexpr Lighting::Sun kRoofMoon{{0.816f, 0.127f, 0.564f}, {0.816f, 0.127f, 0.564f},
                                  {-0.816f / 0.564f, -0.127f / 0.564f, 0.115f}, 0.28f};

}  // namespace beyond
