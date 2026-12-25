#include "view/arcade_shapes.h"

#include <cmath>
#include <vector>

#include "view/gleams.h"
#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Ring = ShapeMaker::Ring;
using Window = ShapeMaker::Window;
constexpr ShapeMaker::Edge kSoft = ShapeMaker::kSoft, kRounded = ShapeMaker::kRounded;
constexpr double kAll = ShapeMaker::kAll;
constexpr Matter::Kind kWood = Matter::kVarnish, kSteel = Matter::kSteel;
constexpr double kPi = 3.14159265358979323846;

// What a turned top shows of its picture, so far from its middle.
constexpr Window around(double column, double row, double wide, double deep) { return {column - wide, row - deep, column + wide, row + deep}; }

}  // namespace

// A low post with a jar on it, in which a fairy lives.
void add_fairy_post(ShapeMaker& make) {
    constexpr double kX = 7, kY = -5.2, kPlate = 11, kJar = 14;
    constexpr Matter::Kind kFairy = Matter::kFire, kJarGlass = Matter::kGlass;
    const auto rows = [](double half, double top, double bottom) { return Window{kX - half, top, kX + half, bottom}; };
    const auto brass = [&](double radius, double z, double light, double row, ShapeMaker::Edge edge = kSoft) { return Ring{radius, radius * 0.86, kAll, z, light, kSteel, edge, rows(4.6, row, row)}; };
    const Ring post[] = {
        brass(5.6, 0, 0.6, 26.4), brass(5.6, 2.2, 0.95, 24.5, kRounded), {3.9, 3.4, kAll, 2.8, 0.7, kWood, kSoft, rows(2.8, 22.6, 23.4)}, {3.6, 3.1, kAll, kPlate - 1.2, 0.8, kWood, kSoft, rows(2.8, 17.6, 18.4)},
        brass(4.6, kPlate - 1, 0.7, 16), brass(5.8, kPlate, 0.8, 15.4), brass(5.8, kPlate + 2, 1, 14.4, kRounded), brass(5, kJar - 0.6, 1, 14.4), brass(0, kJar - 0.6, 1, 14.4),
    };
    make.turn(post, kX, kY);
    // She shines through the glass, and is never quite still.
    const auto glow = [&](double part) { return around(kX, 8.4, 2.4 * part, 2.4 * part); };
    const Ring fairy[] = {{0.6, 0.6, kAll, kJar + 1.8, 1, kFairy, kSoft, glow(0.8)}, {2.3, 2, kAll, kJar + 3.2, 1, kFairy, kSoft, glow(1)}, {2.6, 2.2, kAll, kJar + 4.6, 1, kFairy, kSoft, glow(1)},
                          {1.6, 1.4, kAll, kJar + 6.2, 1, kFairy, kSoft, glow(0.6)}, {0, 0, kAll, kJar + 6.8, 1, kFairy, kSoft, glow(0)}};
    make.turn(fairy, kX, kY);
    const auto glass = [&](double radius, double z, double light, double top) { return Ring{radius, radius * 0.86, kAll, z, light, kJarGlass, kSoft, rows(radius * 0.8, top, top + 1)}; };
    const Ring jar[] = {glass(4.4, kJar - 0.4, 0.8, 10.4), glass(4.8, kJar + 1, 0.9, 9.4), glass(4.8, kJar + 6, 1, 5.4), glass(3.8, kJar + 8.2, 1, 4.2), glass(2, kJar + 9.2, 1, 4)};
    make.turn(jar, kX, kY);
    const Window cork = {6.1, 1.2, 7.9, 1.8};
    const Ring stopper[] = {{1.9, 1.7, kAll, kJar + 9, 0.7, kWood, kSoft, cork}, {2.2, 1.9, kAll, kJar + 11.6, 1, kWood, kRounded, cork}, {0, 0, kAll, kJar + 11.8, 1, kWood, kSoft, cork}};
    make.turn(stopper, kX, kY);
    make.add_foot(kX, kY, 5.6, 4.8, true);
}

// An arch of glass around the door of its house, as the flat picture draws it: it comes out of caps of brass, goes up before both posts
// (house_fronts.cpp), and meets below the rim of the roof (house_roofs.cpp). The posts reach out furthest, and all of it stands before them.
void add_arcade_porch(const SolidPlace& place, bool fine, ShapeFaces& to) {
    constexpr double kMiddle = 14, kPost = 11.8, kThick = 0.65, kFoot = 2.4, kTop = 24.6, kRound = 3.6, kEnd = 1.9;
    // What it throws on the posts, on the door and on the way before it lies below it. The lighter qualities have no lens that makes that softer
    const double much = fine ? 1 : 0.5;
    for (const double side : {-1.0, 1.0}) {
        const PaintBox::Colour gas = side < 0 ? PaintBox::kNeonPink : PaintBox::kNeonTeal;
        const auto shine = [&](double aside, double y, double z, const Vector& wide, const Vector& high, double strong) {
            add_gleam(to.seen, {place.x + kMiddle + side * aside, place.y + y, place.z + z}, wide, high, gas, strong * much);
        };
        shine(10, 7, 0.3, {21, 0, 0}, {0, -13, 0}, 0.34);
        shine(kPost, -0.3, 11, {7, 0, 0}, {0, 0, 17}, 0.40);
        shine(6, -0.3, kTop, {12, 0, 0}, {0, 0, 7}, 0.30);
    }
    const size_t gleams = to.seen.size();
    Modeller make(space_on_floor(place.x, place.y, place.z, place.u, place.v), fine, to.seen);
    const Modeller::Paint brass = painted(PaintBox::kGold, Matter::kGold, 0.9);
    for (const double side : {-1.0, 1.0}) {
        // About as far from one place to the next everywhere, or the curve through them would swing over its bend
        constexpr int kUp = 7, kAlong = 3, kBends = 3;
        const auto bend = [&](double before, double thick, const Modeller::Paint& paint) {
            std::vector<Modeller::Knot> tube;
            const auto go_through = [&](double aside, double z) { tube.push_back({{kMiddle + side * aside, before, z}, thick}); };
            for (int i = 0; i < kUp; i++) go_through(kPost, kFoot + (kTop - kRound - kFoot) * i / kUp);
            for (int i = 0; i <= kBends; i++) go_through(kPost - kRound * (1 - std::cos(kPi / 2 * i / kBends)), kTop - kRound * (1 - std::sin(kPi / 2 * i / kBends)));
            for (int i = 1; i <= kAlong; i++) go_through(kPost - kRound + (kEnd - kPost + kRound) * i / kAlong, kTop);
            make.rod(tube, paint);
        };
        bend(0, kThick, painted(side < 0 ? PaintBox::kNeonPink : PaintBox::kNeonTeal, Matter::kFire, 1, 1));
        if (fine) bend(kThick * 0.7, kThick * 0.45, painted(PaintBox::kLinen, Matter::kFire, 1, 1));  // the gas is whitest in its middle
        make.turned(kMiddle + side * kPost, 0, {{1.5, 0}, {1.5, kFoot}, {1.1, kFoot + 0.6}, {kThick, kFoot + 0.6}}, brass);
        for (const double z : {8.4, 16.8}) make.block({kMiddle + side * kPost - 1.1, -1, z}, {kMiddle + side * kPost + 1.1, 0.8, z + 1}, 0.3, brass);
    }
    make.block({kMiddle - kEnd - 0.3, -0.9, kTop - 1}, {kMiddle + kEnd + 0.3, 0.9, kTop + 1}, 0.5, brass);
    to.mirrored.assign(to.seen.begin() + static_cast<std::ptrdiff_t>(gleams), to.seen.end());  // a puddle has no soft light, there it would be a pane
}

}  // namespace beyond
