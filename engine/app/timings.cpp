#include "app/timings.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "core/log.h"

namespace beyond {

namespace {

double sum_of(const std::vector<float>& times) {
    double sum = 0;
    for (const float time : times) sum += static_cast<double>(time);
    return sum;
}

// The time that is longer than this part of all others, in milliseconds.
double longer_than(double part, std::vector<float>& times) {
    const auto place = times.begin() + static_cast<std::ptrdiff_t>(part * static_cast<double>(times.size()));
    std::nth_element(times.begin(), place, times.end());
    return static_cast<double>(*place) * 1000;
}

}  // namespace

void Timings::begin_step() {
    waits_ = false;
    if (!on_) return;
    for (std::vector<float>& part : steps_) part.push_back(0);
}

void Timings::add(Part part, double seconds) {
    if (on_ && !waits_ && !steps_[part].empty()) steps_[part].back() += static_cast<float>(seconds);
}

void Timings::shown(double now, const TimeSpent& spent) {
    if (shown_ >= 0 && !waits_) {
        add(kBetweenPictures, now - shown_);
        if (const std::string why = spent.text(now - shown_); on_ && !why.empty()) why_[steps_[0].size() - 1] = why;
    }
    shown_ = now;
}

std::vector<std::string> Timings::lines(double late_after) const {
    constexpr const char* kNames[kParts] = {"steps", "their scripts", "their collisions", "drawing", "its scripts", "graphics chip after it", "from picture to picture"};
    if (!on_ || steps_[0].empty()) return {};
    std::vector<std::string> lines;
    char text[200];
    std::snprintf(text, sizeof text, "the start took %.0f milliseconds", start_ * 1000);
    lines.emplace_back(text);
    const std::string count = std::to_string(steps_[0].size()) + " steps, in ms";
    std::snprintf(text, sizeof text, "%-24s %9s %9s %9s %9s", count.c_str(), "average", "median", "1 in 100", "slowest");
    lines.emplace_back(text);
    for (int part = 0; part < kParts; part++) {
        std::vector<float> times = steps_[part];
        const auto slowest = std::max_element(times.begin(), times.end());
        const auto step = static_cast<long long>(slowest - times.begin());
        const double most = static_cast<double>(*slowest) * 1000;
        if (part >= kDrawing) times.erase(std::remove(times.begin(), times.end(), 0.0f), times.end());  // steps without a picture
        if (times.empty()) continue;                                                                    // nobody has measured it
        const double average = sum_of(times) * 1000 / static_cast<double>(times.size()), median = longer_than(0.5, times), seldom = longer_than(0.99, times);
        std::snprintf(text, sizeof text, "%-24s %9.3f %9.3f %9.3f %9.3f in step %lld", kNames[part], average, median, seldom, most, step);
        lines.emplace_back(text);
    }
    if (const std::string late = late_pictures(late_after); !late.empty()) lines.push_back(late);
    return lines;
}

// "2 of 5400 pictures came late, more than 25 ms after the one before. The longest took 412 ms in step 1203, 34 ms in step 20"
std::string Timings::late_pictures(double late_after) const {
    constexpr size_t kLongest = 5;
    const std::vector<float>& times = steps_[kBetweenPictures];
    std::vector<std::pair<float, size_t>> late;
    size_t pictures = 0;
    for (size_t step = 0; step < times.size(); step++) {
        pictures += times[step] > 0;
        if (static_cast<double>(times[step]) > late_after) late.emplace_back(-times[step], step);
    }
    if (pictures == 0) return {};
    char text[120];
    std::snprintf(text, sizeof text, "%zu of %zu pictures came late, more than %.0f ms after the one before", late.size(), pictures, late_after * 1000);
    std::string line = text;
    std::sort(late.begin(), late.end());
    for (size_t i = 0; i < std::min(late.size(), kLongest); i++) {
        std::snprintf(text, sizeof text, "%s%.0f ms in step %zu", i == 0 ? ". The longest took " : ", ", static_cast<double>(-late[i].first) * 1000, late[i].second);
        line += text;
        if (const auto why = why_.find(late[i].second); why != why_.end()) line += " (" + why->second + ")";
    }
    return line;
}

void Timings::print(double late_after) const {
    for (const std::string& line : lines(late_after)) log_line("%s", line.c_str());
}

}  // namespace beyond
