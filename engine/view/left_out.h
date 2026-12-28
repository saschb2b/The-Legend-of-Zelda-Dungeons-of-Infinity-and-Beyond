// Which quads of a mesh are left out when parts of it are drawn: what is drawn in another way (thinning.h), and what stands beside the picture.
//
// Plain data in and out, so it can be tested by itself.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace beyond {

class LeftOut {
public:
    void clear() { runs_.clear(); }
    void add(uint32_t first, uint32_t count) {
        if (count > 0) runs_.push_back({first, first + count});
    }
    // After all of them, in any order: one run of those that touch or lie over each other.
    void join() {
        std::sort(runs_.begin(), runs_.end(), [](const Run& one, const Run& other) { return one.first < other.first; });
        size_t kept = 0;
        for (const Run& run : runs_) {
            if (kept > 0 && run.first <= runs_[kept - 1].end) runs_[kept - 1].end = std::max(runs_[kept - 1].end, run.end);
            else runs_[kept++] = run;
        }
        runs_.resize(kept);
    }
    // Runs of fewer quads stay in after all: every one that is left out costs another call.
    void only_from(uint32_t least) {
        runs_.erase(std::remove_if(runs_.begin(), runs_.end(), [&](const Run& run) { return run.end - run.first < least; }), runs_.end());
    }
    // Calls `draw(first, count)` for the others in a part of the mesh, once they are joined.
    template <typename Draw>
    void each_other(uint32_t first, uint32_t count, Draw&& draw) const {
        const uint32_t end = first + count;
        auto run = std::upper_bound(runs_.begin(), runs_.end(), first, [](uint32_t at, const Run& one) { return at < one.end; });
        for (; run != runs_.end() && run->first < end; ++run) {
            if (run->first > first) draw(first, run->first - first);
            first = std::min(run->end, end);
        }
        if (first < end) draw(first, end - first);
    }

private:
    struct Run {
        uint32_t first, end;
    };
    std::vector<Run> runs_;
};

}  // namespace beyond
