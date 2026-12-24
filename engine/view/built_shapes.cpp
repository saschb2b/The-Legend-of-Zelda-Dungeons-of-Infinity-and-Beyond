#include "view/built_shapes.h"

#include <vector>

namespace beyond {

namespace {

using Window = ShapeMaker::Window;
constexpr ShapeMaker::Edge kSoft = ShapeMaker::kSoft, kSharp = ShapeMaker::kSharp, kRounded = ShapeMaker::kRounded;

// A tub with a rim, heaped full.
struct Tub {
    double y, wide, deep, low, high;  // where its middle is, half its size, and the heights of its bottom and its rim
    Window rim;                       // in the picture. The line around it is one pixel wide
    double end_row;                   // where its front ends there
};
// While it shakes, its picture is a pixel lower.
Tub shake(Tub tub) {
    constexpr double kLower = 0.9;
    tub.low -= kLower;
    tub.high -= kLower;
    tub.rim.top++;
    tub.rim.bottom++;
    tub.end_row++;
    return tub;
}
void add_tub(ShapeMaker& make, const Tub& tub) {
    constexpr Matter::Kind kIron = Matter::kIron, kSteel = Matter::kSteel, kLoad = Matter::kCrystal;
    const auto within = [&](double much, double bottom) {
        return Window{tub.rim.left + much, tub.rim.top + much, tub.rim.right - much, bottom - much};
    };
    const double wide = tub.wide, deep = tub.deep, low = tub.low, high = tub.high, bottom = tub.rim.bottom;
    const ShapeMaker::Ring rings[] = {
        {wide - 1.4, deep - 1.4, 1.2, low, 0.55, kIron, kSoft, within(0.1, tub.end_row)},
        {wide - 0.9, deep - 0.9, 1.4, low + 0.9, 0.66, kIron, kSoft, within(0.1, tub.end_row - 1)},
        {wide - 0.4, deep - 0.4, 1.4, high - 1.6, 0.84, kIron, kSharp, within(0.1, bottom + 0.3)},
        {wide - 0.4, deep - 0.4, 1.4, high - 1.6, 0.84, kSteel, kSharp, within(0.1, bottom)},
        {wide, deep, 1.6, high - 1.4, 0.92, kSteel, kSoft, within(0.1, bottom)},
        {wide, deep, 1.6, high - 0.3, 1, kSteel, kRounded, within(0.1, bottom)},
        {wide - 0.3, deep - 0.3, 1.5, high, 1, kSteel, kSoft, within(0.3, bottom)},
        {wide - 0.9, deep - 0.9, 1.2, high, 1, kSteel, kSharp, within(0.9, bottom)},
        {wide - 0.9, deep - 0.9, 1.2, high - 0.7, 0.60, kLoad, kSoft, within(1.1, bottom)},
        {wide * 0.62, deep * 0.62, 2, high + 0.7, 0.96, kLoad, kSoft, within(3, bottom)},
        {0, 0, 2, high + 1.4, 1, kLoad, kSoft, {8, tub.rim.top / 2 + bottom / 2, 8, tub.rim.top / 2 + bottom / 2}},
    };
    make.turn(rings, 8, tub.y);
}

}  // namespace

// It rolls away from the camera or towards it.
void add_cart_along(ShapeMaker& make, bool shaken) {
    constexpr double kY = -8.3;
    for (const bool right : {false, true}) {
        const double x = right ? 14.1 : 1.9, first = right ? 13 : 1;
        make.add_wheel({{x, kY - 4, 2.5}, 2.5, 0.9, false, {first, 5, first + 2, 10}}, Matter::kIron);
        make.add_wheel({{x, kY + 4.6, 2.5}, 2.5, 0.9, false, {first, 13, first + 2, 17}}, Matter::kIron);
    }
    const Tub tub = {kY, 5.7, 6.7, 1.4, 10, {3, 2, 13, 12}, 17};
    add_tub(make, shaken ? shake(tub) : tub);
    make.add_foot(8, kY, 9, 8.6, false);
}

void add_cart_across(ShapeMaker& make, bool shaken) {
    constexpr double kY = -7.8;
    for (const double side : {-1.0, 1.0}) {
        const double x = 8 + side * 4.4, first = side < 0 ? 2 : 11;
        make.add_wheel({{x, kY - 3.6, 2.2}, 2.2, 0.6, true, {first, 16, first + 3, 19}}, Matter::kIron);
        make.add_wheel({{x, kY + 4.1, 2.2}, 2.2, 0.6, true, {first, 16, first + 3, 19}}, Matter::kIron);
    }
    const Tub tub = {kY, 7.5, 6, 2.6, 10.4, {1, 2, 15, 11}, 15.9};
    add_tub(make, shaken ? shake(tub) : tub);
    make.add_foot(8, kY, 9.5, 8.2, false);
}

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
