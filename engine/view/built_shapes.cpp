#include "view/built_shapes.h"

#include <vector>

namespace beyond {

namespace {

using Window = ShapeMaker::Window;
constexpr ShapeMaker::Edge kSoft = ShapeMaker::kSoft, kSharp = ShapeMaker::kSharp, kRounded = ShapeMaker::kRounded;

}  // namespace

void add_tent(ShapeMaker& make) {
    constexpr double kX = 16, kHigh = 22.5, kWide = 15.4, kBack = -20, kFront = -1.2, kCord = 0.65;
    constexpr Matter::Kind kCloth = Matter::kCloth;
    const ShapeMaker::Pin far = {{kX, kBack + 1.5, kHigh}, {15.9, 0.8}, 1}, near = {{kX, kFront - 0.8, kHigh}, {15.9, 17.8}, 1};
    // It is dark in there.
    const ShapeMaker::Pin inside = {{kX, -3.2, 20.5}, {15.9, 23}, 0.35};
    make.spread({inside, inside, {{kX - 7, -3.2, 0}, {13.5, 29}, 0.25}, {{kX + 7, -3.2, 0}, {18.5, 29}, 0.25}}, 0, kCloth);
    make.spread({far, far, {{kX + kWide, kBack, 0}, {18.5, 14}, 0.6}, {{kX - kWide, kBack, 0}, {13.5, 14}, 0.6}}, 0, kCloth);
    for (const double side : {-1.0, 1.0}) {
        const auto pin = [&](double aside, double y, double z, double column, double row, double light) {
            return ShapeMaker::Pin{{kX + side * aside, y, z}, {15.9 + side * column, row}, light};
        };
        const ShapeMaker::Pin foot = pin(kWide, kBack, 0, 13.2, 16.6, 0.86), corner = pin(kWide, kFront, 0, 13.2, 29.4, 0.86);
        const ShapeMaker::Pin inner = pin(0.5, kFront - 0.4, kHigh - 3.2, 0.6, 20.6, 1), hem = pin(4.6, kFront + 1.2, 0, 5.2, 29.4, 0.9);
        // Its hem is bound with a cord of the cloth's darker brown, which goes from the top around the back to the front. The red line at the edge of the
        // picture is no place for that: whether it is still there depends on the light in which the tent was seen first (thing_skins.h).
        const ShapeMaker::Vector way[] = {{kX - side * 0.5, far.at.y, kHigh + 0.4}, {kX + side * kWide, kBack, kCord}, {kX + side * kWide, kFront, kCord},
                                          {kX + side * kWide, kFront + 0.6, kCord}};
        for (int i = 0; i < 3; i++) make.add_spike({way[i], way[i + 1], kCord, {3.5, 16.5}, {3.5, 18.5}, i < 2 ? kCord : 0}, kCloth, 1);
        if (side < 0) {
            make.spread({foot, far, corner, near}, 1.1, kCloth);
            make.spread({near, inner, corner, hem}, -0.5, kCloth);
        } else {
            make.spread({far, foot, near, corner}, 1.1, kCloth);
            make.spread({inner, near, hem, corner}, -0.5, kCloth);
        }
    }
    make.add_foot(kX, (kBack + kFront) / 2, kWide + 1.5, 11, false);
}

// The cloth lies between cushions.
void add_pool_table(ShapeMaker& make) {
    constexpr double kX = 14, kY = -20.2, kWide = 13.4, kDeep = 18.4, kHigh = 11;
    constexpr Matter::Kind kWood = Matter::kVarnish, kCloth = Matter::kCloth;
    const auto within = [](double much, double bottom) { return Window{1 + much, 0.2 + much, 27 - much, bottom - much}; };
    for (const double y : {kY - kDeep + 3, kY + kDeep - 2.6}) {
        for (const double x : {kX - kWide + 2.4, kX + kWide - 2.4}) {
            const double first = x < kX ? 2.1 : 24.1;
            const Window leg = {first, 38.2, first + 1.8, 42};
            const ShapeMaker::Ring rings[] = {{1.5, 1.5, 0.6, 0, 0.6, kWood, kSoft, leg}, {1.7, 1.7, 0.6, 6, 0.7, kWood, kSoft, leg}};
            make.turn(rings, x, y);
        }
    }
    const ShapeMaker::Ring rings[] = {
        {kWide - 0.5, kDeep - 0.5, 1.6, 4.6, 0.55, kWood, kSoft, within(0, 40.6)},
        {kWide, kDeep, 2, 6, 0.70, kWood, kSoft, within(0, 40)},
        {kWide, kDeep, 2, kHigh - 0.6, 0.95, kWood, kRounded, within(0, 37.6)},
        {kWide - 0.5, kDeep - 0.5, 1.8, kHigh, 1, kWood, kSoft, within(0.5, 37)},
        {kWide - 3.4, kDeep - 3.2, 0.8, kHigh, 1, kWood, kRounded, within(3.6, 37)},
        {kWide - 4, kDeep - 3.8, 0.6, kHigh - 1.3, 0.72, kCloth, kSharp, within(4.2, 37)},
        {kWide - 5, kDeep - 4.8, 0.6, kHigh - 1.3, 1, kCloth, kSoft, within(5.2, 37)},
        {0, 0, 0.6, kHigh - 1.3, 1, kCloth, kSoft, {14, 18.6, 14, 18.6}},
    };
    make.turn(rings, kX, kY);
    make.add_foot(kX, kY, kWide + 1.5, kDeep + 1.5, false);
}

}  // namespace beyond
