#include "library/benchmark.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>

#include "language/keys.h"
#include "view/fitting.h"
#include "view/quality_choice.h"

namespace beyond {

void Benchmark::enter(const std::string& name) {
    places_.emplace_back().name = name;
    is_there_ = true;
    last_ = -1;
}

void Benchmark::shown(double now, double late_after, const TimeSpent& spent) {
    if (!is_there_) return;
    const double passed = now - last_;
    const bool is_first = last_ < 0;
    last_ = now;
    if (is_first || passed <= 0) return;  // The one before was still dark.
    Place& place = places_.back();
    place.pictures++;
    place.seconds += passed;
    if (passed > place.longest) place.longest = passed, place.why = spent.text(passed);
    place.busy += spent.work();
    times_.push_back({static_cast<float>(passed), passed > late_after});
}

void Benchmark::set_drawing(double seconds) {
    if (!places_.empty()) places_.back().drawing = seconds;
}

Benchmark::Place Benchmark::all() const {
    Place all;
    int measured = 0;
    for (const Place& place : places_) {
        all.pictures += place.pictures;
        all.seconds += place.seconds;
        all.longest = std::max(all.longest, place.longest);
        all.busy += place.busy;
        all.drawing += place.drawing;
        measured += place.drawing > 0;
    }
    if (measured > 0) all.drawing /= measured;
    return all;
}

double Benchmark::slowest() const {
    if (times_.empty()) return 0;
    double even = 0;
    size_t in_time = 0;
    for (const Time& time : times_) {
        if (time.is_late) continue;
        even += static_cast<double>(time.seconds);
        in_time++;
    }
    if (in_time > 0) even /= static_cast<double>(in_time);
    std::vector<double> times;
    for (const Time& time : times_) times.push_back(time.is_late ? static_cast<double>(time.seconds) : even);
    const size_t count = std::max<size_t>((times.size() + 50) / 100, 1);
    std::partial_sort(times.begin(), times.begin() + static_cast<std::ptrdiff_t>(count), times.end(), std::greater<>());
    double sum = 0;
    for (size_t i = 0; i < count; i++) sum += times[i];
    return static_cast<double>(count) / sum;
}

double Benchmark::late() const {
    if (times_.empty()) return 0;
    const auto late = std::count_if(times_.begin(), times_.end(), [](const Time& time) { return time.is_late; });
    return static_cast<double>(late) / static_cast<double>(times_.size());
}

double Benchmark::hardest() const {
    double most = 0;
    for (const Place& place : places_) most = std::max(most, place.drawing);
    return most;
}

// The place that asks for the most decides, because the others look no better for it.
Verdict judge(const Benchmark& benchmark, const Drawn& drawn) {
    constexpr double kSome = 0.02;  // so many of all pictures may come late: something else always runs, too
    const bool is_smooth = benchmark.late() <= kSome;
    if (!drawn.in_hd) return {is_smooth ? text::options_benchmark_verdict_flat_runs : text::options_benchmark_verdict_flat_struggles};

    const double seconds = benchmark.hardest();
    const int quality = static_cast<int>(drawn.quality);
    const auto fits = [&](int other) {
        const Quality wanted = static_cast<Quality>(other);
        const int scale = wanted == Quality::kSmallest ? std::min(kLeastSteps, drawn.plain) : drawn.plain;
        return QualityChoice::has_time(QualityChoice::guess(seconds, drawn.quality, drawn.scale, wanted, scale), other > quality);
    };
    if (is_smooth) {
        // Whether there is time for the best one can only be told from the full one, as where the program chooses.
        int better = seconds > 0 ? (is_full(drawn.quality) ? kQualities - 1 : static_cast<int>(Quality::kFull)) : quality;
        while (better > quality && !fits(better)) better--;
        if (better <= quality) return {text::options_benchmark_verdict_runs, drawn.quality};
        return {text::options_benchmark_verdict_better_runs_too, drawn.quality, better + 1};
    }
    const bool is_too_much = seconds > QualityChoice::kMost, is_busy = benchmark.all().work() > QualityChoice::kMost;
    if (!is_too_much && !is_busy) return {text::options_benchmark_verdict_something_else, drawn.quality};
    if (quality == 0) return {text::options_benchmark_verdict_flat_is_faster, drawn.quality, 0};
    int lighter = quality - 1;
    while (lighter > 0 && !(is_too_much && fits(lighter))) lighter--;
    const bool is_enough = is_too_much && fits(lighter);
    return {is_enough ? text::options_benchmark_verdict_would_run : text::options_benchmark_verdict_is_faster, static_cast<Quality>(lighter), lighter + 1};
}

}  // namespace beyond
