#include "app/timings.h"

#include <algorithm>

#include "core/log.h"

namespace beyond {

void Timings::begin_step() {
    if (!on_) return;
    for (std::vector<float>& part : steps_) part.push_back(0);
}

void Timings::add(Part part, double seconds) {
    if (on_ && !steps_[part].empty()) steps_[part].back() += static_cast<float>(seconds);
}

void Timings::print() const {
    constexpr const char* kNames[kParts] = {"steps", "their scripts", "their collisions", "drawing", "its scripts", "graphics chip after it"};
    if (!on_ || steps_[0].empty()) return;
    log_line("the start took %.0f milliseconds", start_ * 1000);
    log_line("%zu steps, milliseconds    average    median   slowest", steps_[0].size());
    for (int part = 0; part < kParts; part++) {
        std::vector<float> times = steps_[part];
        double sum = 0;
        for (const float time : times) sum += static_cast<double>(time);
        const auto slowest = std::max_element(times.begin(), times.end());
        const auto step = slowest - times.begin();
        const double most = static_cast<double>(*slowest);
        if (part == kGraphicsChip && most <= 0) continue;  // nobody has measured it
        const auto middle = times.begin() + static_cast<std::ptrdiff_t>(times.size() / 2);
        std::nth_element(times.begin(), middle, times.end());
        log_line("%-24s %9.3f %9.3f %9.3f in step %lld", kNames[part], sum * 1000 / static_cast<double>(times.size()),
                 static_cast<double>(*middle) * 1000, most * 1000, static_cast<long long>(step));
    }
}

}  // namespace beyond
