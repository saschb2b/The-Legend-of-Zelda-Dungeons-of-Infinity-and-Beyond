#include "view/house_trades.h"

#include <cmath>

#include "view/hand_made.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

constexpr double kPi = HandMade::kPi;

}  // namespace

// Each hangs from its hook by the handle. So it lies on its side below that, the heavy foot a little lower than the mouth, which it turns out into the room.
void add_mugs(Modeller& to, bool fine) {
    const HandMade by{to, fine};
    to.block({-12, 4.2, 0}, {12, 7.0, 1.3}, by.edge(0.45), HandMade::wood(Box::kSpice, 0.62));
    struct Mug {
        double x, high, wide, rises, turns;  // and these two are angles
        Box::Colour colour;
        Matter::Kind matter;
        double light;
    };
    constexpr Mug kMugs[] = {{-9.0, 5.0, 1.75, 0.10, 0.40, Box::kDullSteel, Matter::kIron, 0.74}, {-3.0, 4.5, 1.90, 0.17, 0.50, Box::kRust, Matter::kClay, 0.90}, {3.1, 5.2, 1.70, 0.07, 0.36, Box::kDullSteel, Matter::kIron, 0.70}, {9.0, 4.4, 1.85, 0.14, 0.46, Box::kSandStone, Matter::kClay, 0.86}};
    constexpr double kGrip = 8.2, kOut = 2.75, kHandle = 1.7, kThick = 0.36;  // where the handle lies in the hook, how far it stands off the mug, and half as thick as it is
    for (const Mug& mug : kMugs) {
        const Vector end{mug.x, kGrip - 0.8, 3.7};
        if (fine) to.rod({{{mug.x, 5.6, 1}, 0.34}, {{mug.x, 6.5, 2.0}, 0.34}, {{mug.x, kGrip + 0.2, 2.2}, 0.32}, {{mug.x, kGrip + 0.65, kOut}, 0.32}}, HandMade::iron());
        else to.rod({{{mug.x, 5.6, 1}, 0.36}, {{mug.x, kGrip + 0.4, 2.4}, 0.36}, {end, 0.3}}, HandMade::iron());
        const Vector mouth = Vector{std::cos(mug.rises) * std::cos(mug.turns), -std::sin(mug.rises), std::cos(mug.rises) * std::sin(mug.turns)}, foot = mouth * -1;
        const Vector below = unit(Vector{0, 1, 0} - mouth * mouth.y);  // from its handle through its middle
        Modeller lying = to.set(Vector{mug.x, kGrip, kOut} + below * (mug.wide + kHandle - kThick) + foot * (0.5 * mug.high), below, foot, cross(below, foot));
        const HandMade its{lying, fine};
        const Paint paint = painted(mug.colour, mug.matter, mug.light, 0.9), inside = painted(mug.colour, mug.matter, mug.light * 0.42, 0.9);
        if (!fine) {
            // The same mug from as few faces as it takes: two lights of its side, a dark mouth and its handle
            its.turned(0, 0, 0, {{mug.wide * 0.92, mug.high}, {mug.wide, 0.1}, {0, 0}}, paint, 1);
            its.turned(0, 0, 0, {{0, mug.high - 1.0}, {mug.wide * 0.92, mug.high}}, inside, 1);
            its.cord(4, kThick, paint, [&](double part) { return Vector{-mug.wide * 0.96 - (kHandle - kThick) * std::sin(kPi * part), -mug.high * (0.80 - 0.60 * part), 0}; });
            continue;
        }
        its.turned(0, 0, 0, {{mug.wide * 0.92, mug.high}, {mug.wide * 0.9, mug.high * 0.5}, {mug.wide, 0.2}, {0, 0}}, paint, 1);
        its.turned(0, 0, 0, {{mug.wide * 0.96, mug.high * 0.28 + 0.4}, {mug.wide * 1.04, mug.high * 0.28}}, painted(mug.colour, mug.matter, mug.light * 0.7, 0.9), 1);
        its.turned(0, 0, 0, {{0, mug.high - 1.3}, {mug.wide * 0.76, mug.high - 1.3}, {mug.wide * 0.92, mug.high}}, inside, 1);
        its.cord(6, kThick, paint, [&](double part) { return Vector{-mug.wide * 0.96 - (kHandle - kThick) * std::sin(kPi * part), -mug.high * (0.80 - 0.60 * part), 0}; });
        to.rod({{{mug.x, kGrip + 0.65, kOut}, 0.32}, {{mug.x, kGrip + 0.1, 3.5}, 0.30}, {end, 0.24}}, HandMade::iron());
    }
}

}  // namespace beyond
