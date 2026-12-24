// The lairs of Lanmola and Moldorm: beasts in shells, a skull, split rock, a face with green eyes and gems below arches.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"
#include "view/sculpted.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// It lies on its plinth and shows its teeth. Its shell has seven large plates.
void add_beast(Modeller& to) {
    const Paint light{8, 1, Matter::kStone, 0.9}, fill{8, 2, Matter::kStone}, seam{7, 1, Matter::kStone}, skin{6, 1, Matter::kStone}, black{6, 0, Matter::kStone, 0.8}, white{9, 19, Matter::kBone, 0.86}, grey{2, 1, Matter::kStone, 0.86},
        edge{2, 30, Matter::kStone, 0.9};
    add_plinth(to, grey, edge);
    to.tapered({3.6, 6, 28.4, 31, 2}, {6, 7, 26, 20, 13}, 2, skin);
    Modeller on = as_drawn(to);
    on.plate(softened({{4.4, 17}, {3.8, 9}, {4.8, 2.6}, {8, 0}, {24, 0}, {27.2, 2.6}, {28.2, 9}, {27.6, 17}}), {16, 8.6}, -7, 1.2, 2.4, seam, 3.4);
    // They stand on a dome.
    const auto add_scute = [&](const Outline& outline, const Dot& middle, double high) {
        const auto inner = [&](double part) {
            Outline smaller;
            for (const Dot& dot : outline) smaller.push_back({middle.x + (dot.x - middle.x) * part, middle.y + (dot.y - middle.y) * part});
            return smaller;
        };
        on.plate(softened(inner(1.07)), middle, high - 2, high, 0.7, light);
        on.plate(softened(inner(0.78)), middle, high - 0.4, high + 0.3, 0.3, fill, 0.4);
    };
    const Outline upper = {{5.9, 7}, {5.7, 3.2}, {8, 0.8}, {11.8, 0.8}, {11.9, 4.6}, {10.8, 7}}, lower = {{7.4, 14.9}, {5.8, 12.6}, {5.8, 8}, {10.8, 8}, {11.9, 10}, {11.6, 13}, {10.6, 14.9}};
    add_scute(upper, {8.8, 4}, 3);
    add_scute(flipped(upper, 16), {23.2, 4}, 3);
    add_scute({{12.9, 3.8}, {12.9, 0.4}, {19.1, 0.4}, {19.1, 3.8}}, {16, 2.1}, 3.6);
    add_scute(lower, {8.7, 11.4}, 3.4);
    add_scute(flipped(lower, 16), {23.3, 11.4}, 3.4);
    add_scute({{12.6, 15.4}, {12.2, 13}, {13.2, 10.9}, {18.8, 10.9}, {19.8, 13}, {19.4, 15.4}}, {16, 13.1}, 4.4);
    add_scute({{13.6, 10}, {11.9, 7.4}, {13.2, 4.7}, {18.8, 4.7}, {20.1, 7.4}, {18.4, 10}}, {16, 7.4}, 5);
    // The head below it: jaw, the dark between the teeth, cheeks, and a ridge that runs down to its nose
    on.plate(softened({{4, 29.6}, {3.4, 20}, {5.4, 16}, {26.6, 16}, {28.6, 20}, {28, 29.6}}), {16, 23}, -1.5, 3, 1.8, skin, 0.6);
    on.plate(softened({{7.4, 28}, {5.8, 25.4}, {6.6, 23}, {25.4, 23}, {26.2, 25.4}, {24.6, 28}}), {16, 25.6}, 2.6, 4, 0.4, black);
    on.plate(softened({{6.4, 24}, {5, 20}, {7, 16.4}, {13, 15.4}, {19, 15.4}, {25, 16.4}, {27, 20}, {25.6, 24}, {16, 24.8}}), {16, 20}, 2, 5, 1.4, seam, 0.6);
    add_two_plates(on, softened({{7.2, 18.2}, {11.8, 18}, {13.8, 21}, {13.2, 22.8}, {8.8, 22.8}, {7.2, 20.8}}), {10.4, 20.6}, 4.6, 5.8, 0.3, black);
    add_two_plates(on, softened({{8, 19}, {11.6, 19}, {13, 21.2}, {12.4, 22}, {9.4, 22}, {8, 20.6}}), {10.4, 20.6}, 5.6, 6.2, 0.3, white);
    add_two_rods(on, {{{5.4, 18.4, 4.6}, 0.8}, {{8.4, 17, 6}, 1.1}, {{11.8, 17.6, 6.6}, 1.2}, {{14, 20, 6.6}, 0.9}}, seam);
    on.plate(softened({{13, 23.8}, {13.6, 19}, {13.2, 16.4}, {18.8, 16.4}, {18.4, 19}, {19, 23.8}}), {16, 20.4}, 5, 7, 0.9, fill, 0.6);
    on.plate(softened({{14, 21.4}, {14.2, 18.8}, {17.8, 18.8}, {18, 21.4}}), {16, 20}, 7, 7.8, 0.5, light);
    add_two_rods(on, {{{5.4, 19.4, 4.4}, 0.5}, {{6.2, 22, 5}, 0.7}, {{7.6, 24, 4.6}, 0.5}}, light);
    // Four long teeth, and the lip that they stand over
    for (const double x : {8.2, 13.3, 18.7, 23.8}) on.plate({{x - 1.7, 24.5}, {x + 1.7, 24.5}, {x + 0.5, 28}, {x - 0.5, 28}}, {x, 25.6}, 3.6, 5.2, 0.5, white);
    add_two_rods(on, {{{6.8, 23.6, 4.4}, 0.4}, {{7.2, 24.6, 4.8}, 0.55}}, white);
    on.rod({{{7, 28.6, 3}, 0.8}, {{16, 29.1, 3.8}, 0.9}, {{25, 28.6, 3}, 0.8}}, skin);
}

void add_grey_boulder(Modeller& to) { add_boulder(to, {{8, 6, Matter::kSand, 0.84, 0.5}, {7, 6, Matter::kSand, 0.8, 0.5}, {3, 6, Matter::kSand, 0.8, 0.5}, {2, 13, Matter::kSand, 0.6}}); }

// It looks out of the wall below heavy brows.
void add_face(Modeller& to) {
    const Paint cream{15, 9, Matter::kStone}, tan{8, 3, Matter::kStone, 0.8}, brown{3, 12, Matter::kStone}, plum{10, 17, Matter::kStone}, black{10, 16, Matter::kStone, 0.34}, eye{6, 9, Matter::kCrystal}, shine{6, 7, Matter::kCrystal};
    Modeller face = looking_up(to, {16, 12, 0.95});
    // Its throat lies in the dark. The jaw goes around that, and folds of skin hang down beside it.
    face.plate(softened({{-14, -4}, {14, -4}, {14.4, 4}, {9.6, 10.6}, {-9.6, 10.6}, {-14.4, 4}}), {0, 2}, -0.6, 0.6, 0.8, black);
    face.rod({{{-8.6, 3.6, 1}, 1.5}, {{-7.4, 7.4, 1.4}, 1.8}, {{-3.6, 9.6, 1.4}, 1.9}, {{3.6, 9.6, 1.4}, 1.9}, {{7.4, 7.4, 1.4}, 1.8}, {{8.6, 3.6, 1}, 1.5}}, plum);
    face.rod({{{-7.6, 6.2, 2.2}, 0.6}, {{-3.6, 8.6, 2.7}, 1}, {{3.6, 8.6, 2.7}, 1}, {{7.6, 6.2, 2.2}, 0.6}}, brown);
    face.rod({{{-4.6, 5.6, 1}, 0.9}, {{-2.4, 6.7, 1.4}, 1}, {{2.4, 6.7, 1.4}, 1}, {{4.6, 5.6, 1}, 0.9}}, plum);
    for (const double side : {-1.0, 1.0}) face.rod({{{side * 13.6, 0.4, 1}, 1.2}, {{side * 14, 3.6, 1.4}, 1.5}, {{side * 13, 7, 1.4}, 1.4}, {{side * 10.4, 10, 1}, 1}}, tan);
    // A broad flat head with a calm mouth from one side to the other. Ridges come down from the top of the wall to its nose.
    constexpr double kHalf = 15.2;
    const auto ridge = [](double y) { return 4.2 - (y + 11) * -0.14; };
    Sculpted head(face, [&](double x, double y) {
        const double aside = std::fabs(x), far = std::min(aside / (kHalf + 0.4), 1.0), above = std::clamp((-2 - y) / 5, 0.0, 1.0);
        double high = 1 + 2.4 * std::sqrt(1 - far * far * far * far);
        high += (1.1 * std::exp(-x * x / 1.7) + 0.9 * std::exp(-(aside - ridge(y)) * (aside - ridge(y)) / 1.4)) * above;
        high += 2.2 * swell(x, y + 1.4, 3.4, 2.7) + 0.9 * swell(aside, y - 3.4, 9, 1.2) - 1.3 * swell(aside - 9, y + 4.4, 2.8, 3.6) - 0.8 * swell(aside - 3.7, y - 0.9, 0.9, 0.8);
        return high;
    });
    const auto lip = [](double x) { return std::fabs(x) < 13 ? 4.7 - 3.3 * std::pow(std::fabs(x) / 13, 1.4) : 1.4 - (std::fabs(x) - 13) * 1.7; };
    head.body(kHalf, [&](double x) { return -11.4 + 2.8 * std::pow(std::fabs(x) / kHalf, 4); }, lip, tan);
    head.two_lines({{-12.6, lip(-12.6) - 0.6, 0.3}, {-9, lip(-9) - 0.7, 0.7}, {-5, lip(-5) - 0.8, 0.8}, {0, lip(0) - 0.7, 0.6}}, brown);
    head.two_worn_lines({{-6.4, -11, 0.7}, {-5.6, -8, 0.8}, {-5, -5, 0.7}, {-4.4, -2.6, 0.3}}, cream);
    head.two_lines({{-3.4, -11.2, 0.7}, {-2.6, -8.8, 0.7}, {-2.2, -6.4, 0.3}}, brown);
    head.worn_line({{0, -11.4, 1.1}, {0, -7, 0.9}, {0, -4, 1.2}, {0, -2.4, 2.4}, {0, -1, 2.2}, {0, 0.8, 1.1}, {0, 3.6, 0.7}}, cream);
    head.two_patches({-3.7, 0.9}, 0.8, 0.7, plum);
    // Its eyes stand steep, their outer ends up.
    head.two_patches({-9, -4.4}, 2.9, 4.3, black, 0.2, -0.42);
    for (const double side : {-1.0, 1.0}) {
        const Outline steep{{-1.6, 1.4}, {-1.9, -1.2}, {-0.6, -3}, {1.2, -2.6}, {1.9, 0.6}, {1.2, 2.8}, {-0.4, 2.8}};
        Outline around;
        for (const Dot& dot : steep) around.push_back({dot.x * std::cos(0.42) - dot.y * std::sin(0.42) + 9, dot.x * std::sin(0.42) + dot.y * std::cos(0.42) - 4.4});
        face.plate(softened(side > 0 ? around : flipped(around, 0)), {side * 9, -4.4}, 1.6, 3.8, 1.2, eye, 0.6);
        face.ball({side * 8.8, -5, 4.2}, {0.6, 1.1, 0.5}, shine);
    }
}

// Wedges of stone around a gem
void add_gem_arch(Modeller& to) {
    const Paint light{1, 2, Matter::kStone, 0.78}, mid{12, 7, Matter::kStone, 0.96}, shade{1, 6, Matter::kStone}, dark{3, 14, Matter::kStone}, black{0, 9, Matter::kStone, 0.7},
        gem{15, 16, Matter::kCrystal}, shine{14, 13, Matter::kCrystal};
    const Dot middle{16, 15.6};
    const auto at = [&](double turn, double far) { return Dot{middle.x + std::sin(turn) * far * 1.16, middle.y - std::cos(turn) * far * 0.94}; };
    to.plate(oval(middle, 9, 6.8, 18), middle, 0, 0.6, 0.2, black);
    constexpr int kStones = 7;
    for (const int i : {3, 4, 2, 5, 1, 6, 0}) {
        constexpr double kStep = 6.2831853 / kStones, kHalf = kStep * 0.47;
        const double turn = i * kStep, far = i ? 11.6 : 13;
        const Outline stone = {at(turn - kHalf, 7), at(turn - kHalf * 0.96, far - 0.6), at(turn, far), at(turn + kHalf * 0.96, far - 0.6), at(turn + kHalf, 7)};
        to.plate(stone, at(turn, 9.4), -2, i ? 2.4 : 3.4, 0.9, i == 0 ? light : i == 1 || i == 6 ? mid : i == 2 || i == 5 ? shade : dark, 0.3);
    }
    to.cord(oval(middle, 7.2, 5.4, 20), 1.6, 0.8, shade);
    to.ball({middle.x, middle.y, 1}, {6.4, 4.7, 3.4}, gem);
    to.ball({middle.x - 2, middle.y - 1.9, 3.6}, {1.8, 0.9, 0.6}, shine);
}

}  // namespace

const FloorModels kLanmolaModels{{add_beast, add_beast, add_basin, add_basin}, {add_face, add_gem_arch}};
const FloorModels kMoldormModels{{add_beast, add_skull_slab, add_grey_boulder, add_pedestal}, {add_gem_arch, add_drops}};

}  // namespace beyond
