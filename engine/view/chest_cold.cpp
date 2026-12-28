#include "view/chest_cold.h"

#include <algorithm>

#include "view/chest_motion.h"
#include "view/stage.h"

namespace beyond {

Pour cold_from(const ChestKind& kind, double since, float x, float front) {
    constexpr int kSmall = 20, kWells = 66;  // pixels, and the steps in which as much comes as the lid lets out
    constexpr float kMuch = 0.50f, kRuns = 0.34f, kLock = 3.6f, kReach = 44, kBefore = 0.5f;
    constexpr Colour kLight{0.42f, 0.54f, 0.72f};
    Pour cold;
    cold.much = 0;
    if (kind.wide <= kSmall || kind.is_present) return cold;
    const float lid = std::clamp(static_cast<float>(pose_of(kind, since).lid / open_of(kind)), 0.0f, 1.0f), comes = softly(lid) * (1 - softly(part_of(static_cast<float>(since), kWells, kColdEnds)));
    const ChestMouth mouth = mouth_of(kind);
    cold.x = x;
    cold.y = front + kBefore;
    cold.down = kRuns;
    cold.wide = static_cast<float>((mouth.right - mouth.left) / 2);
    cold.high = static_cast<float>(mouth.high);
    cold.deep = static_cast<float>(-mouth.back);
    cold.much = kMuch * comes;
    cold.spares = kLock;
    cold.light = kLight * comes;
    cold.reach = kReach;
    return cold;
}

}  // namespace beyond
