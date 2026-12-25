#include "library/frame_rate.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void FrameRate::shown(double now, double late_after) {
    constexpr double kNews = 0.499;  // seconds. A little less than half of one, or an even game would wait for one picture more
    if (last_ < 0) {
        counted_ = now;
    } else {
        newest_ = (newest_ + 1) % kPlaces;
        pictures_[static_cast<size_t>(newest_)] = {now - last_, now - last_ > late_after};
        known_ = std::min(known_ + 1, kPlaces);
    }
    last_ = now;
    if (now - counted_ < kNews) return;
    counted_ = now;
    count();
}

void FrameRate::interrupt() {
    last_ = -1;
    known_ = 0;
}

void FrameRate::count() {
    double passed = 0, pictures = 0;
    longest_ = 0;
    for (int i = 0; i < known_ && passed < 1; i++) {
        const double seconds = before(i).seconds;
        if (seconds <= 0) continue;
        const double part = std::min(1.0, (1 - passed) / seconds);
        pictures += part;
        passed += part * seconds;
        longest_ = std::max(longest_, seconds);
    }
    if (passed > 0) speed_ = static_cast<int>(std::lround(pictures / passed));
}

int FrameRate::strokes(Strokes& to) const {
    constexpr double kSteps = 60;  // a second
    int count = 0;
    for (int place = kPlaces - 1; count < known_ && place >= 0; count++) {
        const Picture& picture = before(count);
        to[static_cast<size_t>(count)] = {place, picture.seconds, picture.is_late};
        place -= static_cast<int>(std::clamp(std::lround(picture.seconds * kSteps), 1L, static_cast<long>(kPlaces)));
    }
    return count;
}

}  // namespace beyond
