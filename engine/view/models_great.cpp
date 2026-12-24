// The largest carvings of the fortress: two over the whole height of its walls, eight tiles wide, and a block with a red mask on it that stands
// beside the way of the last floor.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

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

void add_mask_block(Modeller& to) {
    const Paint pale{3, 2, Matter::kStone, 0.6}, stone{6, 2, Matter::kStone, 0.62}, shade{15, 2, Matter::kStone}, dark{1, 1, Matter::kStone}, red{15, 6, Matter::kGlaze}, deep{13, 5, Matter::kGlaze}, light{15, 8, Matter::kGlaze, 0.8},
        eye{11, 17, Matter::kCrystal};
    to.block({0.4, 4, 0}, {31.6, 32, 2.4}, 0.9, dark);
    to.block({1.8, 5.2, 2}, {30.2, 30.8, 8}, 0.9, shade);
    // Teeth of stone below its slab
    for (int i = 0; i < 9; i++) to.block({2.4 + i * 3.05, 30.2, 4.8 + i % 2}, {5 + i * 3.05, 31.4, 8.4}, 0.4, stone);
    to.block({0.8, 4.4, 7.8}, {31.2, 31.6, 11}, 1, stone);
    to.cord(rounded(3.2, 6.6, 28.8, 29.2, 1.4), 11, 0.5, pale);
    for (const double x : {5.6, 26.4}) {
        for (const double y : {9.0, 26.8}) to.ball({x, y, 11}, {1.6, 1.6, 1}, shade);
    }
    // It lies on its back: the mask of a horned head with a long jaw
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 5, 14.4, 11.6}, 2}, {{16 + side * 9, 14.8, 12.6}, 1.8}, {{16 + side * 11.6, 13, 13.6}, 1.2}, {{16 + side * 12.4, 9.8, 14}, 0.3}}, red);
    }
    to.plate(softened({{16, 6.4}, {21.4, 8.6}, {23.4, 14.6}, {22, 20}, {18.8, 23.4}, {18, 28.4}, {14, 28.4}, {13.2, 23.4}, {10, 20}, {8.6, 14.6}, {10.6, 8.6}}, 2), {16, 16}, 10.6, 13.4, 1.6, deep, 0.6);
    to.ball({16, 13, 12.6}, {5.6, 5.8, 3.4}, red);
    to.rod({{{16, 9, 15.6}, 0.7}, {{16, 14, 16.2}, 1}, {{16, 20, 14.8}, 0.8}, {{16, 25, 14}, 1}}, light);
    for (const double side : {-1.0, 1.0}) {
        to.ball({16 + side * 3.6, 19, 13.8}, {2.2, 1.5, 0.8}, dark);
        to.ball({16 + side * 3.4, 19.1, 14.5}, {1.4, 0.8, 0.6}, eye);
        to.rod({{{16 + side * 6.6, 16, 13.8}, 0.8}, {{16 + side * 3.6, 17, 15.2}, 1.1}, {{16 + side * 1, 19, 15.2}, 0.8}}, red);
        to.rod({{{16 + side * 1.8, 24.6, 13.8}, 0.6}, {{16 + side * 1.6, 28.6, 13.4}, 0.35}}, light);
    }
}

}  // namespace

Model find_great_mural_model(int style) { return style == 0 ? add_wings : style == 1 ? add_boar : nullptr; }
Model mask_block_model() { return add_mask_block; }

}  // namespace beyond
