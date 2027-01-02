#include "view/ground_use.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <queue>
#include <utility>

#include "view/cells.h"

namespace beyond {

namespace {

// Spreads the smallest numbers of a field to all sides, once there and once back, row by row. `before` is the row that has been done last, if any.
void spread(float* here, const float* before, int width, float straight, bool back) {
    const float slanted = straight * 1.4142f;
    if (before) {
        here[0] = std::min({here[0], before[0] + straight, before[width > 1] + slanted});
        for (int x = 1; x + 1 < width; x++) here[x] = std::min(std::min(here[x], before[x] + straight), std::min(before[x - 1], before[x + 1]) + slanted);
        if (width > 1) here[width - 1] = std::min({here[width - 1], before[width - 1] + straight, before[width - 2] + slanted});
    }
    for (int x = 1; !back && x < width; x++) here[x] = std::min(here[x], here[x - 1] + straight);
    for (int x = width - 1; back && x-- > 0;) here[x] = std::min(here[x], here[x + 1] + straight);
}

#if defined(__3DS__)
// Same sweep as spread(), updating only pixels where `inside` is 0 and treating `inside` != 0 as 0.0f,
// so the outside distance shares the single float buffer without overwriting the inside distances.
void spread_outside(float* here, const float* before, const uint8_t* inside, const uint8_t* before_inside, int width, float straight, bool back) {
    const float slanted = straight * 1.4142f;
    const auto of = [](const float* row, const uint8_t* mask, int x) { return mask[x] ? 0.0f : row[x]; };
    if (before) {
        if (!inside[0]) here[0] = std::min({here[0], of(before, before_inside, 0) + straight, of(before, before_inside, width > 1) + slanted});
        for (int x = 1; x + 1 < width; x++) {
            if (inside[x]) continue;
            here[x] = std::min(std::min(here[x], of(before, before_inside, x) + straight),
                               std::min(of(before, before_inside, x - 1), of(before, before_inside, x + 1)) + slanted);
        }
        if (width > 1 && !inside[width - 1]) {
            here[width - 1] = std::min({here[width - 1], of(before, before_inside, width - 1) + straight, of(before, before_inside, width - 2) + slanted});
        }
    }
    for (int x = 1; !back && x < width; x++) {
        if (!inside[x]) here[x] = std::min(here[x], of(here, inside, x - 1) + straight);
    }
    for (int x = width - 1; back && x-- > 0;) {
        if (!inside[x]) here[x] = std::min(here[x], of(here, inside, x + 1) + straight);
    }
}
#endif

// Every number becomes the mean of those around it, once along the rows and once down for each pass. A sum goes along: one comes, and one goes.
template <int kReach>
void soften(std::vector<float>& field, int width, int height, int passes) {
    constexpr float kEach = 1.0f / (2 * kReach + 1);
    std::vector<float> last, sums(static_cast<size_t>(width));
    for (int pass = 0; pass < 2 * passes; pass++) {
        last = field;
        const auto row_of = [&](int y) { return &last[static_cast<size_t>(std::clamp(y, 0, height - 1) * width)]; };
        const bool down = pass % 2;
        if (down) {
            std::fill(sums.begin(), sums.end(), 0.0f);
            for (int i = -kReach; i <= kReach; i++) std::transform(sums.begin(), sums.end(), row_of(i), sums.begin(), [](float sum, float more) { return sum + more; });
        }
        for (int y = 0; y < height; y++) {
            float* const to = &field[static_cast<size_t>(y * width)];
            if (down) {
                const float *const comes = row_of(y + kReach + 1), *const goes = row_of(y - kReach);
                for (int x = 0; x < width; x++) to[x] = sums[static_cast<size_t>(x)] * kEach, sums[static_cast<size_t>(x)] += comes[x] - goes[x];
                continue;
            }
            const float* const from = row_of(y);
            const auto value = [&](int x) { return from[std::clamp(x, 0, width - 1)]; };
            float sum = 0;
            for (int i = -kReach; i <= kReach; i++) sum += value(i);
            for (int x = 0; x < width; x++) to[x] = sum * kEach, sum += value(x + kReach + 1) - value(x - kReach);
        }
    }
}

}  // namespace

EdgeField::EdgeField(std::vector<uint8_t> inside, int width, int height, float most)
#if defined(__3DS__)
    : inside_(std::move(inside)), width_(width), height_(height), most_(most), in_(width, height, 0.5f - most), left_(width), top_(height) {}
#else
    : inside_(std::move(inside)), width_(width), height_(height), most_(most), in_(inside_.size(), 0.5f - most), left_(width), top_(height) {}
#endif

bool EdgeField::step(int pixels) {
    for (int sum = 0; sum < pixels; done_++) {
        const bool is_first = stage_ == kFindBox;
        if (done_ == (is_first ? height_ : bottom_ - top_)) {
            if (is_first) {
                const int reach = static_cast<int>(most_) + 1;
                if (right_ < 0) stage_ = kJoin;
                left_ = std::max(left_ - reach, 0), top_ = std::max(top_ - reach, 0), right_ = std::min(right_ + reach, width_), bottom_ = std::min(bottom_ + reach, height_);
#if !defined(__3DS__)
                if (stage_ != kJoin) out_ = in_;
#endif
            }
            stage_++, done_ = 0;
        }
        if (stage_ >= kDone) return false;
        do_row(done_);
        sum += stage_ == kFindBox ? width_ / 8 : right_ - left_;
    }
    return true;
}

void EdgeField::do_row(int y) {
    if (stage_ == kFindBox) {
        const uint8_t* const row = &inside_[static_cast<size_t>(y * width_)];
        const uint8_t* const first = std::find(row, row + width_, uint8_t{1});
        if (first == row + width_) return;
        const uint8_t* last = row + width_;
        while (!last[-1]) last--;
        left_ = std::min(left_, static_cast<int>(first - row)), right_ = std::max(right_, static_cast<int>(last - row));
        top_ = std::min(top_, y), bottom_ = y + 1;
        return;
    }
    const bool back = stage_ == kInUp || stage_ == kOutUp;
    const int width = right_ - left_;
    const int row_y = back ? bottom_ - 1 - y : top_ + y;
    const size_t at = static_cast<size_t>(row_y * width_ + left_);
    const uint8_t* const inside = &inside_[at];
#if defined(__3DS__)
    float* const in = in_.row(row_y) + left_;
    if (stage_ == kFill) {
        for (int x = 0; x < width; x++) in[x] = inside[x] ? most_ : 0.0f;
    } else if (stage_ == kFillOut) {
        for (int x = 0; x < width; x++) {
            if (!inside[x]) in[x] = most_;
        }
    } else if (stage_ == kJoin) {
        for (int x = 0; x < width; x++) in[x] = inside[x] ? in[x] - 0.5f : 0.5f - in[x];
    } else if (stage_ <= kInUp) {
        const float* const before = y > 0 ? in_.row(row_y + (back ? 1 : -1)) + left_ : nullptr;
        spread(in, before, width, 1, back);
    } else {
        const float* const before = y > 0 ? in_.row(row_y + (back ? 1 : -1)) + left_ : nullptr;
        const uint8_t* const before_inside = y > 0 ? inside + (back ? width_ : -width_) : nullptr;
        spread_outside(in, before, inside, before_inside, width, 1, back);
    }
#else
    float* const in = &in_[at];
    float* const out = &out_[at];
    if (stage_ == kFill) {
        for (int x = 0; x < width; x++) in[x] = inside[x] ? most_ : 0, out[x] = inside[x] ? 0 : most_;
    } else if (stage_ == kJoin) {
        for (int x = 0; x < width; x++) in[x] = inside[x] ? in[x] - 0.5f : 0.5f - out[x];
    } else {
        float* const field = stage_ <= kInUp ? in : out;
        spread(field, y > 0 ? field + (back ? width_ : -width_) : nullptr, width, 1, back);
    }
#endif
}

GroundUse::GroundUse(const GroundPlan& ground) : GroundUse(ground, InSteps()) {
    while (step(ground)) {}
}

GroundUse::GroundUse(const GroundPlan& ground, InSteps) : across_(ground.width() / kStep + 2), down_(ground.height() / kStep + 2) {
    measure_walls(ground);
    find_doors(ground);
}

// The shortest ways between all doors, a little away from the walls
bool GroundUse::step(const GroundPlan& ground) {
    if (next_ > doors_.size()) return false;
    if (next_ < only_doors_ && next_ + 1 < doors_.size()) return walk_from(next_++, ground), true;
    next_ = doors_.size() + 1;
    tread(ground);
    return true;
}

void GroundUse::measure_walls(const GroundPlan& ground) {
    near_.assign(static_cast<size_t>(across_ * down_), kFar);
    constexpr int kPart = kTile / kStep;
    for (int row = 0; row < down_; row++) {
        for (int column = 0; column < across_; column++) {
            // A number lies where up to four tiles meet.
            for (int i = 0; i < 4; i++) {
                const int there_x = (column + kPart - i % 2) / kPart - 1, there_y = (row + kPart - i / 2) / kPart - 1;
                if (there_x > ground.columns || there_y > ground.rows) continue;
                if (ground.walls[ground.around(there_x, there_y)]) near_[static_cast<size_t>(row * across_ + column)] = 0;
            }
        }
    }
    shut_.resize(near_.size());
    for (size_t i = 0; i < near_.size(); i++) shut_[i] = near_[i] > 0 ? 0.0f : 1.0f;
    soften<3>(shut_, across_, down_, 3);
    for (const bool back : {false, true}) {
        for (int i = 0; i < down_; i++) {
            float* const row = &near_[static_cast<size_t>((back ? down_ - 1 - i : i) * across_)];
            spread(row, i > 0 ? row + (back ? across_ : -across_) : nullptr, across_, kStep, back);
        }
    }
}

static bool is_free(const GroundPlan& ground, int column, int row) {
    return column >= 0 && row >= 0 && column < ground.columns && row < ground.rows && !ground.walls[ground.around(column, row)];
}

void GroundUse::find_doors(const GroundPlan& ground) {
    const int columns = ground.columns, all = columns * ground.rows;
    marks_.resize(static_cast<size_t>(all));
    std::vector<uint8_t> seen(marks_.size());
    const auto take = [&](int at) {
        if (at < 0 || at >= all || seen[static_cast<size_t>(at)] || !ground.ways[ground.around(at % columns, at / columns)] || !is_free(ground, at % columns, at / columns)) return false;
        return seen[static_cast<size_t>(at)] = 1, true;
    };
    std::vector<int> found;
    for (int first = 0; first < all; first++) {
        if (!take(first)) continue;
        // All tiles of one door
        found.assign(1, first);
        for (size_t i = 0; i < found.size(); i++) {
            for (const int next : {found[i] - 1, found[i] + 1, found[i] - columns, found[i] + columns}) {
                if (take(next)) found.push_back(next);
            }
        }
        doors_.push_back(found[found.size() / 2]);
    }
    only_doors_ = doors_.size();
    treads_.assign(only_doors_, 1.0f);
    for (const GroundPlan::Goal& goal : ground.goals) {
        if (std::find(doors_.begin(), doors_.end(), goal.tile) == doors_.end()) doors_.push_back(goal.tile), treads_.push_back(goal.treads);
    }
}

// To all doors after it
void GroundUse::walk_from(size_t door, const GroundPlan& ground) {
    constexpr float kNever = 1e9f;
    const int columns = ground.columns;
    std::vector<float> far(marks_.size(), kNever);
    std::vector<int> before(far.size(), -1);
    using Next = std::pair<float, int>;
    std::priority_queue<Next, std::vector<Next>, std::greater<Next>> open;
    far[static_cast<size_t>(doors_[door])] = 0;
    open.push({0.0f, doors_[door]});
    size_t left = doors_.size() - door - 1;
    while (!open.empty()) {
        const auto [way, at] = open.top();
        open.pop();
        if (way > far[static_cast<size_t>(at)]) continue;
        if (std::find(doors_.begin() + static_cast<ptrdiff_t>(door) + 1, doors_.end(), at) != doors_.end() && --left == 0) break;
        const int own_column = at % columns, own_row = at / columns;
        for (int i = 0; i < 9; i++) {
            const int across = i % 3 - 1, down = i / 3 - 1, column = own_column + across, row = own_row + down;
            if (i == 4 || !is_free(ground, column, row) || !is_free(ground, column, own_row) || !is_free(ground, own_column, row)) continue;
            const size_t next = static_cast<size_t>(row * columns + column);
            const float beside = near_[static_cast<size_t>(row * 2 * across_ + column * 2)];
            const float cost = (across && down ? 1.4142f : 1.0f) * (1 + 1.6f * std::max(1 - beside * (1 / 26.0f), 0.0f)) * (1 - 0.25f * std::min(marks_[next], 1.0f));
            if (way + cost >= far[next]) continue;
            far[next] = way + cost;
            before[next] = at;
            open.push({way + cost, static_cast<int>(next)});
        }
    }
    for (size_t to = door + 1; to < doors_.size(); to++) {
        const float treads = treads_[to];
        for (int at = doors_[to]; at >= 0; at = before[static_cast<size_t>(at)]) {
            // Where several quiet ways meet they stay as quiet as one.
            float& marks = marks_[static_cast<size_t>(at)];
            marks = treads < 1 ? std::max(marks, treads) : marks + 1;
        }
    }
}

void GroundUse::tread(const GroundPlan& ground) {
    const int columns = ground.columns, rows = ground.rows;
    walked_.resize(near_.size());
    // Between rails everybody goes all day.
    for (size_t at = 0; at < ground.rails.size(); at++) marks_[at] = std::max(marks_[at], static_cast<float>(ground.rails[at]));
    for (int row = 0; row < down_; row++) {
        for (int column = 0; column < across_; column++) {
            const int there_x = std::min(column / 2, columns - 1), there_y = std::min(row / 2, rows - 1);
            walked_[static_cast<size_t>(row * across_ + column)] = std::min(marks_[static_cast<size_t>(there_y * columns + there_x)], 1.6f);
        }
    }
    // Nobody walks on a line. Soft passes make a band of it.
    soften<2>(walked_, across_, down_, 3);
    for (float& number : walked_) number = std::min(number * 3.2f, 1.0f);
    // Where the last stones give way to a path, feet have pressed the middle flat.
    for (const GroundPlan::End& end : ground.ends) {
        for (int row = 0; row < down_; row++) {
            for (int column = 0; column < across_; column++) {
                const float x = static_cast<float>(column * kStep), y = static_cast<float>(row * kStep);
                const float much = soft_step(-100, -30, end.along(x, y)) * soft_step(34, 15, end.along(x, y)) * soft_step(12, 4, std::fabs(end.across(x, y)));
                float& worn = walked_[static_cast<size_t>(row * across_ + column)];
                worn = std::max(worn, much);
            }
        }
    }
}

}  // namespace beyond
