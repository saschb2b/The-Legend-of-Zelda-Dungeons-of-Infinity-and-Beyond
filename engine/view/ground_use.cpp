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

// Spreads the smallest numbers of a part of a field to all sides, once there and once back. `row` is how many lie in a row of all of it.
void spread(float* first, int row, int width, int height, float straight) {
    const float slanted = straight * 1.4142f;
    // What the row before has to say, and then each number to the next one
    const auto take = [&](float* here, const float* before) {
        here[0] = std::min({here[0], before[0] + straight, before[width > 1] + slanted});
        for (int x = 1; x + 1 < width; x++) here[x] = std::min(std::min(here[x], before[x] + straight), std::min(before[x - 1], before[x + 1]) + slanted);
        if (width > 1) here[width - 1] = std::min({here[width - 1], before[width - 1] + straight, before[width - 2] + slanted});
    };
    for (int y = 0; y < height; y++) {
        float* const here = first + static_cast<ptrdiff_t>(y) * row;
        if (y > 0) take(here, here - row);
        for (int x = 1; x < width; x++) here[x] = std::min(here[x], here[x - 1] + straight);
    }
    for (int y = height; y-- > 0;) {
        float* const here = first + static_cast<ptrdiff_t>(y) * row;
        if (y + 1 < height) take(here, here + row);
        for (int x = width - 1; x-- > 0;) here[x] = std::min(here[x], here[x + 1] + straight);
    }
}

}  // namespace

std::vector<float> distance_to_edge(const std::vector<uint8_t>& inside, int width, int height, float most) {
    std::vector<float> in(inside.size(), 0.5f - most);
    // Further away than `most` from all that is marked nothing changes.
    int left = width, top = height, right = -1, bottom = -1;
    for (int y = 0; y < height; y++) {
        const uint8_t* const row = &inside[static_cast<size_t>(y * width)];
        const uint8_t* const first = std::find(row, row + width, uint8_t{1});
        if (first == row + width) continue;
        const uint8_t* last = row + width;
        while (!last[-1]) last--;
        left = std::min(left, static_cast<int>(first - row)), right = std::max(right, static_cast<int>(last - row));
        top = std::min(top, y), bottom = y + 1;
    }
    if (right < 0) return in;
    const int reach = static_cast<int>(most) + 1;
    left = std::max(left - reach, 0), top = std::max(top - reach, 0), right = std::min(right + reach, width), bottom = std::min(bottom + reach, height);
    std::vector<float> out(in);
    const auto each = [&](const auto& set) {
        for (int y = top; y < bottom; y++) {
            for (size_t at = static_cast<size_t>(y * width + left), end = at + static_cast<size_t>(right - left); at < end; at++) set(at);
        }
    };
    each([&](size_t at) { in[at] = inside[at] ? most : 0, out[at] = inside[at] ? 0 : most; });
    const size_t first = static_cast<size_t>(top * width + left);
    spread(&in[first], width, right - left, bottom - top, 1);
    spread(&out[first], width, right - left, bottom - top, 1);
    each([&](size_t at) { in[at] = inside[at] ? in[at] - 0.5f : 0.5f - out[at]; });
    return in;
}

GroundUse::GroundUse(const GroundPlan& ground) : across_(ground.width() / kStep + 2), down_(ground.height() / kStep + 2) {
    measure_walls(ground);
    walk(ground);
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
    soften(shut_, 3, 3);
    spread(near_.data(), across_, across_, down_, kStep);
}

// Every number becomes the mean of those around it, once along the rows and once down for each pass.
void GroundUse::soften(std::vector<float>& field, int passes, int reach) const {
    std::vector<float> last;
    for (int pass = 0; pass < 2 * passes; pass++) {
        last = field;
        const int stride = pass % 2 ? across_ : 1, limit = pass % 2 ? down_ : across_;
        for (int at = 0; at < across_ * down_; at++) {
            const int own = pass % 2 ? at / across_ : at % across_;
            float sum = 0;
            for (int i = -reach; i <= reach; i++) sum += last[static_cast<size_t>(at + (std::clamp(own + i, 0, limit - 1) - own) * stride)];
            field[static_cast<size_t>(at)] = sum / static_cast<float>(2 * reach + 1);
        }
    }
}

// The shortest ways between all doors, a little away from the walls.
void GroundUse::walk(const GroundPlan& ground) {
    walked_.assign(near_.size(), 0.0f);
    const int columns = ground.columns, rows = ground.rows;
    const auto is_free = [&](int column, int row) { return column >= 0 && row >= 0 && column < columns && row < rows && !ground.walls[ground.around(column, row)]; };
    const auto is_way = [&](int column, int row) { return is_free(column, row) && ground.ways[ground.around(column, row)]; };
    std::vector<int> group(static_cast<size_t>(columns * rows), -1), starts;
    for (int at = 0; at < columns * rows; at++) {
        if (group[static_cast<size_t>(at)] >= 0 || !is_way(at % columns, at / columns)) continue;
        // All tiles of one door
        std::vector<int> found{at};
        group[static_cast<size_t>(at)] = static_cast<int>(starts.size());
        for (size_t i = 0; i < found.size(); i++) {
            for (const int next : {found[i] - 1, found[i] + 1, found[i] - columns, found[i] + columns}) {
                if (next < 0 || next >= columns * rows || group[static_cast<size_t>(next)] >= 0 || !is_way(next % columns, next / columns)) continue;
                group[static_cast<size_t>(next)] = static_cast<int>(starts.size());
                found.push_back(next);
            }
        }
        starts.push_back(found[found.size() / 2]);
    }
    std::vector<float> marks(static_cast<size_t>(columns * rows));
    for (size_t from = 0; from + 1 < starts.size(); from++) {
        constexpr float kNever = 1e9f;
        std::vector<float> far(static_cast<size_t>(columns * rows), kNever);
        std::vector<int> before(far.size(), -1);
        using Next = std::pair<float, int>;
        std::priority_queue<Next, std::vector<Next>, std::greater<Next>> open;
        far[static_cast<size_t>(starts[from])] = 0;
        open.push({0.0f, starts[from]});
        while (!open.empty()) {
            const auto [way, at] = open.top();
            open.pop();
            if (way > far[static_cast<size_t>(at)]) continue;
            for (int i = 0; i < 9; i++) {
                const int across = i % 3 - 1, down = i / 3 - 1, column = at % columns + across, row = at / columns + down;
                if (i == 4 || !is_free(column, row) || !is_free(column, at / columns) || !is_free(at % columns, row)) continue;
                const int next = row * columns + column;
                const float beside = near_[static_cast<size_t>(row * 2 * across_ + column * 2)];
                const float cost = (across && down ? 1.4142f : 1.0f) * (1 + 1.6f * std::max(1 - beside / 26, 0.0f)) * (1 - 0.25f * std::min(marks[static_cast<size_t>(next)], 1.0f));
                if (way + cost >= far[static_cast<size_t>(next)]) continue;
                far[static_cast<size_t>(next)] = way + cost;
                before[static_cast<size_t>(next)] = at;
                open.push({way + cost, next});
            }
        }
        for (size_t to = from + 1; to < starts.size(); to++) {
            for (int at = starts[to]; at >= 0; at = before[static_cast<size_t>(at)]) marks[static_cast<size_t>(at)] += 1;
        }
    }
    // Between rails everybody goes all day.
    for (size_t at = 0; at < ground.rails.size(); at++) marks[at] = std::max(marks[at], static_cast<float>(ground.rails[at]));
    for (int row = 0; row < down_; row++) {
        for (int column = 0; column < across_; column++) {
            const int there_x = std::min(column / 2, columns - 1), there_y = std::min(row / 2, rows - 1);
            walked_[static_cast<size_t>(row * across_ + column)] = std::min(marks[static_cast<size_t>(there_y * columns + there_x)], 1.6f);
        }
    }
    // Nobody walks on a line. Soft passes make a band of it.
    soften(walked_, 3, 2);
    for (float& number : walked_) number = std::min(number * 3.2f, 1.0f);
}

}  // namespace beyond
