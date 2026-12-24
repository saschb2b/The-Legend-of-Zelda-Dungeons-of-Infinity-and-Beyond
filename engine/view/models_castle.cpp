// The castle: thrones, a table, a basin, banners and crests.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// An oval cushion in folds like a shell, and gems beside it
void add_shell(Modeller& back, const ThroneTones& tones) {
    const Outline cushion = oval({16, 11}, 8.6, 6.4, 20);
    back.plate(cushion, {16, 11}, 2.2, 3, 0.6, tones.back, 1.6);
    for (const double turn : {-1.0, -0.5, 0.0, 0.5, 1.0}) {
        back.rod({{{16 + turn * 1.2, 16, 3.6}, 0.26}, {{16 + turn * 5, 11.4 + std::fabs(turn) * 1.4, 4.7}, 0.34}, {{16 + turn * 7, 6.6 + std::fabs(turn) * 2.4, 3.5}, 0.24}}, tones.seam);
    }
    back.cord(cushion, 3, 0.62, tones.edge);
    back.ball({16, 16.6, 3.6}, {1.5, 1.3, 1}, tones.frame);
    back.plate({{16, -0.6}, {17.9, 2}, {16, 4}, {14.1, 2}}, {16, 1.9}, 2.4, 3.4, 0.4, tones.gem);
    for (const double side : {-1.0, 1.0}) {
        back.ball({16 + side * 9.6, 5.6, 2.6}, {1.2, 1.9, 0.9}, tones.gem);
        back.ball({16 + side * 10.6, 14.8, 2.6}, {1.1, 1.7, 0.9}, tones.gem);
    }
}

void add_castle_throne(Modeller& to) {
    const Paint gold{3, 6, Matter::kGold}, cream{8, 0, Matter::kGold}, dark{9, 28, Matter::kGold}, cloth{13, 10, Matter::kCloth}, pad{13, 22, Matter::kCloth},
        gem{13, 22, Matter::kCrystal};
    add_throne(to, {gold, cream, dark, cloth, cloth, pad, gem}, add_shell);
}

void add_table(Modeller& to) {
    const Paint wood{3, 29, Matter::kVarnish}, red{12, 6, Matter::kCloth}, light{1, 23, Matter::kCloth}, cream{4, 2, Matter::kCloth}, brown{7, 28, Matter::kCloth}, blue{7, 5, Matter::kCloth};
    Paint fall = red;
    fall.foot = 0.6;
    for (const double y : {8.0, 27.5}) {
        for (const double x : {2.0, 27.0}) to.tapered({x + 0.4, y + 0.4, x + 2.6, y + 2.6, 0}, {x, y, x + 3, y + 3, 8}, 0.6, wood);
    }
    to.block({1.4, 7, 6}, {30.6, 31, 9}, 0.6, wood);
    // The cloth hangs over its edges.
    const auto hanging = [&](double from_x, double from_y, double to_x, double to_y, double out_x, double out_y, int waves) {
        const auto place = [=](double across, double below) {
            const double wave = std::sin(across * waves * 6.283) * 0.5 + 0.5, out = below * (0.3 + 0.6 * wave);
            return Vector{from_x + (to_x - from_x) * across + out_x * out, from_y + (to_y - from_y) * across + out_y * out, 9.2 - below * (4.2 - 0.4 * wave)};
        };
        to.surface(to.is_fine() ? waves * 4 : waves * 2, 3, fall, place);
        std::vector<Modeller::Knot> hem;
        const int knots = to.is_fine() ? waves * 4 : waves * 2;
        for (int i = 0; i <= knots; i++) hem.push_back({place(static_cast<double>(i) / knots, 0.96), 0.26});
        to.rod(hem, light);
    };
    hanging(0.5, 6, 0.5, 31.4, -1, 0, 5);
    hanging(31.5, 31.4, 31.5, 6, 1, 0, 5);
    hanging(0.8, 31.6, 31.2, 31.6, 0, 1, 6);
    to.block({0.3, 5.6, 8.4}, {31.7, 31.8, 9.9}, 1, red);
    // What is stitched on it
    to.cord(rounded(2.6, 7.8, 29.4, 29.6, 0.8), 9.85, 0.34, cream);
    to.cord({{9, 10.6}, {23, 10.6}, {23, 12.4}, {25.8, 12.4}, {25.8, 25}, {23, 25}, {23, 26.8}, {9, 26.8}, {9, 25}, {6.2, 25}, {6.2, 12.4}, {9, 12.4}}, 9.9, 0.32, brown);
    for (const double x : {5.4, 26.6}) {
        for (const double y : {10.4, 27.0}) to.plate({{x, y - 1.3}, {x + 1.2, y}, {x, y + 1.3}, {x - 1.2, y}}, {x, y}, 9.8, 10.2, 0.2, blue);
    }
}

void add_castle_basin(Modeller& to) { add_basin(to, Matter::kMarble); }

// Three triangles of blue glass between golden wings
void add_crest(Modeller& to) {
    const Paint cream{4, 1, Matter::kGold}, stone{10, 1, Matter::kStone}, gold{4, 7, Matter::kGold}, dark{14, 16, Matter::kIron}, glass{15, 11, Matter::kCrystal};
    // Feathers that lie over each other, the lowest one first
    for (const double side : {-1.0, 1.0}) {
        for (int i = 3; i >= 0; i--) {
            const double far = 15.4 - i * 1.7, down = 8.4 + i * 2.5, root = 9.6 + i * 1.7;
            const Outline feather = softened({{16 + side * 5, root - 1}, {16 + side * (far - 4), down - 1.9}, {16 + side * far, down - 2.4}, {16 + side * (far - 0.8), down}, {16 + side * (far - 4.6), down + 1.3}, {16 + side * 5, root + 1.6}}, 1);
            const Outline around(side > 0 ? feather : Outline(feather.rbegin(), feather.rend()));
            to.plate(around, {16 + side * (far - 5), (down + root) / 2}, 0.2, 1.3 + (3 - i) * 0.35, 0.5, i % 2 ? stone : gold, 0.4);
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

const FloorModels kCastleModels{{add_castle_throne, add_castle_throne, add_table, add_castle_basin}, {add_banner, add_crest}};

}  // namespace beyond
