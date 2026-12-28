// Threads of water that run from puddle to puddle (view/rills.h).
#include <algorithm>
#include <cmath>

#include "system_checks.h"
#include "view/rills.h"

using namespace beyond;

namespace {

constexpr int kWide = 60, kHigh = 50;

// Bare ground that is dry everywhere, but for round puddles. All numbers count places.
struct Ground {
    std::vector<float> water = std::vector<float>(static_cast<size_t>(kWide * kHigh), 0.45f);

    void fill(double x, double y, double wide, float much) {
        for (int at = 0; at < kWide * kHigh; at++) {
            if (std::hypot(at % kWide - x, at / kWide - y) <= wide) water[static_cast<size_t>(at)] = much;
        }
    }
    float at(const RillPlace& place) const {
        const int column = static_cast<int>(std::floor(place.x / kRillStep)), row = static_cast<int>(std::floor(place.y / kRillStep));
        return water[static_cast<size_t>(row * kWide + column)];
    }
    std::vector<Rill> rills() const { return find_rills(water, kWide, kHigh); }
};

double length_of(const Rill& rill) {
    double length = 0;
    for (size_t i = 0; i + 1 < rill.size(); i++) length += std::hypot(rill[i + 1].x - rill[i].x, rill[i + 1].y - rill[i].y);
    return length;
}

}  // namespace

int main() {
    constexpr float kPuddle = 0.65f;
    Ground dry;
    check(dry.rills().empty(), "without puddles there are none");
    dry.fill(20, 12, 4, kPuddle);
    check(dry.rills().empty(), "nor beside a single one");

    Ground two = dry;
    two.fill(26, 28, 4, kPuddle);
    const std::vector<Rill> one = two.rills();
    check(one.size() == 1, "one runs between two puddles");
    if (!one.empty()) {
        const Rill& rill = one[0];
        check(two.at(rill.front()) == kPuddle && two.at(rill.back()) == kPuddle, "both of its ends lie in water");
        check(rill.front().y < rill.back().y, "it runs to the south");
        check(length_of(rill) > 14 && length_of(rill) < 34, "without a detour on even ground");
        bool close = true;
        for (size_t i = 0; i + 1 < rill.size(); i++) close = close && std::hypot(rill[i + 1].x - rill[i].x, rill[i + 1].y - rill[i].y) < 4;
        check(close, "in small steps");
    }

    // The straight way runs along a row there.
    Ground beside = dry;
    beside.fill(36, 12, 4, kPuddle);
    const std::vector<Rill> across = beside.rills();
    double aside = 0;
    for (const Rill& rill : across) {
        for (const RillPlace& place : rill) aside = std::max(aside, std::fabs(place.y - rill.front().y));
    }
    check(across.size() == 1 && aside > 0.5 && aside < 2.5, "it winds");

    // A valley beside the straight way
    Ground valley = two;
    for (int row = 12; row <= 28; row++) valley.fill(34 - std::fabs(row - 20) * 1.1, row, 1.5, 0.56f);
    valley.fill(26, 28, 4, kPuddle);
    valley.fill(20, 12, 4, kPuddle);
    valley.fill(23, 20, 2.5, 0.10f);
    const std::vector<Rill> low = valley.rills();
    const bool turns = !low.empty() && std::any_of(low[0].begin(), low[0].end(), [](const RillPlace& place) { return place.x > 28 * kRillStep; });
    check(low.size() == 1 && turns, "it takes the lowest way");

    Ground three = two;
    three.fill(34, 14, 4, kPuddle);
    check(three.rills().size() == 2, "two are enough for three puddles");

    Ground meadow = two;
    for (int at = 0; at < kWide * kHigh; at++) {
        if (at / kWide >= 19 && at / kWide <= 21) meadow.water[static_cast<size_t>(at)] = -1;
    }
    check(meadow.rills().empty(), "none runs through grass");

    Ground speck = dry;
    speck.fill(26, 24, 1, kPuddle);
    check(speck.rills().empty(), "a wet spot is no puddle");

    Ground far;
    far.fill(6, 6, 4, kPuddle);
    far.fill(52, 42, 4, kPuddle);
    check(far.rills().empty(), "nor does any run through the whole room");
    return result();
}
