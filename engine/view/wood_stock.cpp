#include "view/wood_stock.h"

#include <algorithm>
#include <cmath>

#include "view/wood.h"

namespace beyond {

namespace {

// The places whose heights are kept
constexpr int kAside = 32, kBack = 22, kWide = 2 * kAside + 1, kHigh = 2 * kBack + 1;

}  // namespace

WoodStock& WoodStock::all() {
    static WoodStock stock;
    return stock;
}

bool WoodStock::grow(int variant, const PlantSight& sight, bool is_rough) {
    Kept& one = kept(variant, sight, is_rough);
    if (!one.corners.empty()) return false;
    if (!one.maker) one.maker = std::make_unique<WoodMaker>(large_tree(), variant, sight, is_rough);
    if (one.maker->step()) return true;
    one.corners = one.maker->take();
    one.plain = one.maker->take_plain();
    one.maker.reset();
    return false;
}

const std::vector<Corner>& WoodStock::wood(int variant, const PlantSight& sight, bool is_rough) {
    while (grow(variant, sight, is_rough)) {}
    return kept(variant, sight, is_rough).corners;
}

const std::vector<Corner>& WoodStock::plain(int variant, const PlantSight& sight) {
    wood(variant, sight);
    return kept(variant, sight).plain;
}

// The uppermost of all quads over each place. What the camera does not see of the trunk is not there, but that is as high as all of it.
std::vector<float> WoodStock::measured(const std::vector<Corner>& wood, double trunk) {
    std::vector<float> heights(static_cast<size_t>(kWide * kHigh), 0.0f);
    const double middle = large_tree().middle, stands = large_tree().stands;
    float top = 0;
    const auto put = [&](const Corner& a, const Corner& b, const Corner& c) {
        const auto x = [&](const Corner& at) { return static_cast<double>(at.x) - middle + kAside; };
        const auto y = [&](const Corner& at) { return static_cast<double>(at.y) + stands + kBack; };
        const double all = (x(b) - x(a)) * (y(c) - y(a)) - (x(c) - x(a)) * (y(b) - y(a));
        if (std::fabs(all) < 1e-6) return;
        const int left = static_cast<int>(std::ceil(std::min({x(a), x(b), x(c)}))), right = static_cast<int>(std::floor(std::max({x(a), x(b), x(c)})));
        const int first = static_cast<int>(std::ceil(std::min({y(a), y(b), y(c)}))), last = static_cast<int>(std::floor(std::max({y(a), y(b), y(c)})));
        for (int row = std::max(first, 0); row <= std::min(last, kHigh - 1); row++) {
            for (int column = std::max(left, 0); column <= std::min(right, kWide - 1); column++) {
                const double of_b = ((column - x(a)) * (y(c) - y(a)) - (x(c) - x(a)) * (row - y(a))) / all, of_c = ((x(b) - x(a)) * (row - y(a)) - (column - x(a)) * (y(b) - y(a))) / all;
                if (of_b < 0 || of_c < 0 || of_b + of_c > 1) continue;
                float& high = heights[static_cast<size_t>(row * kWide + column)];
                high = std::max(high, static_cast<float>(static_cast<double>(a.z) * (1 - of_b - of_c) + static_cast<double>(b.z) * of_b + static_cast<double>(c.z) * of_c));
            }
        }
    };
    for (size_t i = 0; i + 3 < wood.size(); i += 4) {
        if (!is_wood(wood[i]) || kind_of_wood(wood[i]) != WoodKind::kBark) continue;
        for (size_t k = 0; k < 4; k++) top = std::max(top, wood[i + k].z);
        put(wood[i], wood[i + 1], wood[i + 2]);
        put(wood[i], wood[i + 2], wood[i + 3]);
    }
    for (int row = 0; row < kHigh; row++) {
        for (int column = 0; column < kWide; column++) {
            if (std::hypot(column - kAside, row - kBack) < trunk) heights[static_cast<size_t>(row * kWide + column)] = top;
        }
    }
    return heights;
}

double WoodStock::over(int variant, double x, double y) {
    Kept& one = kept(variant, {});
    if (one.heights.empty()) one.heights = measured(wood(variant, {}), kTreePlans[variant % kTreeVariants].thick);
    const double across = x + kAside, down = y + kBack;
    if (across < 0 || down < 0 || across >= kWide - 1 || down >= kHigh - 1) return 0;
    const size_t column = static_cast<size_t>(across), row = static_cast<size_t>(down), at = row * kWide + column;
    const double right = across - static_cast<double>(column), below = down - static_cast<double>(row);
    const auto high = [&](size_t place) { return static_cast<double>(one.heights[place]); };
    return (high(at) * (1 - right) + high(at + 1) * right) * (1 - below) + (high(at + kWide) * (1 - right) + high(at + kWide + 1) * right) * below;
}

double wood_over(int variant, bool turned, double x, double y) { return WoodStock::all().over(variant, turned ? -x : x, y); }

}  // namespace beyond
