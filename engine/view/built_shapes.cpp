#include "view/built_shapes.h"

#include <vector>

namespace beyond {

namespace {

using Step = ShapeMaker::Step;
using Span = ShapeMaker::Span;
using Spot = ShapeMaker::Spot;
using Window = ShapeMaker::Window;
using Level = ShapeMaker::Level;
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

// A machine to play at: a lit sign, a screen that leans back, a board with buttons and a front between two boards.
struct Cabinet {
    std::vector<Step> front, side;
    Span between;        // these boards
    double thick;        // is each of them,
    double first, last;  // and there they begin in the picture, the left and the right one
    Spot colour;         // of their inner and outer sides
};
void add_cabinet(ShapeMaker& make, const Cabinet& cabinet) {
    constexpr Matter::Kind kGlaze = Matter::kGlaze;
    const Span& between = cabinet.between;
    make.draw_out(cabinet.front, between, kGlaze);
    std::vector<Step> outline = cabinet.side;
    outline.insert(outline.begin(), {outline.front().y, 0, outline.back().row, 0.62});
    for (const bool right : {false, true}) {
        const double inner = right ? between.right - 0.4 : between.left + 0.4, left = right ? inner : inner - cabinet.thick;
        const double first = right ? cabinet.last : cabinet.first;
        make.draw_out(cabinet.side, {left, left + cabinet.thick, first, first + cabinet.thick - 0.2}, kGlaze, 0, 1);
        for (const bool outer : {false, true}) {
            make.close(outline, right == outer ? left + cabinet.thick : left, right == outer, cabinet.colour, kGlaze, cabinet.colour, kGlaze);
        }
    }
    make.add_foot((between.left + between.right) / 2, outline.front().y / 2 - 0.6, (between.right - between.left) / 2 + cabinet.thick + 1.5,
                  1.5 - outline.front().y / 2, false);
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
    constexpr double kX = 16, kHigh = 22.5, kWide = 15.4, kBack = -20, kFront = -1.2;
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
        const ShapeMaker::Pin foot = pin(kWide, kBack, 0, 13.2, 16.6, 0.72), corner = pin(kWide, kFront, 0, 13.2, 29.4, 0.72);
        const ShapeMaker::Pin inner = pin(0.5, kFront - 0.4, kHigh - 3.2, 0.6, 20.6, 0.9), hem = pin(4.6, kFront + 1.2, 0, 5.2, 29.4, 0.72);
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

void add_video_cabinet(ShapeMaker& make) {
    constexpr double kBack = -12;
    const std::vector<Step> front = {
        {kBack, 39.4, 0.6, 0.95}, {-6.8, 40, 4.9, 1, kSharp}, {-6.2, 38.8, 6.2, 0.9, kRounded}, {-4.8, 33.4, 10.9, 1, kSharp}, {-8.4, 32, 11.4, 0.45, kSharp},
        {-5.6, 21.4, 21.6, 0.95, kSharp}, {-0.8, 18.6, 28.9, 1, kSharp}, {-0.5, 16.2, 31.6, 0.85, kSharp}, {-2, 14.8, 32.4, 0.5, kSharp}, {-2, 0, 39.6, 0.7},
    };
    const std::vector<Step> side = {
        {kBack, 39.6, 1.2, 0.95}, {-6.4, 40.4, 4.9, 1, kRounded}, {-5.4, 38.8, 6, 1}, {-4, 32.4, 11.5, 0.95}, {-4.2, 22.4, 21, 0.9}, {0, 19.6, 28, 1, kRounded},
        {0.4, 18.4, 29, 0.95}, {0.2, 16, 31.8, 0.85}, {-1, 14.2, 33, 0.75}, {-1, 0, 39.6, 0.66},
    };
    add_cabinet(make, {front, side, {3, 21, 4, 20}, 3, 1, 20, {2.5, 30.5}});
}

// A machine for cards. A stool stands before it.
void add_poker_cabinet(ShapeMaker& make) {
    constexpr double kFoot = -16, kBack = -26.5;
    const std::vector<Step> front = {
        {kBack, 37.4, 0.6, 0.95}, {-22.4, 38, 3.9, 1, kSharp}, {-21.6, 34.4, 7.6, 1, kSharp}, {-24.4, 33, 8.4, 0.45, kSharp}, {-21.8, 20.4, 18.6, 0.95, kSharp},
        {-17, 17.8, 25.8, 1, kSharp}, {-16.7, 15, 28.6, 0.85, kSharp}, {-18, 13.8, 28.8, 0.5, kSharp}, {-18, 0, 28.95, 0.66},
    };
    const std::vector<Step> side = {{kBack, 20.4, 17.4, 0.95}, {-20.4, 20.6, 18.5, 1, kSharp}, {-15.8, 18, 28, 1, kRounded}, {kFoot, 0, 31.6, 0.7}};
    add_cabinet(make, {front, side, {4, 20, 4, 19}, 2, 1.2, 19.8, {1.5, 24.5}});
    constexpr double kX = 11.5, kY = -6.4;
    constexpr Window kSeat = {7.6, 33.1, 15.4, 39.9}, kLeg = {10.2, 40.2, 12.8, 41.8};
    for (const double x : {kX - 8.2, kX + 8.2}) {
        const double first = x < kX ? 1.1 : 16.6;
        const Window arm = {first, 33.1, first + 5.2, 37.9};
        const ShapeMaker::Ring rings[] = {
            {2.6, 3.6, 0.8, 7.6, 0.6, Matter::kVarnish, kSoft, arm}, {2.7, 3.8, 0.8, 9.6, 0.95, Matter::kVarnish, kRounded, arm},
            {2.4, 3.5, 0.7, 10.0, 1, Matter::kVarnish, kSoft, arm}, {0, 0, 0.7, 10.0, 1, Matter::kVarnish, kSoft, {first + 2.6, 36, first + 2.6, 36}},
        };
        make.turn(rings, x, kY);
    }
    constexpr Level kStool[] = {
        {4.2, 0, 0.62, kSoft, kLeg}, {4.0, 0.8, 0.80, kSoft, kLeg}, {1.4, 1.6, 0.62, kSoft, kLeg}, {1.2, 7, 0.55, kSharp, kLeg},
        {4.5, 7.4, 0.70, kSoft, kSeat}, {5.0, 8.2, 0.92, kSoft, kSeat}, {4.8, 9.2, 1, kSoft, kSeat}, {3.6, 9.8, 1, kSoft, kSeat}, {0, 10, 1, kSoft, {11.5, 36.5, 11.5, 36.5}},
    };
    make.turn(kStool, Matter::kCloth, kX, kY);
}

// Behind the glass hangs a claw.
void add_claw_machine(ShapeMaker& make) {
    constexpr double kBack = -12.4;
    const std::vector<Step> front = {
        {kBack, 38.2, 0.6, 0.95}, {-6.4, 38.6, 5.8, 1, kSharp}, {-5.8, 37.6, 7.2, 0.95, kRounded}, {-4.6, 32.6, 12.8, 1, kSharp}, {-6.4, 31.6, 13.3, 0.5, kSharp},
        {-6.4, 18.4, 27.6, 0.9, kSharp}, {-1.4, 16.4, 32.6, 1, kSharp}, {-1.1, 14.4, 35.4, 0.9, kSharp}, {-2.4, 13.4, 36, 0.6, kSharp}, {-2.4, 2.6, 40.6, 0.75, kSharp},
        {-3, 2.2, 41, 0.5, kSharp}, {-3, 0, 42.6, 0.5},
    };
    const std::vector<Step> side = {
        {kBack, 38.6, 1.2, 0.95}, {-5.8, 39.2, 5.8, 1, kRounded}, {-4, 32, 13, 0.95}, {-4.6, 20.4, 26, 0.9}, {-0.6, 17.4, 31, 1, kRounded}, {-0.2, 15.6, 33.4, 0.95},
        {-1.6, 12.8, 37, 0.8}, {-1.6, 0, 42.6, 0.66},
    };
    add_cabinet(make, {front, side, {2.4, 21.6, 2.4, 21.6}, 2, 1, 21, {2.5, 37.5}});
}

// Its sign shines over a glass front.
void add_pop_machine(ShapeMaker& make) {
    constexpr double kX = 12, kY = -6.6, kWide = 11.4, kDeep = 6;
    constexpr Matter::Kind kGlaze = Matter::kGlaze;
    const auto rows = [](double top, double bottom) { return Window{1.2, top, 22.8, bottom}; };
    const ShapeMaker::Ring rings[] = {
        {kWide - 0.6, kDeep - 0.6, 1.2, 0, 0.55, kGlaze, kSoft, rows(1.2, 39.6)},
        {kWide - 0.6, kDeep - 0.6, 1.2, 4.4, 0.62, kGlaze, kSharp, rows(1.2, 36.4)},
        {kWide, kDeep, 1.6, 4.8, 0.70, kGlaze, kSoft, rows(1.2, 36)},
        {kWide, kDeep, 1.6, 28.4, 0.95, kGlaze, kRounded, rows(1.2, 14.6)},
        {kWide + 0.3, kDeep + 0.3, 1.8, 28.8, 0.95, kGlaze, kSoft, rows(1.2, 13.4)},
        {kWide + 0.3, kDeep + 0.3, 1.8, 37.4, 1, kGlaze, kRounded, rows(1.2, 6.4)},
        {kWide - 0.6, kDeep - 0.6, 1.4, 38.4, 1, kGlaze, kSoft, rows(1.4, 5.6)},
        {0, 0, 1.4, 38.4, 1, kGlaze, kSoft, {12, 3, 12, 3}},
    };
    make.turn(rings, kX, kY);
    make.add_foot(kX, kY, kWide + 2, kDeep + 2, false);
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
