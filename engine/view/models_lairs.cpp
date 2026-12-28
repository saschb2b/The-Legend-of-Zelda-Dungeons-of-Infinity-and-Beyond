// The lairs of Lanmola and Moldorm: beasts in shells, a skull, split rock, a face with green eyes and gems below arches.
#include <cmath>

#include "view/all_around.h"
#include "view/knotted_roots.h"
#include "view/models.h"
#include "view/models_backs.h"
#include "view/models_parts.h"
#include "view/paint_box.h"
#include "view/sculpted.h"
#include "view/sculptures.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// It lies on its plinth and shows its teeth. Its shell has seven large plates.
void add_shelled(Modeller& to, Sculpture::Name carved) {
    if (Sculpture::show(carved, to)) return;
    const Paint light{8, 1, Matter::kStone, 0.9}, fill{8, 2, Matter::kStone}, seam{7, 1, Matter::kStone}, skin{6, 1, Matter::kStone}, black{6, 0, Matter::kStone, 0.8}, white{9, 19, Matter::kBone, 0.86}, grey{2, 1, Matter::kStone, 0.86},
        edge{2, 30, Matter::kStone, 0.9};
    add_plinth(to, grey, edge);
    add_under(to, {3.6, 6, 28.4, 31, 2}, {6, 7, 26, 20, 13}, 2, skin);
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_beast_back(on, {light, fill, seam});
    on.plate(softened({{4.4, 17}, {3.8, 9}, {4.8, 2.6}, {8, 0}, {24, 0}, {27.2, 2.6}, {28.2, 9}, {27.6, 17}}), {16, 8.6}, panel_back(), 1.2, 2.4, seam, 3.4);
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

void add_beast(Modeller& to) { add_shelled(to, Sculpture::kTortoise); }

void add_grey_beast(Modeller& to) { add_shelled(to, Sculpture::kGreyTortoise); }

void add_grey_boulder(Modeller& to) { add_boulder(to, {{8, 6, Matter::kSand, 0.84, 0.5}, {7, 6, Matter::kSand, 0.8, 0.5}, {3, 6, Matter::kSand, 0.8, 0.5}, {2, 13, Matter::kSand, 0.6}}); }

// It looks out of the wall below heavy brows: a flat broad head as that of a lizard, with small slanting eyes, above a wide open mouth.
void add_face(Modeller& to) {
    const Paint cream{15, 9, Matter::kStone, 1.3}, tan{8, 3, Matter::kStone, 1.08}, brown{3, 12, Matter::kStone, 1.08}, plum{10, 17, Matter::kStone}, black = painted(PaintBox::kBlack, Matter::kRough, 0.6), eye{6, 9, Matter::kCrystal}, shine{6, 7, Matter::kCrystal};
    Modeller face = looking_up(to, {16, 12, 0.95});
    // The dark behind its mouth. The lower jaw stands in it like the rim of a bowl, with a thin tongue, and folds of skin hang down beside it.
    face.plate(softened({{-14.6, -4}, {14.6, -4}, {15, 4}, {11.4, 10.4}, {-11.4, 10.4}, {-15, 4}}), {0, 2}, -0.6, 0.5, 0.6, black);
    const auto bowl = [](double less, double z, double thick) {
        const double side = 7.2 - less, foot = 8.9 - less;
        return std::vector<Modeller::Knot>{{{-side, 2.4, z}, thick}, {{-side, 5.8, z}, thick}, {{-side + 2, foot - 0.6, z}, thick}, {{-side + 3.8, foot, z}, thick},
                                           {{side - 3.8, foot, z}, thick}, {{side - 2, foot - 0.6, z}, thick}, {{side, 5.8, z}, thick}, {{side, 2.4, z}, thick}};
    };
    face.rod(bowl(0, 1, 1.5), plum);
    face.rod(bowl(0, 2, 0.95), brown);
    face.rod({{{-4.6, 3.2, 0.5}, 0.45}, {{-3.2, 4.6, 0.7}, 0.5}, {{-2.2, 5.3, 0.8}, 0.5}, {{2.2, 5.3, 0.8}, 0.5}, {{3.2, 4.6, 0.7}, 0.5}, {{4.6, 3.2, 0.5}, 0.45}}, plum);
    for (const double side : {-1.0, 1.0}) {
        face.rod({{{side * 12.2, 1, 0.8}, 1}, {{side * 12.2, 4.4, 1}, 1.2}, {{side * 11.4, 6.9, 1}, 1}, {{side * 9.6, 8.8, 0.8}, 0.7}}, brown);
        face.rod({{{side * 13.8, 0.6, 1.2}, 1.2}, {{side * 13.8, 4, 1.5}, 1.4}, {{side * 12.8, 6.8, 1.5}, 1.2}, {{side * 10.8, 9.1, 1.2}, 0.8}}, tan);
    }
    // Its ridges come down from the top of the wall, one to its nose and two around that.
    constexpr double kHalf = 15.4;
    const auto ridge = [](double y) { return 3.7 + 4 * std::exp(-(y + 11) / 2.4); };
    Sculpted head(face, [&](double x, double y) {
        const double aside = std::fabs(x), far = std::min(aside / (kHalf + 0.4), 1.0), above = std::clamp((-2 - y) / 5, 0.0, 1.0);
        double high = 1 + 2.4 * std::sqrt(1 - far * far * far * far);
        high += (1.1 * std::exp(-x * x / 1.7) + 0.9 * std::exp(-(aside - ridge(y)) * (aside - ridge(y)) / 1.4)) * above;
        high += 2 * swell(x, y + 2.4, 3.2, 2.6) + 0.9 * swell(aside, y - 2, 9, 1.2) - 1.2 * swell(aside - 9, y + 4.5, 3.4, 3.2) + 1.4 * swell(aside - 9, y + 4.5, 2, 1.7) - 0.7 * swell(aside - 3.3, y - 0.7, 0.9, 0.8);
        return high;
    });
    const auto lip = [](double x) { return 3.3 - 2.3 * std::pow(std::max(std::fabs(x) - 5, 0.0) / 9, 1.3); };
    head.body(kHalf, [&](double x) { return -11.4 + 4.4 * std::pow(std::fabs(x) / kHalf, 7); }, lip, tan);
    head.two_lines({{-14.6, lip(-14.6), 0.4}, {-11, lip(-11) - 0.1, 0.8}, {-7, lip(-7) - 0.05, 0.75}, {-3, lip(-3) + 0.1, 0.5}, {0, lip(0) + 0.2, 0.35}}, brown);
    head.two_lines({{-12.6, lip(-12.6) + 0.2, 0.2}, {-9.6, lip(-9.6) + 0.25, 0.4}, {-6.6, lip(-6.6) + 0.3, 0.2}}, plum, 0.2);
    head.two_worn_lines({{-ridge(-11), -11, 1.3}, {-ridge(-9.8), -9.8, 1}, {-ridge(-8), -8, 0.9}, {-ridge(-6), -6, 0.7}, {-ridge(-4), -4, 0.4}}, cream);
    head.two_lines({{-4.7, -11.2, 0.6}, {-3.6, -10.3, 0.6}, {-2.7, -9, 0.3}}, brown);
    head.worn_line({{0, -11.4, 1.5}, {0, -10, 0.9}, {0, -5.2, 0.9}, {0, -3.6, 2.6}, {0, -2.6, 2.2}, {0, -1.4, 0.9}, {0, 1.6, 0.8}}, cream);
    head.two_lines({{-3.9, 0, 0.5}, {-3.2, 0.7, 0.6}, {-2.5, 1.4, 0.4}}, plum);
    // Its eyes slant down to the nose, each in a dark hole.
    const Dot middle{-9, -4.5};
    const auto eye_of = [&](double part) {
        Strokes around;
        for (const Dot& dot : softened({{-11.5, -6.9}, {-9.9, -7}, {-6.6, -4.2}, {-6.3, -2.2}, {-9.7, -2.3}, {-11.4, -3.8}})) around.push_back({middle.x + (dot.x - middle.x) * part, middle.y + (dot.y - middle.y) * part, 0});
        around.push_back(around.front());
        return around;
    };
    head.two_insides(eye_of(1.42), middle, black, 0.12);
    head.two_insides(eye_of(1), middle, eye, 0.24);
    head.two_patches({-8.7, -4.8}, 0.8, 0.7, shine, 0.36);
}

// Wedges of stone around a gem, pale above and plum below, with dark joints and a dark ring, so that one sees the eye from the side, too
void add_gem_arch(Modeller& to) {
    const Paint light{1, 2, Matter::kStone, 0.80}, sand{8, 7, Matter::kStone, 0.90}, brown{3, 6, Matter::kStone, 0.92}, plum{5, 14, Matter::kStone}, black = painted(PaintBox::kBlack, Matter::kRough, 0.7),
        gem{15, 16, Matter::kCrystal}, shine{14, 13, Matter::kCrystal};
    const Dot middle{16, 15.6};
    const auto at = [&](double turn, double far) { return Dot{middle.x + std::sin(turn) * far * 1.16, middle.y - std::cos(turn) * far * 0.94}; };
    to.plate(oval(middle, 12.6, 10, 20), middle, 0, 0.6, 0.2, black);
    constexpr int kStones = 7;
    for (const int i : {3, 4, 2, 5, 1, 6, 0}) {
        constexpr double kStep = 6.2831853 / kStones, kHalf = kStep * 0.44;
        const double turn = i * kStep, far = i ? 11.6 : 13, out = i ? 2.4 : 3.4;
        const bool is_low = i >= 2 && i <= 5;
        const auto stone = [&](double less) {
            const double half = kHalf - less * 0.055;
            return Outline{at(turn - half, 7.2 + less), at(turn - half * 0.96, far - 0.6 - less), at(turn, far - less), at(turn + half * 0.96, far - 0.6 - less), at(turn + half, 7.2 + less)};
        };
        to.plate(stone(0), at(turn, 9.4), -2, out, 0.9, is_low ? (to.is_fine() ? brown : plum) : i ? sand : light, 0.3);
        if (is_low && to.is_fine()) to.plate(stone(0.8), at(turn, 9.4), out - 0.3, out + 0.35, 0.3, plum, 0.2);
    }
    to.turned(middle.x, middle.y, {{8.3, 0.4}, {8.1, 2.4}, {7.2, 2.9}, {6.2, 2}, {0.01, 1.8}}, black, 0.77);
    to.turned(middle.x, middle.y, {{6.2, 1.4}, {6.1, 2.8}, {4.4, 4.4}, {0.01, 4.6}}, gem, 0.75);
    to.ball({middle.x - 2.4, middle.y - 2.7, 4.1}, {2, 0.7, 0.5}, shine);
}

}  // namespace

const FloorModels kLanmolaModels{{add_beast, add_beast, add_basin, add_basin}, {add_face, add_gem_arch}};
const FloorModels kMoldormModels{{add_grey_beast, add_skull_slab, add_grey_boulder, add_pedestal}, {add_gem_arch, add_wet_roots}};

}  // namespace beyond
