#include "view/logs.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "view/chance.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/props.h"
#include "view/solids.h"

namespace beyond {

void add_bridge_log(Modeller& to, double length, bool across, int seed) {
    using Box = PaintBox;
    const auto own = [&](int which) { return chance(seed, which, 264); };
    const double radius = 3.1 + 0.4 * own(0), middle = kTile / 2 + 0.4 * (own(1) - 0.5), axis = kLogHigh - radius;
    const double from = 1 + 1.6 * own(2), till = length - 0.8 - 1.8 * own(3), lean = 1.1 * (own(4) - 0.5);
    // A place on it: how far along, and how far around from its back. It is a little bent, and no log is quite round.
    const auto on = [&](double along, double angle, double over) {
        const double part = along / length, far = radius * (1 + 0.035 * std::sin(along * 0.55 + seed) + 0.03 * std::sin(angle * 3 + seed)) + over;
        const double aside = middle + lean * (part - 0.5) + 0.5 * std::sin(part * 3 + seed) * (own(5) - 0.5) + std::sin(angle) * far, z = axis + std::cos(angle) * far;
        return across ? Vector{along, aside, z} : Vector{aside, along, z};
    };
    const auto wrap = [&](double begin, double end, double half, double over, int steps, const Modeller::Paint& paint) {
        const int rows = to.is_fine() ? 5 : 2;
        const auto place = [&](double part, double way) { return on(begin + (end - begin) * part, (way - 0.5) * 2 * half * (1 + 0.18 * std::sin(part * 9 + seed)), over); };
        if (across) to.surface(rows, steps, paint, [&](double right, double below) { return place(right, below); });
        else to.surface(steps, rows, paint, [&](double right, double below) { return place(below, right); });
    };
    const uint8_t grain = across ? 0 : kGrownUp;
    const auto wood = [&](PaintBox::Colour colour, double light) { return painted(colour, Matter::kWood, light, 0.55, grain); };
    const PaintBox::Colour bark = own(6) < 0.3 ? Box::kUmber : own(6) < 0.75 ? Box::kBark : Box::kDark;
    wrap(from, till, 1.62, 0, to.is_fine() ? 8 : 4, wood(bark, 0.92 + 0.16 * own(7)));
    if (to.is_fine()) wrap(from + 0.8, till - 0.8, 0.40, 0.07, 2, wood(own(8) < 0.5 ? Box::kBrown : Box::kDark, 1.0));
    if (!across) {
        // It has been cut long ago.
        Modeller front = to.upright({on(till, 0, 0).x, till, axis});
        const double size = radius * 0.97;
        front.plate(oval({0, 0}, size, size, to.is_fine() ? 14 : 8), {0, 0}, -0.4, 0.3, 0.3, painted(Box::kTan, Matter::kWood, 0.74, 0.8));
        if (to.is_fine()) {
            front.plate(oval({0, 0}, size * 0.70, size * 0.70, 12), {0, 0}, 0, 0.36, 0.05, painted(Box::kBrown, Matter::kWood, 0.80, 0.9));
            front.plate(oval({0, 0}, size * 0.52, size * 0.52, 10), {0, 0}, 0, 0.42, 0.05, painted(Box::kTan, Matter::kWood, 0.74, 0.9));
        }
    }
    // Two turns of each rope, which goes on to the next log
    const Modeller::Paint rope = painted(Box::kStraw, Matter::kCloth, 0.86, 0.6);
    for (const double knot : {5.4, length - 6.4}) {
        for (const double turn : {0.0, 1.15}) {
            std::vector<Modeller::Knot> way;
            const int steps = to.is_fine() ? 8 : 4;
            const double low = 1.25;
            const auto beside = [&](double side) {
                const double aside = kTile / 2 + side * (kTile / 2 + 0.2), z = axis + 0.4;
                return across ? Vector{knot + turn, aside, z} : Vector{aside, knot + turn, z};
            };
            way.push_back({beside(-1), 0.5});
            for (int i = 0; i <= steps; i++) way.push_back({on(knot + turn, low * (2.0 * i / steps - 1), 0.30), 0.55});
            way.push_back({beside(1), 0.5});
            to.rod(way, rope);
            if (!to.is_fine()) break;
        }
    }
}

}  // namespace beyond
