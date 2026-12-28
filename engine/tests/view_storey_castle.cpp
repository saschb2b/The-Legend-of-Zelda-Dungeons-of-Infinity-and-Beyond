// The upper storey of the castle (view/storey_castle.h): one great cloth hangs between two windows, and narrow ones in every second bay, alike on both sides of the
// middle.
#include <algorithm>
#include <cmath>
#include <vector>

#include "system_checks.h"
#include "view/hall.h"
#include "view/storey_castle.h"
#include "view_test_storeys.h"

using namespace beyond;

namespace {

using Mark = UpperStorey::Mark;

std::vector<CastleBay> northern(const StoreySite& site) {
    for (const UpperStorey::Run& run : site.runs) {
        if (run.side == WallFrame::kNorth) return lay_castle_bays(site, run);
    }
    return {};
}

}  // namespace

int main() {
    const BuiltHall built(make_hall(0, false));
    const StoreySite windows(*built.relief.walls, {{WallFrame::kNorth, 77, 34, Mark::kWindow}, {WallFrame::kNorth, 179, 34, Mark::kWindow}}, 0), plain(*built.relief.walls, {}, 0);
    const std::vector<CastleBay> bays = northern(windows);
    const auto great = std::find_if(bays.begin(), bays.end(), [](const CastleBay& bay) { return bay.great; });
    check(great != bays.end() && std::fabs(great->middle - 128) < 0.01 && std::fabs(great->to - great->from - 64) < 0.01, "a great cloth has the whole wall between two windows");
    check(std::count_if(bays.begin(), bays.end(), [](const CastleBay& bay) { return bay.has_window(); }) == 2, "both windows are there");
    check(std::none_of(bays.begin(), bays.end(), [](const CastleBay& bay) { return bay.cloth && (bay.great || bay.has_window()); }), "no other cloth hangs before a window or before that one");
    const double north = windows.runs.front().at;
    const StoreySite gate(*built.relief.walls, {{WallFrame::kNorth, 77, north, Mark::kWindow}, {WallFrame::kNorth, 179, north, Mark::kWindow},
                                             {WallFrame::kNorth, 128, north, Mark::kOpening, 0, 48}}, 0);
    const auto over = northern(gate);
    check(std::any_of(over.begin(), over.end(), [](const CastleBay& bay) { return bay.great && bay.above_gate >= 21; }),
          "the wide cloth in either castle clears the gate between the windows");
    const std::vector<CastleBay> even = northern(plain);
    int hangs = 0;
    for (size_t i = 0; i < even.size(); i++) {
        hangs += even[i].cloth;
        check(even[i].cloth == even[even.size() - 1 - i].cloth, "both halves of the wall are alike");
        if (i && even.size() > 2) check(!(even[i].cloth && even[i - 1].cloth) || i == even.size() / 2, "none hangs beside another, but in the middle");
    }
    check(hangs > 0, "some cloth hangs there");
    // Its windows are openings, and something else fills them (tall_windows.h). Around them it is closed.
    const UpperStorey storey = build_upper_storey(windows, *Hall::of(1, false, false));
    check(storey.quads > 1000 && storey.moving == storey.quads, "nothing goes by in the castle");
    return result();
}
