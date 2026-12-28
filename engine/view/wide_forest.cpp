#include "view/wide_forest.h"

#include <algorithm>

#include "view/plants.h"
#include "view/surroundings.h"

namespace beyond {

void WideForest::open(int floor, Quality quality, double unit, const TiltedCamera::Sides& seen, const TiltedCamera::Sides& soon) {
    // In the better qualities the trees south of the rooms are a part of those (surroundings.h).
    const auto is_wanted = [&](const TiltedCamera::Sides& more) { return floor == 0 && (more.left > 0 || more.right > 0 || (more.bottom > 0 && !is_full(quality))); };
    is_seen_ = is_wanted(seen);
    const bool stays = is_wanted(soon);
    if (!is_seen_ && !stays) {
        close();
        return;
    }
    if (rooms_.trunks.empty()) rooms_.trunks = Surroundings::trunks_of_rooms();
    unit_ = stays ? std::max(unit, unit_) : unit;  // what is painted for the larger of two pictures does for the other one
    grove_.open(quality, unit_, PlantSight());
    is_open_ = true;
}

void WideForest::close() {
    if (is_open_) grove_.close();
    is_open_ = is_ready_ = false;
    unit_ = 0;
}

bool WideForest::prepare(bool gently) {
    is_ready_ = is_open_ && !grove_.prepare(rooms_, gently);
    return is_open_ && !is_ready_;
}

}  // namespace beyond
