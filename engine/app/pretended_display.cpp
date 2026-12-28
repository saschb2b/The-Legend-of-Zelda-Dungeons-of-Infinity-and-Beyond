#include "app/pretended_display.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "system/clock.h"

namespace beyond {

void PretendedDisplay::wait() {
    const double now = Clock::now();
    if (begun_ < 0) begun_ = now;
    refresh_ = std::max(refresh_ + 1, static_cast<int64_t>(std::ceil((now - begun_) * rate_)));
    for (double left = 0; left = begun_ + static_cast<double>(refresh_) / rate_ - Clock::now(), left > 0;) Clock::sleep(left);
}

void PretendedDisplay::show(double moment) {
    wait();
    const double steps = moment - moment_;
    Shown shown{refresh_, true, std::nullopt};
    if (new_at_ >= 0 && steps > 0) shown.uneven = static_cast<double>(refresh_ - new_at_) / rate_ - steps / 60;
    shown_.push_back(shown);
    new_at_ = refresh_;
    moment_ = moment;
}

void PretendedDisplay::show_again() {
    wait();
    shown_.push_back({refresh_, false, std::nullopt});
}

// What there was after this refresh
std::string PretendedDisplay::describe(int64_t after) const {
    constexpr double kLong = 0.1;  // seconds. After so much more the game stood still, as when a floor is built, and that says nothing about the others
    std::vector<int64_t> pictures;
    int again = 0, count = 0, off = 0, stands = 0;
    double sum = 0, worst = 0, stood = 0;
    for (const Shown& shown : shown_) {
        if (shown.at <= after) continue;
        if (shown.is_new) pictures.push_back(shown.at);
        else again++;
        const double by = std::fabs(shown.uneven.value_or(0));
        if (by > kLong) {
            stands++;
            stood += by;
        } else if (shown.uneven) {
            count++;
            sum += by;
            worst = std::max(worst, by);
            off += by > 0.6 / rate_;
        }
    }
    size_t most = 0;  // in a second, whenever it begins
    for (size_t first = 0, last = 0; last < pictures.size(); last++) {
        while (static_cast<double>(pictures[last] - pictures[first]) > rate_ - 0.5) first++;
        most = std::max(most, last + 1 - first);
    }
    const double seconds = std::max(static_cast<double>(refresh_ - after) / rate_ - stood, 1 / rate_);
    char text[280];
    std::snprintf(text, sizeof text, "%.1f new pictures a second, %d in the fullest one, and %.1f shown again. They stay %.2f ms too long or too short, "
                  "%.1f ms at most, %d of them by a refresh or more, and the game stood still %d times, for %.1f s",
                  static_cast<double>(pictures.size()) / seconds, static_cast<int>(most), again / seconds,
                  sum * 1000 / std::max(count, 1), worst * 1000, off, stands, stood);
    return text;
}

std::string PretendedDisplay::tell() const {
    const auto last = static_cast<int64_t>(10 * rate_);
    return describe(0) + ". In the last ten seconds " + describe(std::max<int64_t>(refresh_ - last, 0));
}

}  // namespace beyond
