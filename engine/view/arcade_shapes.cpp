#include "view/arcade_shapes.h"

#include "view/models.h"
#include "view/paint_box.h"

namespace beyond {

namespace {

using Ring = ShapeMaker::Ring;
using Window = ShapeMaker::Window;
constexpr ShapeMaker::Edge kSoft = ShapeMaker::kSoft, kRounded = ShapeMaker::kRounded;
constexpr double kAll = ShapeMaker::kAll;
constexpr Matter::Kind kWood = Matter::kVarnish, kSteel = Matter::kSteel;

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

// Its picture shows the front of the house below its eaves. In the room that front stands where the picture begins (house_fronts.cpp), and the
// door is in its middle. The tubes come out of caps of brass, go up on both posts and meet over the head.
void add_arcade_porch(const SolidPlace& place, bool fine, ShapeFaces& to) {
    constexpr double kMiddle = 14, kBeforePost = -23.9, kBeforeHead = -23.2, kThick = 0.6;
    Modeller make(space_on_floor(place.x, place.y, place.z, place.u, place.v), fine, to.seen);
    const Modeller::Paint brass = painted(PaintBox::kGold, Matter::kGold, 0.9);
    for (const double side : {-1.0, 1.0}) {
        const Modeller::Paint glass = painted(side < 0 ? PaintBox::kNeonPink : PaintBox::kNeonTeal, Matter::kFire, 1, 1);
        const auto at = [&](double aside, double y, double z) { return Modeller::Knot{{kMiddle + side * aside, y, z}, kThick}; };
        make.rod({at(9.4, kBeforePost, 2.6), at(9.4, kBeforePost, 18.6), at(9.2, kBeforeHead, 20.8), at(8, kBeforeHead, 22), at(5, kBeforeHead, 22.8), at(2.4, kBeforeHead, 23.2)}, glass);
        make.turned(kMiddle + side * 9.4, kBeforePost, {{1.4, 0}, {1.4, 2.6}, {1, 3.2}, {0.6, 3.2}}, brass);
        make.block({kMiddle + side * 2.2 - 0.7, kBeforeHead - 0.9, 22.3}, {kMiddle + side * 2.2 + 0.7, kBeforeHead + 0.9, 24.1}, 0.4, brass);
        for (const double z : {8.0, 15.0}) make.block({kMiddle + side * 9.4 - 0.9, kBeforePost - 0.9, z}, {kMiddle + side * 9.4 + 0.9, kBeforePost + 0.8, z + 1}, 0.3, brass);
    }
}

}  // namespace beyond
