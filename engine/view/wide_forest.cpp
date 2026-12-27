#include "view/wide_forest.h"

#include "view/plants.h"
#include "view/surroundings.h"

namespace beyond {

void WideForest::open(int floor, Quality quality, double unit, const TiltedCamera::Sides& seen) {
    // In the better qualities the trees south of the rooms are a part of those (surroundings.h).
    const bool is_wanted = floor == 0 && (seen.left > 0 || seen.right > 0 || (seen.bottom > 0 && !is_full(quality)));
    if (!is_wanted) {
        close();
        return;
    }
    if (rooms_.trunks.empty()) rooms_.trunks = Surroundings::trunks_of_rooms();
    grove_.open(quality, unit, PlantSight());
    is_open_ = true;
}

void WideForest::close() {
    if (is_open_) grove_.close();
    is_open_ = is_ready_ = false;
}

bool WideForest::prepare(bool gently) {
    is_ready_ = is_open_ && !grove_.prepare(rooms_, gently);
    return is_open_ && !is_ready_;
}

}  // namespace beyond
