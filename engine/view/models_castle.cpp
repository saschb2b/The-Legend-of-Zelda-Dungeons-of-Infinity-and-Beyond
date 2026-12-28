// The castle: thrones, a table, a basin, banners and crests.
#include <cmath>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_backs.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A cushion like a shell between wings of gold that end in five pale points. All of it is set with drops of the colour of the cushion.
void add_shell(Modeller& back, const ThroneTones& tones) {
    const Outline wings = softened(mirrored({{7, AllAround::is_on() ? 18.0 : 16.2}, {3.2, 15.8}, {1.2, 13}, {1, 10.8}, {2.5, 8.9}, {2.1, 7.2}, {0.3, 5.7}, {1.6, 3.6}, {0.2, 0.8}, {2, 0}, {4.8, 2.6}, {8.5, -0.6}, {12.2, 1.6}, {16, -0.8}}, 16));
    if (AllAround::is_on()) add_panel_back(back, wings, {16, 8}, 2.4, {tones.gold, tones.olive, tones.dark});
    back.plate(wings, {16, 8}, -2.4, 0.6, 0.8, tones.olive);
    const auto inner = [](double x, double y, double part) { return Dot{16 + (x - 16) * part, 8 + (y - 8) * part}; };
    Outline smaller;
    for (const Dot& dot : wings) smaller.push_back(inner(dot.x, dot.y, 0.92));
    back.plate(smaller, {16, 8}, 0.4, 1.4, 0.7, tones.gold);
    const auto add_point = [&](double x, double top, double wide, double lean) {
        const auto at = [&](double across, double down) { return Dot{x + across * wide + lean * (4 - down) * 0.3, top + down}; };
        back.plate(softened({at(-1, 5.6), at(-1, 2), at(-0.4, 0.2), at(0.4, 0.2), at(1, 2), at(1, 5.6), at(0, 6.6)}), at(0, 3), 0.8, 2.3, 0.6, tones.pale, 0.3);
        back.plate(softened({at(-0.5, 5.6), at(-0.5, 2.8), at(0, 1.8), at(0.5, 2.8), at(0.5, 5.6)}), at(0, 4), 2.2, 2.7, 0.3, tones.gold);
    };
    for (const double side : {-1.0, 1.0}) {
        back.rod({{{16 + side * 14.2, 0.4, 0.8}, 0.8}, {{16 + side * 13.2, 3, 1.4}, 1.1}, {{16 + side * 12, 5, 1.6}, 0.9}, {{16 + side * 12.8, 7, 1}, 0.6}}, tones.pale);
        back.rod({{{16 + side * 14, 10, 0.8}, 0.7}, {{16 + side * 13.6, 12.4, 1.2}, 0.8}, {{16 + side * 11.6, 15.4, 1}, 0.7}}, tones.pale);
        add_point(16 + side * 7.5, -0.6, 2.7, 0);
    }
    add_point(16, -0.7, 2.6, 0);
    // Struts from the points around the cushion
    back.plate(oval({16, 10}, 8.8, 6, 20), {16, 10}, 0.8, 1.9, 0.6, tones.olive);
    for (const double side : {-1.0, 1.0}) back.rod({{{16 + side * 6, 4.6, 2.2}, 0.8}, {{16 + side * 8.2, 7.2, 2.2}, 0.9}, {{16 + side * 8.4, 10.2, 1.8}, 0.7}}, tones.pale);
    back.plate(oval({16, 9.8}, 7.6, 5, 20), {16, 9.8}, 1, 2.2, 0.4, tones.deep);
    const Outline cushion = oval({16, 9.6}, 6.7, 4, 20);
    back.plate(cushion, {16, 9.6}, 1.8, 3, 0.8, tones.cloth, 1.7);
    for (const double turn : {-1.0, -0.5, 0.0, 0.5, 1.0}) {
        back.rod({{{16 + turn * 1.6, 12.9, 3.2}, 0.24}, {{16 + turn * 4.4, 10 + std::fabs(turn) * 0.8, 4.6}, 0.34}, {{16 + turn * 5.8, 6.9 + std::fabs(turn) * 1.6, 3.4}, 0.24}}, tones.fold);
    }
    back.rod({{{10.6, 12, 2.8}, 0.4}, {{13, 13.4, 3.2}, 0.7}, {{16, 13.6, 3.4}, 0.8}, {{19, 13.4, 3.2}, 0.7}, {{21.4, 12, 2.8}, 0.4}}, tones.fold);
    // Drops: one above the cushion and two on each side
    back.plate(softened({{14, 5.8}, {14.4, 3.6}, {16, 1.6}, {17.6, 3.6}, {18, 5.8}}), {16, 4.4}, 2, 3, 0.5, tones.fold, 0.6);
    back.ball({16, 3.6, 3.3}, {0.9, 1, 0.5}, tones.cloth);
    for (const double side : {-1.0, 1.0}) {
        back.rod({{{16 + side * 8, 3, 2}, 0.3}, {{16 + side * 9.3, 4.8, 2.3}, 1.05}, {{16 + side * 10.6, 6.9, 1.6}, 0.35}}, tones.fold);
        back.rod({{{16 + side * 8.9, 3.9, 3.1}, 0.2}, {{16 + side * 9.8, 5.4, 3}, 0.4}}, tones.cloth);
        back.rod({{{16 + side * 11.4, 10.6, 1.6}, 0.3}, {{16 + side * 10.3, 12.6, 2.2}, 1.05}, {{16 + side * 8.7, 14.4, 1.6}, 0.35}}, tones.fold);
        back.rod({{{16 + side * 10.8, 11.6, 2.9}, 0.2}, {{16 + side * 9.9, 13, 3}, 0.4}}, tones.cloth);
    }
}

void add_castle_throne(Modeller& to) {
    const Paint pale{8, 0, Matter::kGold, 0.94}, gold{15, 1, Matter::kGold, 1.1}, olive{15, 1, Matter::kGold, 0.8}, dark{2, 4, Matter::kGold, 0.8}, cloth{15, 8, Matter::kCloth}, fold{8, 4, Matter::kCloth}, deep{14, 5, Matter::kCloth};
    add_throne(to, {pale, gold, olive, dark, cloth, fold, deep}, add_shell);
}

// A table of red wood. A line of ivory runs around its top, with blue stones in its corners, and within that a carved one.
void add_table(Modeller& to) {
    const Paint wood{2, 1, Matter::kVarnish, 0.96}, edge{1, 1, Matter::kVarnish}, apron{1, 25, Matter::kVarnish}, leg{3, 27, Matter::kVarnish}, groove{10, 4, Matter::kVarnish}, ivory{4, 2, Matter::kBone, 0.86}, stone{7, 5, Matter::kCrystal};
    constexpr double kTop = 10.4;
    for (const double y : {8.6, 29.2}) {
        for (const double x : {4.4, 27.6}) {
            to.tapered({x - 1.5, y - 1.5, x + 1.5, y + 1.5, 0}, {x - 1.1, y - 1.1, x + 1.1, y + 1.1, 2}, 0.5, leg);
            to.turned(x, y, {{1.1, 1.6}, {1.9, 3}, {1.6, 4}, {1.4, 6.4}, {2, 7.4}, {2, 8}}, leg);
        }
    }
    to.block({1.6, 6.6, 5.8}, {30.4, 30.8, 8.2}, 0.5, apron);
    to.block({0.3, 5.5, 7.6}, {31.7, 32, 9.4}, 0.9, edge);
    to.block({1.3, 6.5, 9}, {30.7, 31, kTop}, 0.6, wood);
    const auto at = [](double x, double row) { return Dot{x, 6.6 + (row - 1.4) * 1.075}; };
    const auto line = [&](std::initializer_list<Dot> dots) {
        Outline all;
        for (const Dot& dot : dots) all.push_back(at(dot.x, dot.y));
        return all;
    };
    to.cord(line({{4.2, 2.6}, {27.8, 2.6}, {28.4, 3.2}, {28.4, 21.8}, {27.8, 22.4}, {4.2, 22.4}, {3.6, 21.8}, {3.6, 3.2}}), kTop, 0.42, ivory);
    // The carved line goes around the stones in the corners.
    to.cord(line({{11, 4.8}, {21, 4.8}, {22.6, 5.6}, {23.4, 7.4}, {25, 8.4}, {26.2, 9.8}, {26.2, 15.2}, {25, 16.6}, {23.4, 17.6}, {22.6, 19.4}, {21, 20.2}, {11, 20.2}, {9.4, 19.4}, {8.6, 17.6}, {7, 16.6}, {5.8, 15.2}, {5.8, 9.8}, {7, 8.4}, {8.6, 7.4}, {9.4, 5.6}}),
            kTop, 0.36, groove);
    for (const double across : {-1.0, 1.0}) {
        for (const double down : {-1.0, 1.0}) {
            const auto near = [&](double x, double row) { return at(16 + across * x, 12.5 + down * row); };
            const Dot corner = near(10.4, 7.9), one = near(8.9, 7), other = near(9.6, 6.1), first = near(8.3, 8.2), last = near(10.9, 5.6);
            to.rod({{{first.x, first.y, kTop}, 0.3}, {{corner.x, corner.y, kTop + 0.1}, 0.62}, {{last.x, last.y, kTop}, 0.3}}, ivory);
            for (const Dot& stud : {one, other}) to.ball({stud.x, stud.y, kTop + 0.1}, {0.72, 0.72, 0.55}, stone);
        }
    }
}

void add_castle_basin(Modeller& to) { add_basin(to); }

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
