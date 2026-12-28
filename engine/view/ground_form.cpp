#include "view/ground_form.h"

#include <algorithm>
#include <cmath>

#include "view/cells.h"
#include "view/kerb_boards.h"
#include "view/soft_noise.h"

namespace beyond {

namespace {

// Which corners of tiles sand may cover: those with nothing but sand, the inlay along it and walls around them. South of a floor nobody sees it lean
// on the wall.
bool can_rise(const GroundPlan& ground, int column, int row) {
    for (int i = 0; i < 4; i++) {
        const int x = column - 1 + i % 2, y = row - 1 + i / 2;
        const size_t around = ground.around(x, y);
        const GroundStyle::Sort sort = ground.sort(x * kTile + kTile / 2, y * kTile + kTile / 2);
        if (ground.ways[around] || (i >= 2 && ground.walls[around])) return false;
        if (!ground.walls[around] && !((sort == GroundStyle::kSand || sort == GroundStyle::kKerb) && ground.bare[static_cast<size_t>(y * ground.columns + x)])) return false;
    }
    return true;
}

bool is_shut(const GroundPlan& ground, int column, int row) {
    for (int i = 0; i < 4; i++) {
        if (!ground.walls[ground.around(column - 1 + i % 2, row - 1 + i / 2)]) return false;
    }
    return true;
}

}  // namespace

const GroundForm::Land::Point& GroundForm::Land::point(int column, int row) const {
    return points[static_cast<size_t>(std::clamp(row, 0, rows - 1) * columns + std::clamp(column, 0, columns - 1))];
}

GroundForm::Land::Edge GroundForm::Land::edge(int column, int row) const {
    const int wide = (columns - 1) * kStep / kTile, high = (rows - 1) * kStep / kTile;
    return column >= 0 && row >= 0 && column < wide && row < high ? edges[static_cast<size_t>(row * wide + column)] : Edge{};
}

GroundForm::Land::Point GroundForm::Land::at(double x, double y) const {
    const float across = std::clamp(static_cast<float>(x) / kStep, 0.0f, static_cast<float>(columns - 1)), down = std::clamp(static_cast<float>(y) / kStep, 0.0f, static_cast<float>(rows - 1));
    const int column = static_cast<int>(across), row = static_cast<int>(down);
    const float right = across - static_cast<float>(column), below = down - static_cast<float>(row);
    const Point *const from[4] = {&point(column, row), &point(column + 1, row), &point(column, row + 1), &point(column + 1, row + 1)};
    const float parts[4] = {(1 - right) * (1 - below), right * (1 - below), (1 - right) * below, right * below};
    Point all{0, 0, 0};
    for (int i = 0; i < 4; i++) {
        all.high += from[i]->high * parts[i];
        all.open += from[i]->open * parts[i];
        all.lawn += from[i]->lawn * parts[i];
    }
    return all;
}

float GroundForm::Near::at(double x, double y) const {
    const auto is_there = [&](const Rectangle& timber) { return x >= timber.left && x < timber.right && y >= timber.top && y < timber.bottom; };
    return std::any_of(timbers.begin(), timbers.end(), is_there) ? KerbBoard::kHigh : beside_timbers(x, y);
}

float GroundForm::Near::beside_timbers(double x, double y) const {
    const double across = std::clamp(x / step, 0.0, columns - 1.001), down = std::clamp(y / step, 0.0, rows - 1.001);
    const int column = static_cast<int>(across), row = static_cast<int>(down);
    const auto high_at = [&](int right, int below) { return static_cast<float>(high[static_cast<size_t>((row + below) * columns + column + right)]) / kParts; };
    const float right = static_cast<float>(across - column), below = static_cast<float>(down - row);
    return (high_at(0, 0) * (1 - right) + high_at(1, 0) * right) * (1 - below) + (high_at(0, 1) * (1 - right) + high_at(1, 1) * right) * below;
}

float GroundForm::height_at(double x, double y) const {
    const double across = x / kTile, down = y / kTile;
    float high = (land.empty() ? 0 : land.at(x, y).high) + (near ? near->at(x, y) : 0);
    if (!cloth.empty()) {
        constexpr double kSoft = 0.2;  // of a tile
        for (int i = 0; i < 4; i++) {
            if (is_cloth(static_cast<int>(std::floor(across + (i % 2 ? kSoft : -kSoft))), static_cast<int>(std::floor(down + (i / 2 ? kSoft : -kSoft))))) high += kCloth / 4;
        }
    }
    if (heights.empty()) return high;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    const float right = static_cast<float>(across - column), below = static_cast<float>(down - row);
    const float upper = height(column, row) * (1 - right) + height(column + 1, row) * right, lower = height(column, row + 1) * (1 - right) + height(column + 1, row + 1) * right;
    return high + upper * (1 - below) + lower * below;
}

float GroundForm::round_at(float x, float y) const {
    if (heights.empty()) return 0;
    const float across = x / kTile, down = y / kTile;
    const int column = static_cast<int>(std::floor(across)), row = static_cast<int>(std::floor(down));
    // Through four numbers, from the second to the third one (Catmull and Rom, "A class of local interpolating splines", 1974)
    const auto between = [](float at, float before, float from, float to, float after) {
        return from + 0.5f * at * (to - before + at * (2 * before - 5 * from + 4 * to - after + at * (3 * (from - to) + after - before)));
    };
    float lines[4];
    for (int i = 0; i < 4; i++) {
        const int line = row - 1 + i;
        lines[i] = between(across - static_cast<float>(column), height(column - 1, line), height(column, line), height(column + 1, line), height(column + 2, line));
    }
    return std::max(between(down - static_cast<float>(row), lines[0], lines[1], lines[2], lines[3]), 0.0f);
}

GroundForm find_form(const GroundPlan& ground, const GroundUse& use) {
    GroundForm form;
    form.columns = ground.columns;
    form.rows = ground.rows;
    bool has_sand = false, has_cloth = false, has_spikes = false;
    std::vector<uint8_t> cloth(static_cast<size_t>(ground.columns * ground.rows)), spikes(cloth.size());
    for (size_t at = 0; at < cloth.size(); at++) {
        const int column = static_cast<int>(at) % ground.columns, row = static_cast<int>(at) / ground.columns;
        const GroundStyle::Sort sort = ground.sort(column * kTile + kTile / 2, row * kTile + kTile / 2);
        has_sand = has_sand || sort == GroundStyle::kSand;
        cloth[at] = sort == GroundStyle::kCloth || sort == GroundStyle::kHem;
        has_cloth = has_cloth || cloth[at];
        spikes[at] = sort == GroundStyle::kTeeth;
        has_spikes = has_spikes || spikes[at];
    }
    if (has_cloth) form.cloth = std::move(cloth);
    if (has_spikes) form.spikes = std::move(spikes);
    if (!has_sand) return form;
    // Long waves over all of it, and heaps in every corner, where the wind leaves what it carries. Feet tread both flat.
    constexpr double kLong = 52, kBroad = 46;
    constexpr float kWave = 2.6f, kHeap = 10.5f;
    const NoiseField bends(32, 32, 920 + ground.number * 8), heaps(32, 32, 921 + ground.number * 8);
    // The next room has waves of its own. Where one sees both, these are flat before the border, or an edge of light and shade would run along it.
    const auto left_at = [&](int at, int all) { return ground.goes_on ? soft_step(1, 3, static_cast<float>(std::min(at, all - at))) : 1.0f; };
    form.heights.resize(static_cast<size_t>((ground.columns + 1) * (ground.rows + 1)));
    for (int row = 0; row <= ground.rows; row++) {
        for (int column = 0; column <= ground.columns; column++) {
            if (!can_rise(ground, column, row)) continue;
            const double x = column * kTile, y = row * kTile;
            const size_t node = static_cast<size_t>(row * (kTile / GroundUse::kStep) * use.across() + column * (kTile / GroundUse::kStep));
            // Beside a wall nobody walks.
            const float loose = 1 - use.walked()[node] * soft_step(3, 22, use.near()[node]), bend = static_cast<float>(bends.at(x / kBroad, y / kBroad)), much = static_cast<float>(heaps.at(x / 30, y / 30));
            // The border along the walls stays free: whoever has laid it sweeps it.
            bool is_swept = false;
            for (int i = 0; i < 4; i++) is_swept = is_swept || ground.sort(column * kTile - (i % 2 ? 1 : -1), row * kTile - (i / 2 ? 1 : -1)) == GroundStyle::kKerb;
            const float wave = 0.5f + 0.5f * std::sin(static_cast<float>((x * 0.35 + y * 0.94) / kLong * 6.2832) + 5 * bend);
            const float left = (is_swept ? 0.3f : 1.0f) * left_at(column, ground.columns) * left_at(row, ground.rows);
            form.heights[static_cast<size_t>(row * (ground.columns + 1) + column)] =
                left * (kWave * wave * (0.35f + 0.65f * loose) + kHeap * soft_step(0.20f, 0.92f, use.shut()[node]) * (0.45f + 0.9f * much) * loose);
        }
    }
    // In a wall the slope before it goes on, so that it does not seem to turn round there.
    const GroundForm seen = form;
    for (int row = 0; row <= ground.rows; row++) {
        for (int column = 0; column <= ground.columns; column++) {
            if (!is_shut(ground, column, row)) continue;
            float& high = form.heights[static_cast<size_t>(row * (ground.columns + 1) + column)];
            for (int i = 0; i < 9; i++) high = std::max(high, seen.height(column - 1 + i % 3, row - 1 + i / 3));
        }
    }
    return form;
}

}  // namespace beyond
