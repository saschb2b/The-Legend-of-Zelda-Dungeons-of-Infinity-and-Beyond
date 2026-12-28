// The largest carvings of the fortress: two over the whole height of its walls, eight tiles wide, and a block with a red mask on it that stands
// beside the way of the last floor.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"
#include "view/paint_box.h"
#include "view/sculptures.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kWide = 64, kMiddle = kWide / 2;

// Three large stones over the whole width, and two on each other below their ends
void add_gate(Modeller& to, const Paint& beam, const Paint& post, const Paint& back) {
    to.block({1.4, 1.4, -2}, {kWide - 1.4, 24, 0.8}, 0.6, back);
    for (const double side : {-1.0, 1.0}) {
        const double x = kMiddle + side * 28.4;
        to.block({x - 3.3, 15.6, -1}, {x + 3.3, 23.8, 2.6}, 0.9, post);
        to.block({x - 3.1, 7, -1}, {x + 3.1, 15.8, 2.2}, 0.9, post);
    }
    to.block({0.4, 0, -1}, {21.8, 4, 3.4}, 1.1, beam);
    to.block({42.2, 0, -1}, {kWide - 0.4, 4, 3.4}, 1.1, beam);
    to.block({21.6, -0.4, -1}, {42.4, 4.4, 4}, 1.1, beam);
}

// An oval that leans aside by so much
Outline leaning(const Dot& middle, double wide, double tall, double turn, int dots) {
    Outline outline = oval({0, 0}, wide, tall, dots);
    for (Dot& dot : outline) dot = {middle.x + dot.x * std::cos(turn) - dot.y * std::sin(turn), middle.y + dot.x * std::sin(turn) + dot.y * std::cos(turn)};
    return outline;
}

// The outline of a feather from its round end to its tip
Outline feather(const Dot& from, const Dot& tip, double wide) {
    const double far = std::hypot(tip.x - from.x, tip.y - from.y), x = (tip.x - from.x) / far, y = (tip.y - from.y) / far;
    Outline outline;
    for (const Dot& dot : {Dot{0, -0.5}, Dot{0.3, -1}, Dot{0.62, -0.86}, Dot{1, 0}, Dot{0.62, 0.86}, Dot{0.3, 1}, Dot{0, 0.5}}) {
        outline.push_back({from.x + x * dot.x * far - y * dot.y * wide, from.y + y * dot.x * far + x * dot.y * wide});
    }
    return softened(outline, 2);
}

// Three triangles of green glass in a frame of stone, between wings that have red stones for feathers
void add_wings(Modeller& to) {
    const Paint pale{1, 0, Matter::kStone, 0.72}, stone{2, 0, Matter::kStone}, shade{6, 3, Matter::kStone}, dark{6, 5, Matter::kStone}, black{18, 3, Matter::kStone}, red{10, 12, Matter::kCrystal, 0.8},
        glass{30, 12, Matter::kCrystal, 0.9}, deep{28, 14, Matter::kCrystal, 0.9};
    add_gate(to, stone, shade, dark);
    struct Feather {
        Dot from, tip;
    };
    for (const double side : {-1.0, 1.0}) {
        const auto on = [side](const Dot& dot) { return Dot{side < 0 ? dot.x : kWide - dot.x, dot.y}; };
        // The lowest ones lie over those above them.
        for (const Feather& one : {Feather{{25, 17}, {17.4, 4.6}}, Feather{{20.6, 19}, {8.6, 8}}, Feather{{17, 22}, {4.2, 15.6}}}) {
            const Dot from = on(one.from), tip = on(one.tip), middle{(from.x + tip.x) / 2, (from.y + tip.y) / 2};
            const auto inside = [&](double much) { return Dot{middle.x + (tip.x - middle.x) * much, middle.y + (tip.y - middle.y) * much}; };
            to.plate(feather(from, tip, 3.6), middle, 0.4, 3.2, 1, stone);
            to.cord(feather(from, inside(0.94), 3.3), 3, 0.55, pale);
            to.plate(feather(inside(-0.7), inside(0.74), 2.1), inside(0.02), 2.8, 4.4, 1, red, 0.6);
        }
    }
    const auto triangle = [](double x, double top, double half, double tall) { return Outline{{x, top}, {x + half, top + tall}, {x - half, top + tall}}; };
    to.plate(triangle(kMiddle, 2.6, 20.6, 20), {kMiddle, 16}, 0, 4, 0.9, stone);
    to.plate(triangle(kMiddle, 6.4, 15.6, 14.8), {kMiddle, 16}, 3.8, 4.1, 0.1, black);
    to.cord(triangle(kMiddle, 5.2, 17.2, 16.6), 4.2, 0.8, pale);
    for (const double x : {kMiddle - 7.3, kMiddle + 7.3}) to.plate(triangle(x, 14.2, 7, 6.6), {x, 18.6}, 4, 5.6, 1, deep, 0.4);
    to.plate(triangle(kMiddle, 7.4, 7, 6.6), {kMiddle, 11.8}, 4, 5.6, 1, glass, 0.4);
}

// The face of a boar, with small eyes, a broad snout and tusks. Its ears hang from the stones above it.
void add_boar(Modeller& to) {
    if (Sculpture::show(Sculpture::kBoar, to)) return;
    const Paint pale{0, 0, Matter::kStone, 0.72}, stone{3, 0, Matter::kStone}, shade{13, 5, Matter::kStone}, dark{3, 9, Matter::kStone}, black{12, 7, Matter::kStone}, bright{22, 13, Matter::kStone, 0.8},
        red{18, 13, Matter::kStone, 0.9}, deep{15, 13, Matter::kStone}, fold{13, 13, Matter::kStone}, eye{22, 13, Matter::kCrystal}, tusk{30, 13, Matter::kBone, 0.86};
    add_gate(to, stone, shade, dark);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [side](double from_middle) { return kMiddle + side * from_middle; };
        const auto plate = [&](Outline outline, const Dot& middle, double from, double until, double round, const Paint& paint, double bulge) {
            for (Dot& dot : outline) dot.x = x(dot.x);
            to.plate(side < 0 ? Outline(outline.rbegin(), outline.rend()) : outline, {x(middle.x), middle.y}, from, until, round, paint, bulge);
        };
        // Its cheeks in heavy folds, from the ears down to the jaw
        to.ball({x(18.6), 15.4, 0}, {6.6, 9, 4.6}, deep);
        to.rod({{{x(15), 7.4, 3}, 1.6}, {{x(20.6), 11.6, 4.2}, 2.2}, {{x(21.4), 17.4, 4}, 2.2}, {{x(18), 22, 3}, 1.7}}, red);
        to.rod({{{x(17), 9.4, 4.2}, 0.6}, {{x(17.4), 15, 4.8}, 0.9}, {{x(14.6), 21.4, 4.4}, 0.8}}, fold);
        to.ball({x(9.4), 14.6, 1.4}, {8, 7.4, 5}, red);
        // Below its brow the eye lies in the dark.
        plate({{5.4, 11.6}, {14.8, 7.8}, {14.4, 11.6}, {8, 14.4}}, {10.6, 11.4}, 4, 6, 0.4, black, 0);
        to.ball({x(10), 10.9, 5.6}, {3.4, 1.5, 1}, stone);
        to.ball({x(9.2), 11.1, 6.4}, {1.5, 1.3, 0.6}, eye);
        to.rod({{{x(17.6), 5.4, 3.4}, 1.2}, {{x(12), 7, 6.4}, 1.8}, {{x(4.6), 10.4, 7.2}, 1.9}}, bright);
        plate(softened({{16.4, 1.6}, {27.6, 0.6}, {30.6, 4}, {28.6, 11.4}, {21, 7.4}}, 1), {24.4, 5}, 2.4, 5.2, 1.2, stone, 0.5);
        plate(softened({{19.6, 3}, {26.8, 2.4}, {28.8, 4.8}, {27.6, 9.4}, {22.2, 6.6}}, 1), {25, 5}, 5, 5.6, 0.3, dark, 0);
    }
    // Two heavy wrinkles between its brow and its nose
    const auto wedge = [&](double top, double foot, double wide, double narrow, double from, double until, const Paint& paint) {
        to.plate(softened({{kMiddle - wide, top}, {kMiddle + wide, top}, {kMiddle + narrow, foot}, {kMiddle - narrow, foot}}, 1), {kMiddle, (top + foot) / 2}, from, until, 1.4, paint, 0.4);
    };
    wedge(0.6, 8, 8, 5.4, 2, 6, stone);
    wedge(5.6, 11.6, 5.8, 4.4, 3, 7.4, pale);
    wedge(9.6, 15, 4.8, 5, 4, 8.6, stone);
    to.block({kMiddle - 7, 21, 1}, {kMiddle + 7, 24, 5}, 1, black);
    Modeller snout = looking_up(to, {kMiddle, 17, 4});
    snout.plate(oval({0, 0}, 8.4, 6, 24), {0, 0}, -3, 5, 1.8, stone);
    snout.cord(oval({0, 0}, 7, 4.8, 24), 4.8, 1.1, pale);
    for (const double side : {-1.0, 1.0}) snout.plate(leaning({side * 3, 0.6}, 1.7, 2.5, side * 0.35, 12), {side * 3, 0.6}, 4.6, 5.2, 0.2, black);
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{kMiddle + side * 8.4, 23, 5}, 1.7}, {{kMiddle + side * 11.6, 21, 7.6}, 1.8}, {{kMiddle + side * 13.6, 16.4, 8.4}, 1.1}, {{kMiddle + side * 13.4, 12.8, 8.2}, 0.25}}, tusk);
    }
}

// A pale slab with a square inlay in each corner, and the mask of a devil that lies in a dark hollow of it: a high dome, two horns, eyes that glow
// under pale brows, and a chin with two points.
void add_mask_block(Modeller& to) {
    const Paint pale{4, 27, Matter::kStone, 1.3}, stone{9, 24, Matter::kStone, 1.1}, shade{5, 16, Matter::kStone}, dark{1, 18, Matter::kStone, 0.9}, black{0, 12, Matter::kStone, 0.9},
        red = painted(PaintBox::kCarmine, Matter::kGlaze, 1.2), deep = painted(PaintBox::kCarmine, Matter::kGlaze, 0.55), rose = painted(PaintBox::kCoral, Matter::kGlaze, 1.2),
        pink = painted(PaintBox::kBlush, Matter::kGlaze, 1.2),
        eye{11, 17, Matter::kCrystal, 1.5};
    constexpr double kAxis = 16;
    const auto both = [](const auto& add) {
        for (const double side : {-1.0, 1.0}) add([side](double from_axis) { return kAxis + side * from_axis; }, side);
    };
    to.block({0.4, 4, 0}, {31.6, 32, 2.4}, 0.9, black);
    to.block({1.6, 5, 2}, {30.4, 31, 8}, 0.9, dark);
    // Teeth of stone below its slab
    for (int i = 0; i < 9; i++) to.block({2.2 + i * 3.1, 30.2, 4.6 + i % 2}, {4.7 + i * 3.1, 31.4, 8.4}, 0.4, shade);
    to.block({0.8, 4.4, 7.8}, {31.2, 31.6, 10.6}, 0.9, dark);
    to.block({2.4, 5.8, 9.6}, {29.6, 30.6, 11.2}, 0.6, pale);
    for (const double x : {6.4, 25.6}) {
        for (const double y : {9.4, 26.4}) {
            to.block({x - 2.7, y - 2.5, 11}, {x + 2.7, y + 2.5, 11.35}, 0.3, shade);
            to.block({x - 1.9, y - 1.7, 11.1}, {x + 1.9, y + 1.7, 11.9}, 0.4, stone);
            to.block({x - 0.6, y - 0.5, 11.8}, {x + 0.6, y + 0.5, 12}, 0.1, black);
        }
    }
    // The hollow, as wide as the mask and its horns
    both([&](const auto& x, double side) {
        const Outline horn = softened({{8, 11}, {14.2, 7.6}, {14.4, 11.4}, {10.6, 17.4}, {6, 18}}, 1);
        Outline outline;
        for (const Dot& dot : horn) outline.push_back({x(dot.x), dot.y});
        to.plate(side > 0 ? outline : Outline(outline.rbegin(), outline.rend()), {x(10.4), 12.8}, 10.9, 11.3, 0.2, black);
    });
    to.plate(softened({{11.4, 5}, {20.6, 5}, {24.6, 9}, {25, 20}, {21.6, 26}, {20.8, 30}, {11.2, 30}, {10.4, 26}, {7, 20}, {7.4, 9}}, 1), {kAxis, 16}, 10.9, 11.4, 0.2, black);
    both([&](const auto& x, double) {
        to.rod({{{x(5.4), 15.2, 12.6}, 2.4}, {{x(8.4), 14.4, 13.4}, 2.1}, {{x(11), 12.6, 14.2}, 1.5}, {{x(13.2), 10, 15}, 0.5}}, red);
        to.rod({{{x(7.4), 13.4, 15}, 0.5}, {{x(9.4), 12.6, 15.2}, 0.75}, {{x(10.6), 11.8, 15.3}, 0.4}}, rose);
        to.rod({{{x(11.6), 11.8, 14.8}, 1.1}, {{x(13.3), 9.8, 15.2}, 0.6}}, pink);
    });
    // Its face, which gets narrow towards the chin, and the dome over it
    to.plate(softened({{10, 14}, {22, 14}, {23, 18.6}, {21.8, 22}, {19.4, 24.4}, {19.2, 29}, {17, 27.2}, {15, 27.2}, {12.8, 29}, {12.6, 24.4}, {10.2, 22}, {9, 18.6}}, 1), {kAxis, 20}, 10.6, 13.6, 1.4, deep, 0.6);
    to.ball({kAxis, 12.6, 11.4}, {7, 7.8, 4.6}, deep);
    to.ball({kAxis, 12.6, 12}, {5.9, 6.9, 4.7}, red);
    to.ball({kAxis, 12.4, 13.4}, {3.6, 5.2, 3.7}, rose);
    to.ball({kAxis, 13.2, 15}, {1.7, 3.6, 2.2}, pink);
    both([&](const auto& x, double) {
        to.rod({{{x(6), 20, 13.3}, 1.4}, {{x(2.6), 21.8, 13.6}, 1.2}}, black);
        to.rod({{{x(5.6), 20, 14.3}, 0.7}, {{x(4), 20.7, 14.7}, 1}, {{x(2.6), 21.5, 14.4}, 0.5}}, eye);
        // Brows that meet over its nose, cheeks, and the points of the chin
        to.rod({{{x(6.7), 17.8, 13.6}, 1}, {{x(4), 17.8, 15}, 1.3}, {{x(1), 19.2, 15.2}, 0.9}}, rose);
        to.rod({{{x(5.2), 17.1, 15.6}, 0.25}, {{x(3.8), 17.2, 16.1}, 0.45}, {{x(2.6), 17.8, 16}, 0.25}}, pink);
        to.rod({{{x(6.4), 21.8, 13}, 0.9}, {{x(4.2), 23.8, 13.8}, 1.2}, {{x(2.6), 26, 13.8}, 1}, {{x(2.9), 28.8, 13}, 0.5}}, red);
        to.rod({{{x(5), 22.6, 14.2}, 0.25}, {{x(3.8), 23.8, 14.9}, 0.5}, {{x(3), 25, 14.7}, 0.25}}, rose);
    });
    to.rod({{{kAxis, 18.8, 14.8}, 0.9}, {{kAxis, 22.4, 15.4}, 1.5}, {{kAxis, 24.6, 14.4}, 1}}, rose);
    to.ball({kAxis, 25.4, 14.2}, {1.4, 0.8, 0.6}, pink);
}

}  // namespace

Model find_great_mural_model(int style) { return style == 0 ? add_wings : style == 1 ? add_boar : nullptr; }
Model mask_block_model() { return add_mask_block; }

}  // namespace beyond
