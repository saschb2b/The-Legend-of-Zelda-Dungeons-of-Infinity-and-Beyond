#include "app/extra_pictures.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace beyond {

namespace {

bool is_another(double value, double before) { return std::fabs(value - before) > 0.2 * before; }

}  // namespace

int ExtraPictures::every(double now, double refresh, double steps, double step, double picture) {
    // After so many refreshes there is a step anyway. And if a step lasts 2.75 of them, one after every second would keep every other step waiting.
    const int none = static_cast<int>(std::ceil(0.99 / steps));
    const auto fits = [&](int pace) { return pace == 1 || pace >= none || std::fabs(std::remainder(1 / steps, pace)) < 1e-6; };
    const auto least = [&](double part) {
        int pace = 1;
        while (pace < none && (step + picture > part * refresh * pace || !fits(pace))) pace++;
        return pace;
    };
    const int sure = least(1 - kReserve), just = least(1 - kReserve / 2), boldest = least(kFarTooMuch);
    if (pace_ == 0 || is_another(picture, picture_)) {
        *this = {};
        picture_ = picture;
        pace_ = sure;
        try_from(now);
        if (picture > 0) missed_ = 0;  // It is no try where that is known
    }
    int pace = std::max(pace_, is_bold_ ? boldest : just);
    if (missed_ >= kMany) do pace++; while (!fits(pace));
    if (pace > pace_) {
        rest_from(now);
    } else if (now >= next_ && pace > boldest) {
        do pace--; while (!fits(pace));
        is_bold_ = pace < sure;
        try_from(now);
    }
    pace_ = pace;
    // Forgive one late picture in sixty. A fixed allowance per second penalises the fastest displays most.
    forgotten_ = 1 / (steps * pace);
    return pace < none ? pace : 0;
}

void ExtraPictures::miss(double now) { missed_ = std::max(missed_ - (now - std::exchange(last_, now)) * forgotten_, 0.0) + 1; }

void ExtraPictures::try_from(double now) {
    tried_ = last_ = now;
    next_ = now + wait_;
    missed_ = kMany - kStrict;
}

// What did not last is tried less and less often.
void ExtraPictures::rest_from(double now) {
    wait_ = now - tried_ < kMoment ? std::min(2 * wait_, kLongest) : kShortest;
    next_ = now + wait_;
    missed_ = 0;
    is_bold_ = false;
}

void OwnWork::add(int64_t step, double work, double rooms) {
    const double most = 2 * usual_ + 0.002;
    if (work > most) long_ = step;
    usual_ += (std::min(work - rooms, most) - usual_) * 0.05;
}

}  // namespace beyond
