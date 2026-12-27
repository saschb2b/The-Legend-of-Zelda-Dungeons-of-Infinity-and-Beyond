// Whether a page that stands there goes on evenly while something else works beside it. A page can be slow by itself, on a weak chip with a large display, and
// then nobody is to blame for that: what counts is how much longer its pictures take than before.
//
// Plain numbers in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace beyond {

class PagePace {
public:
    // A picture took so many seconds while nothing worked beside it.
    void see_usual(double seconds) { last_[seen_++ % last_.size()] = seconds; }
    // Whether that were enough of them. The first ones tell nothing: they wait for shaders, or seem to be there at once because the chip draws them later.
    bool is_known() const { return seen_ >= last_.size() + kFirst; }
    // And one while something did. True as soon as too many of those came late. Then the next one counts from the beginning.
    bool is_held_up(double seconds) {
        late_ = std::max(late_ + (seconds > std::max(kLong, 2 * usual()) ? 1 : -1), 0);
        if (late_ < kOften) return false;
        late_ = 0;
        return true;
    }

private:
    static constexpr double kLong = 0.06;  // seconds. Little moves on the page
    static constexpr size_t kFirst = 3;
    static constexpr int kOften = 4;       // so many more that were late than others

    // The middle one of the last, so that a single one that took long says nothing
    double usual() const {
        std::array<double, 5> sorted = last_;
        std::sort(sorted.begin(), sorted.end());
        return sorted[sorted.size() / 2];
    }

    std::array<double, 5> last_{};
    size_t seen_ = 0;
    int late_ = 0;
};

}  // namespace beyond
