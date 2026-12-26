#include "app/pretended_display.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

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
    constexpr double kMost = 8;  // steps. After more the game stood still
    if (new_at_ >= 0 && steps > 0 && steps < kMost) uneven_.push_back(static_cast<double>(refresh_ - new_at_) / rate_ - steps / 60);
    new_at_ = refresh_;
    moment_ = moment;
}

void PretendedDisplay::show_again() {
    wait();
    again_++;
}

std::string PretendedDisplay::tell() {
    const auto count = static_cast<double>(std::max<size_t>(uneven_.size(), 1)), seconds = static_cast<double>(refresh_ - std::exchange(first_, refresh_)) / rate_;
    double sum = 0, most = 0;
    int off = 0;
    for (const double by : uneven_) {
        sum += std::fabs(by);
        most = std::max(most, std::fabs(by));
        off += std::fabs(by) > 0.6 / rate_;
    }
    char text[240];
    std::snprintf(text, sizeof text, "%.1f new pictures a second and %.1f shown again, for %.1f s. They stay %.2f ms too long or too short, %.1f ms at most, %d of them by a refresh or more",
                  count / seconds, again_ / seconds, seconds, sum * 1000 / count, most * 1000, off);
    uneven_.clear();
    again_ = 0;
    return text;
}

}  // namespace beyond
