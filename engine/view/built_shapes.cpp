#include "view/built_shapes.h"

namespace beyond {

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
        // Its hem is bound with the red cord of the picture's edge, which goes from the top around the back to the front.
        const ShapeMaker::Vector way[] = {{kX - side * 0.5, far.at.y, kHigh + 0.4}, {kX + side * kWide, kBack, kCord}, {kX + side * kWide, kFront, kCord},
                                          {kX + side * kWide, kFront + 0.6, kCord}};
        for (int i = 0; i < 3; i++) make.add_spike({way[i], way[i + 1], kCord, {1.5, 15.5}, {1.5, 19.5}, i < 2 ? kCord : 0}, kCloth, 1);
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

}  // namespace beyond
