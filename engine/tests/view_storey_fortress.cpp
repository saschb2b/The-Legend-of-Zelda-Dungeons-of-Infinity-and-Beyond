// The upper storey of the fortress (view/storey_fortress.h): the castle's hall once more. So its windows and its great cloth are at the same places, and nothing of what
// is built around them stands before their glass, wherever a wall has them.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/openings.h"
#include "view/storey_castle.h"
#include "view/storey_fortress.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Mark = UpperStorey::Mark;

// Whether a face covers this place of the northern wall: so far along it, and so high over its crown
bool covers(const Corner* face, double at, double high, double crown) {
    bool above = false, below = false;
    constexpr int kAround[] = {0, 1, 3, 2};
    for (int i = 0; i < 4; i++) {
        const Corner &one = face[kAround[i]], &next = face[kAround[(i + 1) % 4]];
        const double x = static_cast<double>(one.x), z = static_cast<double>(one.z) - crown, to_x = static_cast<double>(next.x), to_z = static_cast<double>(next.z) - crown;
        const double side = (to_x - x) * (high - z) - (to_z - z) * (at - x);
        above = above || side > 0.01, below = below || side < -0.01;
    }
    return above != below;
}

// The first place of a window's glass that something of the storey covers
std::string before_glass(const UpperStorey& storey, const Opening& window, double middle) {
    const double half = static_cast<double>(window.shape.half), tall = static_cast<double>(window.shape.tall), over = -static_cast<double>(window.shape.below);
    for (const UpperStorey::Part& part : storey.parts) {
        if (storey.runs[part.run].side != WallFrame::kNorth) continue;
        for (int i = part.first; i < part.last; i++) {
            const Corner* const face = &storey.corners[static_cast<size_t>(i) * 4];
            const auto span = [&](float Corner::*of) {
                const auto [least, most] = std::minmax_element(face, face + 4, [&](const Corner& a, const Corner& b) { return a.*of < b.*of; });
                return std::pair<double, double>{static_cast<double>((*least).*of), static_cast<double>((*most).*of)};
            };
            const auto [west, east] = span(&Corner::x);
            const auto [low, high] = span(&Corner::z);
            if (east < middle - half || west > middle + half || high - storey.crown < over - tall || low - storey.crown > over + tall) continue;
            for (double z = over - tall + 0.5; z < over + tall; z++) {
                for (double x = -half + 0.5; x < half; x++) {
                    if (window.outside_of(static_cast<float>(x), static_cast<float>(over - z)) < -0.8f && covers(face, middle + x, z, storey.crown)) {
                        return " " + std::to_string(x) + " beside its middle and " + std::to_string(z) + " over the crown";
                    }
                }
            }
        }
    }
    return {};
}

}  // namespace

int main() {
    const Hall &hall = *Hall::of(12, false, false), &castle = *Hall::of(1, false, false);
    const Opening* const window = opening_of(hall.windows);
    check(window && window->haunted && hall.raise != castle.raise, "the fortress has a storey of its own, and narrow windows behind which somebody stands");
    if (!window) return result();
    const BuiltHall built(make_hall(0, false));
    std::string covered;
    for (int moved = -16; moved <= 16 && covered.empty(); moved++) {
        const double west = 77 + moved, east = 179 + moved;
        const StoreySite site(*built.relief.walls, {{WallFrame::kNorth, west, 34, Mark::kWindow}, {WallFrame::kNorth, east, 34, Mark::kWindow}}, 0);
        const UpperStorey storey = build_upper_storey(site, hall);
        for (const double middle : {west, east}) {
            if (covered.empty()) covered = before_glass(storey, *window, middle);
            if (!covered.empty()) covered = "the window at " + std::to_string(middle) + covered;
        }
    }
    check(covered.empty(), "nothing stands before the glass of a window. " + covered);
    return result();
}
