// The castle: banners and crests.
#include <algorithm>
#include <cmath>

#include "view/models.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A cloth with three points on a golden rod
void add_banner(Modeller& to) {
    const Paint stone{8, 0, Matter::kStone}, blue{2, 11, Matter::kCloth}, red{11, 11, Matter::kCloth}, thread{4, 1, Matter::kCloth}, gold{4, 5, Matter::kGold};
    const auto fold = [](double x, double y) { return 1.5 + 0.95 * std::sin(x * 0.785 + 0.4) * std::min((y - 6) / 7, 1.0) + (y - 6) * 0.04; };
    // Three points, the one in the middle as long as the others
    const auto end = [](double x) {
        const double from = std::fabs(x - 16), part = std::fabs(from - 8) / 4;
        return from < 4 ? 23.4 - from * 0.85 : from < 12 ? 23.4 - part * 3.4 : 20 - (from - 12) * 1.6;
    };
    const auto cloth = [&](double left, double right, double top, const Paint& paint, double over, int pieces) {
        to.surface(to.is_fine() ? pieces : pieces / 2, to.is_fine() ? 6 : 3, paint, [&](double across, double below) {
            const double x = left + (right - left) * across, y = top + (end(x) - over - top) * below;
            return Vector{x, y, fold(x, y) + (over > 0 ? 0.25 : 0)};
        });
    };
    cloth(1.4, 30.6, 5.4, blue, 0, 32);
    cloth(4, 28, 5.4, red, 2, 28);
    std::vector<Modeller::Knot> wave;
    for (const Dot& at : {Dot{6.4, 10}, {7.2, 13.4}, {9.6, 15.6}, {12.4, 14.4}, {16, 11.4}, {19.6, 14.4}, {22.4, 15.6}, {24.8, 13.4}, {25.6, 10}}) wave.push_back({{at.x, at.y, fold(at.x, at.y) + 0.3}, 0.62});
    to.rod(wave, thread);
    for (const Dot& at : {Dot{8.4, 18.8}, {16, 17}, {23.6, 18.8}}) to.ball({at.x, at.y, fold(at.x, at.y) + 0.3}, {1.3, 1.3, 0.6}, thread);
    for (const double x : {5.0, 27.0}) {
        to.tapered({x - 1.6, 1.2, x + 1.6, 7, 0}, {x - 1.3, 1.8, x + 1.3, 5.6, 1.8}, 0.8, stone);
        to.block({x - 0.8, 3, 1}, {x + 0.8, 5.4, 3.6}, 0.6, stone);
    }
    to.rod({{{0.6, 5, 2.6}, 0.95}, {{31.4, 5, 2.6}, 0.95}}, gold);
    for (const double x : {0.2, 31.8}) {
        to.ball({x, 5, 2.6}, {1.7, 1.7, 1.7}, gold);
        to.ball({x + (x < 16 ? -1.5 : 1.5), 5, 2.6}, {0.8, 0.8, 0.8}, thread);
    }
    for (int i = 0; i < 9; i++) to.block({2.4 + i * 3.4 - 0.7, 3.9, 2.2}, {2.4 + i * 3.4 + 0.7, 7.4, 3.7}, 0.6, i % 2 ? red : blue);
}

// Three triangles of blue glass between golden wings
void add_crest(Modeller& to) {
    const Paint cream{4, 1, Matter::kGold}, stone{10, 1, Matter::kStone}, gold{4, 7, Matter::kGold}, dark{14, 16, Matter::kIron}, glass{15, 11, Matter::kCrystal};
    for (const double side : {-1.0, 1.0}) {
        for (int i = 0; i < 3; i++) {
            const double far = 13.5 - i * 1.6, down = i * 2.7;
            to.rod({{{16 + side * 5, 13.5 + down * 0.5, 0.9}, 1.0}, {{16 + side * 10, 11.5 + down, 1.5}, 1.5}, {{16 + side * (far + 1), 6.6 + down * 1.25, 1.1}, 0.7}}, gold);
        }
    }
    const auto triangle = [](double x, double y, double wide, double tall) { return Outline{{x - wide, y + tall}, {x, y}, {x + wide, y + tall}}; };
    to.plate(triangle(16, 5.6, 15.4, 17.4), {16, 16.6}, 0, 0.9, 0.3, dark);
    for (const Dot& at : {Dot{16, 6.4}, {8.7, 14.4}, {23.3, 14.4}}) to.plate(triangle(at.x, at.y + 0.6, 5.6, 6.4), {at.x, at.y + 4.6}, 0.6, 2, 0.8, glass, 0.5);
    const auto bar = [&](double x0, double y0, double x1, double y1) { to.rod({{{x0, y0, 1.7}, 0.75}, {{x1, y1, 1.7}, 0.75}}, cream); };
    for (const Dot& at : {Dot{8.7, 14.2}, {23.3, 14.2}, {16, 6.0}}) {
        bar(at.x - 7.2, at.y + 8.2, at.x + 7.2, at.y + 8.2);
        bar(at.x - 7.2, at.y + 8.2, at.x, at.y);
        bar(at.x + 7.2, at.y + 8.2, at.x, at.y);
    }
    // It hangs from a knob.
    to.rod({{{13.4, 9.6, 2}, 0.35}, {{16, 3, 2.4}, 0.35}, {{18.6, 9.6, 2}, 0.35}}, gold);
    to.tapered({14.2, 1, 17.8, 4.6, 0}, {14.6, 1.4, 17.4, 4.2, 1.2}, 0.6, stone);
    to.ball({16, 2.8, 2}, {1.4, 1.4, 1.4}, gold);
}

}  // namespace

// Its furniture has none so far and shows the game's drawings.
const FloorModels kCastleModels{{}, {add_banner, add_crest}};

}  // namespace beyond
