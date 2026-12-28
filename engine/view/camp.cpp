#include "view/camp.h"

#include <cmath>
#include <utility>
#include <vector>

#include "view/arcade_joinery.h"
#include "view/food.h"
#include "view/models.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using namespace food;
using Paint = Modeller::Paint;
using Box = PaintBox;

constexpr double kRows = 16;                       // of the wood's picture
constexpr double kLine = Camp::kY - kRows, kBar = 18.6;  // It hangs a little behind the middle, and so high is the stick.

Paint bark(double light) { return painted(Box::kHoney, Matter::kWood, light); }

constexpr double kAway = 8.7, kFork = kBar - 1.5;  // of the two forks from his kettle, and how high they divide
constexpr double kCut = 0.06;                      // They are cut across and lean, so one side of their ends is that much lower.

void add_forks(Modeller& to) {
    for (const double side : {-1.0, 1.0}) {
        const double x = Camp::kX + side * kAway;
        if (to.is_fine()) add_stick(to, {{{x + side * 0.8, kLine, kCut}, 0.66}, {{x + side * 0.1, kLine + 0.15, 8}, 0.60}, {{x, kLine, kFork}, 0.50}}, bark(0.74), Ends::kNone);
        else add_stick(to, {{{x + side * 0.6, kLine, kCut}, 0.66}, {{x, kLine, kFork}, 0.50}}, bark(0.74), Ends::kNone);
        for (const double way : {-1.0, 1.0}) add_stick(to, {{{x, kLine + way * 0.24, kFork}, 0.40}, {{x + side * 0.3, kLine + way * 1.5, kBar + 1.7}, 0.30}}, bark(0.86), Ends::kLast);
    }
}

// The stick that lies in them, and the hook on it
void add_bar(Modeller& to, double lip, const Paint& steel) {
    const Modeller::Knot left{{Camp::kX - kAway - 1.7, kLine, kBar + 0.1}, 0.50}, middle{{Camp::kX, kLine, kBar - 0.2}, 0.54}, right{{Camp::kX + kAway + 1.9, kLine, kBar + 0.2}, 0.46};
    if (to.is_fine()) add_stick(to, {left, middle, right}, bark(0.92));
    else add_stick(to, {left, right}, bark(0.92));
    constexpr double kX = Camp::kX;
    if (to.is_fine()) add_stick(to, {{{kX, kLine + 0.1, lip + 3.6}, 0.32}, {{kX + 0.4, kLine - 0.6, lip + 4.4}, 0.32}, {{kX + 0.1, kLine - 0.85, kBar - 0.2}, 0.30}, {{kX, kLine - 0.3, kBar + 0.62}, 0.30}}, steel);
}

// Black from many fires, with a rim that is still pale. What is nearer to the eye of the game comes later: the soup, the rim around it, and what holds the kettle.
void add_kettle(Modeller& to) {
    constexpr double kX = Camp::kX, kLip = Camp::kHigh + 0.7, kFoot = kLip - 4, kFlat = 0.95;
    const Paint black = painted(Box::kDarkIron, Matter::kIron, 0.78), rubbed = painted(Box::kSteel, Matter::kSteel, 0.92);
    const int sides = to.is_fine() ? 16 : 10;
    // One of its walls from an upper ring to a lower one, as seen from outside or from the middle
    const auto wall = [&](const Modeller::Ring& upper, const Modeller::Ring& lower, const Paint& paint, bool inside = false) {
        to.shell(sides, 1, paint, [&](double across, double below) {
            const Modeller::Ring& ring = below > 0.5 ? lower : upper;
            const double angle = (inside ? 6.28318530718 : -6.28318530718) * across;
            return Vector{kX + std::cos(angle) * ring.radius, kLine + std::sin(angle) * ring.radius * kFlat, ring.z};
        });
    };
    if (to.is_fine()) wall({3.75, kFoot + 1.3}, {2.7, kFoot}, black), wall({3.6, kLip - 0.5}, {3.75, kFoot + 1.3}, black);
    else wall({3.6, kLip - 0.5}, {2.9, kFoot}, black);
    wall({3.15, kLip}, {3, kLip - 1}, painted(Box::kCoal, Matter::kIron, 0.7), true);
    const Vessel soup{{kX, kLine, Camp::kHigh}, 3.04, kFlat};
    add_sauce(to, soup, tone::kTomato, 0.95);
    if (to.is_fine()) add_morsels(to, soup, {{Kind::kPotato, -0.38, -0.44, 30, 0.66}, {Kind::kLeaf, 0.22, -0.56, 60, 0.7}, {Kind::kCarrot, 0.50, -0.04, 80, 0.72}, {Kind::kLeaf, -0.60, 0.20, 20, 0.6}, {Kind::kMushroom, 0.12, 0.46, 200, 0.72}});
    else add_morsels(to, soup, {{Kind::kLeaf, 0.10, -0.50, 60, 0.8}, {Kind::kCarrot, 0.44, 0.02, 80, 0.8}, {Kind::kPotato, 0.06, 0.48, 30, 0.8}});
    if (to.is_fine()) wall({3.92, kLip + 0.1}, {3.6, kLip - 0.5}, rubbed);
    wall({3.15, kLip}, to.is_fine() ? Modeller::Ring{3.92, kLip + 0.1} : Modeller::Ring{3.6, kLip - 0.5}, rubbed);
    // Of his spoon one sees what stands out of the soup.
    add_stick(to, {{soup.at(-0.24, -0.04, 0.04), 0.30}, {soup.at(-1.02, -0.62, 4.4), 0.38}}, painted(Box::kHoney, Matter::kWood, 1.18), Ends::kLast);
    // Its bail ends on both sides of the rim, and a hook holds it.
    const auto bail = [&](double aside, double over) { return Modeller::Knot{{kX + aside, kLine, kLip + over}, 0.30}; };
    if (to.is_fine()) add_stick(to, {bail(-3.7, 0), bail(-3.2, 1.9), bail(-1.7, 3.2), bail(0, 3.7), bail(1.7, 3.2), bail(3.2, 1.9), bail(3.7, 0)}, rubbed, Ends::kNone);
    else add_stick(to, {bail(-3.5, 0), bail(-2.4, 2.8), bail(0, 3.7), bail(2.4, 2.8), bail(3.5, 0)}, rubbed, Ends::kNone);
    add_bar(to, kLip, rubbed);
}

}  // namespace

void add_camp(Modeller& to) {
    add_forks(to);
    add_kettle(to);
}

void add_camp(const SolidPlace& place, bool fine, ShapeFaces& to) {
    ShapeFaces own, rough;
    const auto build = [&](bool is_fine, std::vector<Corner>& corners) {
        Modeller maker(space_on_floor(place.x, place.y, place.z, place.u, place.v), is_fine, corners);
        add_camp(maker);
    };
    build(fine, own.seen);
    build(false, rough.seen);
    finish_joinery(rough, own);
    const auto add = [](std::vector<Corner>& kept, const std::vector<Corner>& more) { kept.insert(kept.end(), more.begin(), more.end()); };
    add(to.seen, own.seen), add(to.behind, own.behind), add(to.mirrored, own.mirrored);
}

}  // namespace beyond
