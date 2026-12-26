#include "library/time_spent.h"

#include <algorithm>
#include <cmath>

namespace beyond {

void TimeSpent::add(Part part, std::string_view work, double seconds) {
    if (seconds < kShort) return;
    const auto known = std::find_if(works_.begin(), works_.end(), [&](const Work& one) { return one.part == part && one.name == work; });
    if (known != works_.end()) known->seconds += seconds;
    else works_.push_back({part, std::string(work), seconds});
}

double TimeSpent::on(std::string_view work) const {
    double seconds = 0;
    for (const Work& one : works_) {
        if (one.name == work) seconds += one.seconds;
    }
    return seconds;
}

void TimeSpent::clear() {
    for (double& part : parts_) part = 0;
    works_.clear();
}

std::string TimeSpent::text(double passed) const {
    constexpr double kLate = 0.050, kLittle = 0.1;
    constexpr const char* kNames[] = {"steps", "drawing", "showing it", "elsewhere"};
    if (passed < kLate) return {};

    struct Named {
        std::string text;
        double seconds;
    };
    const auto join = [&](std::vector<Named>& all, const char* between) {
        std::stable_sort(all.begin(), all.end(), [](const Named& one, const Named& other) { return one.seconds > other.seconds; });
        std::string text;
        for (const Named& one : all) {
            if (one.seconds >= passed * kLittle) text += (text.empty() ? "" : between) + one.text;
        }
        return text;
    };
    const auto named = [](const std::string& name, double seconds) { return Named{name + " " + std::to_string(std::lround(seconds * 1000)), seconds}; };

    std::vector<Named> parts;
    double rest = passed;
    for (int part = 0; part < kParts; part++) {
        std::vector<Named> works;
        for (const Work& work : works_) {
            if (work.part == part) works.push_back(named(work.name, work.seconds));
        }
        const std::string inside = join(works, ", ");
        parts.push_back(named(kNames[part], parts_[part]));
        if (!inside.empty()) parts.back().text += ": " + inside;
        rest -= parts_[part];
    }
    parts.push_back(named(kNames[kParts], rest));
    return join(parts, "; ");
}

}  // namespace beyond
