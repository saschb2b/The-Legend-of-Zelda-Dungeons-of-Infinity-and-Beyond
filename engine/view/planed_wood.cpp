#include "view/planed_wood.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "view/chance.h"

namespace beyond {

namespace {

constexpr int kSide = PlanedWood::kSide, kYears = 46, kKnots = 7, kSplits = 13;
constexpr double kPi = 3.14159265358979323846;

double smooth(double from, double to, double value) {
    const double part = std::clamp((value - from) / (to - from), 0.0, 1.0);
    return part * part * (3 - 2 * part);
}
double nearest(double way) { return way - kSide * std::round(way / kSide); }

}  // namespace

// The lines bend around it and come together again behind it. It has rings of its own.
struct PlanedWood::Knot {
    double x, y, high, wide;

    explicit Knot(int number) {
        const auto own = [&](int which) { return chance(number, which, 429); };
        x = kSide * own(1), y = kSide * ((number + 0.15 + 0.7 * own(2)) / kKnots), high = 2.6 + 3.2 * own(3), wide = high * (1.5 + 0.9 * own(4));
    }
    // The place that would be there without it
    double without(double from_x, double from_y) const {
        const double right = nearest(from_x - x), down = nearest(from_y - y), along = right / (wide * 2.4);
        const double pushed = high * std::exp(-along * along), beyond = std::max(std::fabs(down) - pushed, 0.0);
        return (down < 0 ? 1 : -1) * pushed * std::exp(-beyond / (high * 1.9));
    }
    double far(double from_x, double from_y) const { return std::hypot(nearest(from_x - x) / wide, nearest(from_y - y) / high); }  // 1: its edge
};

PlanedWood::PlanedWood() : tone_(static_cast<size_t>(kSide * kSide)) {
    std::vector<Knot> knots;
    for (int i = 0; i < kKnots; i++) knots.emplace_back(i);
    const NoiseField broad(3, 5, 421), bends(7, 12, 422), bands(2, 9, 423), fades(5, 30, 424), fibres(9, 128, 425), threads(21, 85, 426), pores(16, 96, 427);
    for (int y = 0; y < kSide; y++) {
        for (int x = 0; x < kSide; x++) {
            const auto noise = [&](const NoiseField& field, int across, int down) { return field.at(x * across / 256.0, y * down / 256.0) - 0.5; };
            double place = y;
            for (const Knot& knot : knots) place += knot.without(x + 0.5, y + 0.5);
            const double years = place * kYears / kSide + 3.4 * noise(broad, 3, 5) + 1.3 * noise(bends, 7, 12), number = std::floor(years), part = years - number;
            const double strong = (0.25 + 0.75 * chance(static_cast<int>(number + kYears * 4) % kYears, 0, 428)) * (0.75 + 0.9 * noise(fades, 5, 30));
            double tone = -0.28 * strong * smooth(0.30, 0.86, part) * (1 - smooth(0.90, 1.0, part));
            tone += 0.13 * noise(bands, 2, 9) + 0.10 * noise(fibres, 9, 128) + 0.07 * noise(threads, 21, 85) - 0.10 * smooth(0.24, 0.40, noise(pores, 16, 96));
            for (const Knot& knot : knots) {
                const double far = knot.far(x + 0.5, y + 0.5);
                if (far < 1.15) tone += (-0.13 - 0.20 * (0.5 + 0.5 * std::cos(far * 9.0)) * (1 - 0.5 * far) - tone) * (1 - smooth(0.90, 1.15, far));
            }
            tone_[static_cast<size_t>(y * kSide + x)] = tone;
        }
    }
    for (int i = 0; i < kSplits; i++) add_split(i);
    const double middle = std::accumulate(tone_.begin(), tone_.end(), 0.0) / static_cast<double>(tone_.size());
    for (double& tone : tone_) tone -= middle;
}

// Where it has dried too fast: dark, and light along its lower edge
void PlanedWood::add_split(int number) {
    const auto own = [&](int which) { return chance(number, which, 430); };
    const double from_x = kSide * own(1), from_y = kSide * own(2), length = 24 + 46 * own(3), deep = 0.20 + 0.16 * own(4), bent = 2.4 * (own(5) - 0.5), turned = 2 * kPi * own(6);
    for (int step = 0; step < static_cast<int>(length); step++) {
        const double part = step / length, thick = 1.15 * std::sqrt(std::sin(kPi * part)), y = from_y + bent * std::sin(turned + part * 5);
        for (int down = -2; down <= 2; down++) {
            const int row = static_cast<int>(std::floor(y)) + down;
            const double off = row + 0.5 - y, much = std::clamp(thick - std::fabs(off), 0.0, 1.0), lit = std::clamp(1 - std::fabs(off - thick - 0.6), 0.0, 1.0);
            tone_[static_cast<size_t>((row + kSide) % kSide * kSide + (static_cast<int>(from_x) + step) % kSide)] += -deep * much + 0.07 * lit * std::sin(kPi * part);
        }
    }
}

}  // namespace beyond
