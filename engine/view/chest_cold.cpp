#include "view/chest_cold.h"

#include <algorithm>

#include "view/chest_motion.h"
#include "view/stage.h"

namespace beyond {

Pour cold_from(const ChestKind& kind, double since, float x, float front) {
    constexpr int kSmall = 20;                                 // pixels
    constexpr float kWells = 100, kRises = 34, kRisen = 62;    // the steps in which as much comes as the lid lets out, and those in which what lay in there leaves it
    constexpr float kMuch = 0.90f, kRuns = 0.45f, kLock = 3.6f, kFind = 8.5f, kReach = 90, kBefore = 0.5f;
    constexpr Colour kLight{1.50f, 1.74f, 2.05f};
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
    cold.clears = kFind * (1 - softly(part_of(static_cast<float>(since), kRises, kRisen)));
    cold.light = kLight * softly(lid);  // for as long as any of it is there
    cold.reach = kReach;
    return cold;
}

}  // namespace beyond
