#include "view/snowman.h"

#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/cells.h"
#include "view/models.h"
#include "view/paint_box.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;
using Box = PaintBox;

constexpr double kX = 469, kY = 459;  // where he stands in the room
constexpr double kLooksUp = 0.62;     // so far back is his head, so that one sees his face from above

// His head with all that is in it, and the hat, which sits far back
void add_head(Modeller& to, const Paint& snow, const Paint& coal) {
    const Paint felt = painted(Box::kBlack, Matter::kCloth, 1.35), band = painted(Box::kRed, Matter::kCloth), nose = painted(Box::kOchre, Matter::kClay, 1.15);
    to.ball({0, 0, 3.0}, {3.7, 3.6, 3.5}, snow);
    for (const double side : {-1.0, 1.0}) to.ball({-0.2 + side * 1.35, 3.25, 4.1}, {0.55, 0.45, 0.62}, coal);
    to.rod({{{-0.2, 3.3, 2.9}, 0.8}, {{-1.0, 5.2, 2.5}, 0.5}, {{-1.7, 6.9, 2.2}, 0.12}}, nose);
    for (int i = -2; i <= 2 && to.is_fine(); i++) to.ball({-0.2 + i * 0.85, 3.35 - 0.12 * i * i, 0.75 + 0.22 * i * i}, {0.36, 0.34, 0.36}, coal);
    to.turned(0, -0.4, {{3.6, 5.3}, {4.7, 5.5}, {4.8, 5.9}, {4.5, 6.2}, {2.9, 6.3}}, felt);
    to.turned(0, -0.4, {{2.95, 6.1}, {2.9, 7.2}}, band);
    to.turned(0, -0.4, {{2.9, 7.1}, {3.0, 10.0}, {2.6, 10.6}, {0.01, 10.7}}, felt);
}

// He looks up to the one who looks down at him, and a little to the left. What nobody has smoothed is the snow around his foot.
void add_snowman(Modeller& to) {
    const Paint snow = painted(Box::kSnow, Matter::kSand), coal = painted(Box::kBlack, Matter::kClay, 1.1), twig = painted(Box::kBark, Matter::kWood);
    to.turned(0, 0, {{7.3, 0.0}, {6.5, 0.6}, {4.9, 1.7}}, snow);
    to.ball({0, 0, 4.4}, {6.4, 6.2, 5.4}, snow);
    to.ball({0.1, -0.7, 11.4}, {4.7, 4.5, 4.3}, snow);
    for (const double side : {-1.0, 1.0}) {
        const double up = side < 0 ? 2.4 : -0.6;
        to.rod({{{side * 3.9, -0.4, 12.2}, 0.6}, {{side * 7.4, 0.2, 13.2 + up}, 0.46}, {{side * 10.2, 0.4, 15.0 + 1.6 * up}, 0.26}}, twig);
        to.rod({{{side * 7.8, 0.2, 13.5 + up}, 0.34}, {{side * 10.4, 1.0, 13.2 + 1.2 * up}, 0.18}}, twig);
    }
    // Buttons, where the two balls are seen best
    for (const double up : {0.95, 0.45}) to.ball({-0.3, -0.7 + 4.45 * std::cos(up), 11.4 + 4.25 * std::sin(up)}, {0.62, 0.55, 0.62}, coal);
    to.ball({-0.3, 6.1 * std::cos(0.5), 4.4 + 5.3 * std::sin(0.5)}, {0.68, 0.6, 0.68}, coal);
    const double low = std::sin(kLooksUp), high = std::cos(kLooksUp);
    Modeller head = to.set({-0.1, -0.9, 14.2}, {1, 0, 0}, {0, high, low}, {0, -low, high});
    add_head(head, snow, coal);
}

// A soft shade on the snow, away from the sun
void add_shade(std::vector<Corner>& corners, double x, double y, double z, double wide, double deep) {
    constexpr int kParts = 12;
    constexpr double kPi = 3.14159265358979;
    const auto put = [&](double part, double far) {
        const double angle = 2 * kPi * part / kParts;
        corners.push_back({static_cast<float>(x + std::cos(angle) * far * wide), static_cast<float>(y + std::sin(angle) * far * deep), static_cast<float>(z + 0.1), body_colour(0, far, 120, Matter::kShade), 0, 0});
    };
    for (int i = 0; i < kParts; i++) put(i, 0), put(i + 1, 0), put(i, 1), put(i + 1, 1);
}

}  // namespace

void build_snowman(PropBuilder& builder, const Props& props, bool fine) {
    if (!props.snows || !props.pole.there) return;
    const double x = props.x + kX, y = props.y + kY, front = y + 3;
    std::vector<Corner> corners;
    const double z = AllAround::is_on() ? kWallHeight : 0;
    add_shade(corners, x + 4, y - 1, z, 16, 10);
    Modeller to(space_on_floor(x, y, z, 0, 0), fine, corners);
    add_snowman(to);
    // On top of the rocks, and no more snow falls on him
    builder.add_body({Props::kOnWalls, builder.row_of(front), PropBuilder::kRoofTurn, front, x}, corners);
}

}  // namespace beyond
