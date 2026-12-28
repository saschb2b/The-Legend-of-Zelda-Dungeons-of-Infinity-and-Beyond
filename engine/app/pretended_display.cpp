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
    const double steps = moment - moment_, by = static_cast<double>(refresh_ - new_at_) / rate_ - steps / 60;
    constexpr double kLong = 0.1;  // seconds. After more the game stood still, as when a floor is built. That time says nothing about the others
    if (new_at_ >= 0 && std::fabs(by) > kLong) {
        stood_ += refresh_ - new_at_;
        stands_++;
    } else if (new_at_ >= 0 && steps > 0) {
        uneven_.push_back(by);
    }
    new_at_ = refresh_;
    moment_ = moment;
}

void PretendedDisplay::show_again() {
    wait();
    again_++;
}

std::string PretendedDisplay::tell() {
    const auto count = static_cast<double>(std::max<size_t>(uneven_.size(), 1)), stood = static_cast<double>(std::exchange(stood_, 0)) / rate_;
    const double seconds = static_cast<double>(refresh_ - std::exchange(first_, refresh_)) / rate_ - stood;
    double sum = 0, most = 0;
    int off = 0;
    for (const double by : uneven_) {
        sum += std::fabs(by);
        most = std::max(most, std::fabs(by));
        off += std::fabs(by) > 0.6 / rate_;
    }
    char text[280];
    std::snprintf(text, sizeof text, "%.1f new pictures a second and %.1f shown again, for %.1f s. They stay %.2f ms too long or too short, %.1f ms at most, "
                  "%d of them by a refresh or more. Besides, the game stood still %d times, for %.1f s in all",
                  count / seconds, again_ / seconds, seconds, sum * 1000 / count, most * 1000, off, stands_, stood);
    uneven_.clear();
    again_ = stands_ = 0;
    return text;
}

}  // namespace beyond
