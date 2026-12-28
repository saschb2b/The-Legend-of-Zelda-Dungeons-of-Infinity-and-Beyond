#include "view/leaps.h"

#include <algorithm>

namespace beyond {

void Leaps::follow(std::vector<Stand>& stands, int passed) {
    known_.swap(before_);
    known_.clear();
    const double most = kInAStep * passed;
    size_t next = 0;  // They come in nearly the same order as the last time, and so do the pieces of one of them.
    for (Stand& stand : stands) {
        double parted = std::min(stand.touch.air, kMost);
        for (size_t tried = 0; tried < before_.size(); tried++, next++) {
            if (next >= before_.size()) next = 0;
            const Known& one = before_[next];
            if (one.instance != stand.instance) continue;
            parted = one.parted + std::clamp(parted - one.parted, -most, most);
            next++;
            break;
        }
        stand.touch.parted = parted;
        known_.push_back({stand.instance, parted});
    }
}

}  // namespace beyond
