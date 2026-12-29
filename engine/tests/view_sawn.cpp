// Wood that somebody has sawn: the logs of a bridge and the stool of the village that is a piece of a trunk. One knows both of them by their form, also in the lightest
// quality. A log is bare, sawn off at both ends and trodden down in its middle, and a trunk has a pale cut inside of its dark bark.
//
//   test_view_sawn
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "tests/model_pack.h"
#include "view/furniture.h"
#include "view/logs.h"
#include "view/matter.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view_bodies.h"

using namespace beyond;

namespace {

int matter_of(const Corner& corner) { return static_cast<int>(corner.colour >> 24 & 31); }
double light_of(const Corner& corner) { return static_cast<double>(corner.colour >> 16 & 255) / 255; }
bool has_colour(const Corner& corner, PaintBox::Colour colour) {
    const float from = static_cast<float>(Props::kOnCanvas) + static_cast<float>(colour * PaintBox::kField);
    return corner.u >= from && corner.u < from + PaintBox::kField;
}
struct Range {
    double least = 1e9, most = -1e9;
    void add(double value) { least = std::min(least, value), most = std::max(most, value); }
};

// Its two ends are pale, and ropes tie it to its neighbours over a gap as wide as itself. Between the ropes feet have worn its back, but not its front.
void test_logs() {
    constexpr double kLong = 4 * kTile, kInside = 10.6, kMiddle = 12.5;  // from its end to behind a rope, and to where it has been worn
    bool pale = true, tied = true, apart = true, worn = true, straight = true;
    size_t most = 0;
    for (const bool across : {true, false}) {
        for (int seed = 0; seed < 40; seed++) {
            for (const bool fine : {true, false}) {
                const Corners all = build(fine, [&](Modeller& to) { add_bridge_log(to, kLong, across, seed); });
                Range ends, wood, rope, beside, back, front_beside, front;
                for (const Corner& corner : all) {
                    const double along = static_cast<double>(across ? corner.x : corner.y), aside = static_cast<double>(across ? corner.y : corner.x), z = static_cast<double>(corner.z);
                    if (matter_of(corner) == Matter::kCloth) {
                        rope.add(aside);
                        continue;
                    }
                    wood.add(aside);
                    if (has_colour(corner, PaintBox::kTan)) ends.add(along);
                    const double from_end = std::min(along, kLong - along);
                    if (from_end > 10 && from_end < kInside) beside.add(z), front_beside.add(aside);
                    if (from_end > kMiddle) back.add(z), front.add(aside);
                }
                pale = pale && (across || ends.most > kLong - 3.5);  // From above one sees only the end that looks to the south.
                tied = tied && rope.least <= 0 && rope.most >= kTile;
                apart = apart && wood.most - wood.least < 0.76 * kTile;
                worn = worn && beside.most - back.most > 0.5 && beside.most - back.most < 1.6 && beside.most < kLogHigh + 0.7;
                straight = straight && std::fabs(front.most - front_beside.most) < 0.5;
                if (!fine) most = std::max(most, all.size() / 4);
            }
        }
    }
    check(pale, "every log of a bridge is pale where it was sawn off");
    check(tied && apart, "ropes tie it to the next one, and between them one sees the dark");
    check(worn, "feet have worn its back between the ropes");
    check(straight, "but its front is as straight as before");
    check(most <= 44, "in the lighter qualities it has " + std::to_string(most) + " faces at most");
}

// A stool that was a trunk: its bark goes from the floor to the cut, and is dark in its furrows. The cut is level, with a pale edge and rings by turns.
void test_stool() {
    constexpr double kHigh = 8.3;
    size_t most = 0;
    for (const bool fine : {true, false}) {
        const std::string way = fine ? "" : ", also in the lighter qualities";
        bool level = true, barked = true, furrowed = true, ringed = true;
        for (int seed = 0; seed < 20; seed++) {
            const Corners all = build(fine, [&](Modeller& to) { add_trunk_stool(to, seed); });
            Range cut, bark, upper, rings, wide;
            for (const Corner& corner : all) {
                const double z = static_cast<double>(corner.z);
                wide.add(static_cast<double>(corner.x));
                if (has_colour(corner, PaintBox::kPine)) cut.add(z);
                if (has_colour(corner, PaintBox::kHoney)) rings.add(light_of(corner));
                if (!has_colour(corner, PaintBox::kDark)) continue;
                bark.add(z);
                if (z > 7 && z < 7.8) upper.add(light_of(corner));
            }
            level = level && cut.most < kHigh + 0.01 && cut.least > kHigh - 0.4;
            barked = barked && bark.least < 0.01 && bark.most > kHigh - 0.01 && wide.most - wide.least > 12.5 && wide.most - wide.least < 16;
            furrowed = furrowed && upper.least < 0.6 * upper.most;
            ringed = ringed && rings.least < 0.6 * rings.most;
            if (!fine) most = std::max(most, all.size() / 4);
        }
        check(level && ringed, "the stool of a trunk has a level cut with rings in it" + way);
        check(barked && furrowed, "and its bark is still on, with dark furrows" + way);
    }
    check(most <= 90, "in the lighter qualities it has " + std::to_string(most) + " faces at most");
}

}  // namespace

int main() {
    open_models();
    test_logs();
    test_stool();
    return result();
}
