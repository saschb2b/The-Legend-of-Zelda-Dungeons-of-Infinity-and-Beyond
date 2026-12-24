// The temple below the water: two spirits of blue glaze that hold grey pearls, a throne with horns, a basin, and a merman between folds.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A skull with long horns, seen from the front
void add_horned_skull(Modeller& to, const Vector& at, double size, const SkullTones& tones, const Paint& horn, const Paint& eye) {
    for (const double side : {-1.0, 1.0}) {
        const auto place = [&](double x, double y, double z) { return at + Vector{side * x, y, z} * size; };
        to.rod({{place(0.6, -0.3, 0.4), 0.34 * size}, {place(1.24, -0.5, 0.5), 0.3 * size}, {place(1.66, -1, 0.56), 0.2 * size}, {place(1.6, -1.6, 0.6), 0.05 * size}}, horn);
    }
    add_skull(to, at, size, tones);
    for (const double side : {-1.0, 1.0}) to.ball(at + Vector{side * 0.4, 0.34, 1.02} * size, Vector{0.2, 0.17, 0.12} * size, eye);
}

// A spirit with pointed ears and a third eye on its brow. It has closed the other two.
void add_ghost(Modeller& to) {
    const Paint light{15, 3, Matter::kGlaze, 0.86}, mid{10, 3, Matter::kGlaze}, shade{8, 3, Matter::kGlaze}, dark{2, 3, Matter::kGlaze}, plum{11, 15, Matter::kCrystal},
        pearl{14, 24, Matter::kMarble}, stone{0, 0, Matter::kStone}, edge{13, 24, Matter::kStone, 0.8};
    add_plinth(to, stone, edge);
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 6.4, 14, 15}, 3.4}, {{16 + side * 10, 11.6, 18.6}, 2.6}, {{16 + side * 13, 9, 22.6}, 1.2}, {{16 + side * 14, 7.6, 25}, 0.3}}, shade);
    to.turned(16, 16.4, {{11, kPlinthHigh}, {12.4, 4.4}, {12.6, 8}, {11.8, 12}, {10, 16}, {7.4, 19.4}, {4.4, 21.6}, {1.8, 22.6}, {0.1, 22.8}}, mid);
    // Folds around its foot
    for (const double turn : {-1.1, -0.66, 0.66, 1.1}) {
        const auto at = [&](double far, double z) { return Vector{16 + std::sin(turn) * far, 16.4 + std::cos(turn) * far, z}; };
        to.rod({{at(11.6, 11.4), 0.5}, {at(12.5, 7.4), 0.9}, {at(12.2, 3.6), 1.1}}, shade);
    }
    for (const double side : {-1.0, 1.0}) {
        // Lids that hang over its eyes, and brows
        to.ball({16 + side * 4.4, 26, 12.4}, {3.1, 1.8, 2}, dark);
        to.ball({16 + side * 4.4, 26.8, 11.8}, {2.3, 1.4, 1.3}, plum);
        to.rod({{{16 + side * 8, 23.6, 13.6}, 0.6}, {{16 + side * 4.6, 25.7, 14.6}, 1.2}, {{16 + side * 1.2, 26.6, 13.2}, 0.7}}, light);
    }
    to.ball({16, 23.4, 17.4}, {2.7, 2, 2.4}, dark);
    to.ball({16, 24, 17.9}, {1.9, 1.6, 1.7}, plum);
    to.ball({15.5, 24.8, 19}, {0.6, 0.5, 0.5}, light);
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 11.6, 19, 10}, 1.8}, {{16 + side * 11.4, 26, 7}, 2.1}, {{16 + side * 7, 29.8, 5.8}, 2}, {{16 + side * 3.6, 30.6, 5.8}, 1.5}}, shade);
    to.ball({16, 30, 6.6}, {3.2, 2.6, 3.1}, pearl);
    for (const double side : {-1.0, 1.0}) {
        for (int i = 0; i < 3; i++) to.rod({{{16 + side * 4.6, 30.6, 4.6 + i * 1.5}, 0.8}, {{16 + side * 2.4, 32, 4.8 + i * 1.5}, 0.5}}, light);
    }
}

// The other one is round, and has a single eye that looks at whoever comes.
void add_eye(Modeller& to) {
    const Paint light{7, 3, Matter::kGlaze, 0.9}, mid{14, 2, Matter::kGlaze}, shade{5, 2, Matter::kGlaze}, dark{4, 2, Matter::kGlaze}, white{12, 12, Matter::kMarble, 0.8}, grey{15, 12, Matter::kMarble},
        plum{15, 14, Matter::kCrystal}, black{14, 15, Matter::kCrystal}, shine{14, 14, Matter::kCrystal}, stone{1, 2, Matter::kStone, 0.8}, edge{2, 4, Matter::kStone, 0.86};
    add_plinth(to, stone, edge);
    for (const double side : {-1.0, 1.0}) to.ball({16 + side * 8.4, 8.6, 11}, {4.6, 4.2, 4.6}, shade);
    to.ball({16, 16.6, 10}, {11.6, 10.8, 9.4}, mid);
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 10, 14, 10}, 2.4}, {{16 + side * 13, 18.4, 8}, 2.6}, {{16 + side * 12.2, 22.6, 6}, 2}}, shade);
        to.ball({16 + side * 11.6, 23.8, 7}, {2.4, 2.2, 2.4}, grey);
        to.ball({16 + side * 7.4, 27.2, 5.6}, {4, 3.6, 3.6}, shade);
        for (int i = -1; i < 2; i++) to.ball({16 + side * 7.4 + i * 2.1, 30 - std::abs(i) * 0.5, 5.2}, {1.3, 1.5, 1.4}, light);
    }
    // Its eye, turned up to the viewer, between two lids
    Modeller face = to.laid({16, 21.4, 16.4}, {0, 0.78, -0.62}, {0, 0.62, 0.78});
    face.plate(oval({0, -0.4}, 7, 5, 18), {0, -0.4}, -2, 0.6, 0.6, dark, 0.6);
    face.ball({0, 0, 0.4}, {5.7, 4.7, 3}, white);
    face.ball({0, 0.5, 2.3}, {2.7, 2.6, 1.3}, plum);
    face.ball({0, 0.7, 3.1}, {1.5, 1.6, 0.7}, black);
    face.ball({-1, -0.7, 3.5}, {0.8, 0.7, 0.4}, shine);
    face.rod({{{-7.2, 0.6, 1}, 0.9}, {{-4.8, -3.8, 2}, 1.5}, {{0, -5.4, 2.4}, 1.8}, {{4.8, -3.8, 2}, 1.5}, {{7.2, 0.6, 1}, 0.9}}, light);
    face.rod({{{-7, 1.4, 0.6}, 0.7}, {{-4.4, 4.1, 1.2}, 0.9}, {{0, 5.1, 1.3}, 0.9}, {{4.4, 4.1, 1.2}, 0.9}, {{7, 1.4, 0.6}, 0.7}}, shade);
}

void add_skull_back(Modeller& back, const ThroneTones& tones) {
    const Paint bone{14, 8, Matter::kBone, 0.8}, shade{14, 5, Matter::kBone}, black{15, 15, Matter::kStone, 0.8}, eye{13, 11, Matter::kCrystal};
    back.plate(softened(mirrored({{16, 20.6}, {7.4, 19}, {5.4, 9.6}, {7.4, 3.4}, {16, 1}}, 16), 1), {16, 10}, 2.2, 2.9, 0.4, tones.back, 0.6);
    for (const double side : {-1.0, 1.0}) {
        for (int i = 0; i < 3; i++) back.rod({{{16 + side * 3, 13.4 + i * 1.6, 3}, 0.5}, {{16 + side * (7.4 - i), 11.6 + i * 2.4, 3.8}, 0.7}, {{16 + side * (8.6 - i), 9 + i * 2.4, 3.2}, 0.3}}, tones.seam);
    }
    Modeller face = looking_up(back, {16, 5.4, 3.4});
    add_horned_skull(face, {0, 0, 0}, 4.4, {bone, shade, black}, tones.edge, eye);
}

void add_horned_throne(Modeller& to) {
    const Paint glaze{4, 2, Matter::kGlaze}, edge{4, 1, Matter::kGlaze, 0.86}, dark{2, 25, Matter::kGlaze}, night{0, 6, Matter::kCloth}, cushion{8, 20, Matter::kCloth, 0.76}, gem{14, 27, Matter::kCrystal};
    add_throne(to, {glaze, edge, dark, night, cushion, edge, gem}, add_skull_back);
}

void add_marble_basin(Modeller& to) { add_basin(to, Matter::kMarble); }

// Curtains of stone hang at both sides of him, and he holds them apart.
void add_merman(Modeller& to) {
    const Paint bone{13, 11, Matter::kBone, 0.92}, shade{12, 11, Matter::kBone}, black{15, 18, Matter::kStone, 0.8}, eye{13, 15, Matter::kCrystal}, light{3, 1, Matter::kGlaze, 0.84}, mid{1, 8, Matter::kGlaze},
        blue{5, 8, Matter::kGlaze}, thread{4, 9, Matter::kGlaze}, dark{0, 8, Matter::kGlaze};
    to.plate(rounded(4, 5, 28, 23, 2), {16, 14}, -0.4, 0.4, 0.2, dark);
    for (const double side : {-1.0, 1.0}) {
        for (int i = 4; i >= 0; i--) {
            const double x = 16 + side * (6.8 + i * 1.9), end = 22.4 - i * 0.5;
            to.rod({{{x, 5, 1}, 1.2}, {{x + side * 0.5, 13, 1.6}, 1.4}, {{x - side * 0.2, end, 1.2 + (i % 2) * 0.4}, 1.3}}, i % 2 ? mid : blue);
        }
    }
    // The cloth above, in bows
    for (const int i : {-2, 2, -1, 1, 0}) {
        const double x = 16 + i * 5.6;
        to.rod({{{x - 3, 4.4, 1}, 1}, {{x, 6.4, 2.2}, 2}, {{x + 3, 4.4, 1}, 1}}, i % 2 ? mid : light);
    }
    Modeller face = looking_up(to, {16, 12.8, 2});
    for (const double side : {-1.0, 1.0}) {
        // His arms, and three fingers around the folds
        face.rod({{{side * 3, 7, -0.6}, 1.2}, {{side * 8, 6.4, 0.6}, 1.3}, {{side * 11, 1.6, 1}, 1}}, shade);
        for (int i = 0; i < 3; i++) face.rod({{{side * 11, 1.6 - i * 0.7, 1}, 0.55}, {{side * (12.6 - i * 0.7), -1 - i * 0.3, 2}, 0.35}}, bone);
    }
    // A long jaw, and a beard of threads
    for (int i = -2; i < 3; i++) face.rod({{{i * 0.9, 5, 0.8}, 0.6}, {{i * 1.7, 9.6 - std::abs(i) * 1.2, 0.8}, 0.4}}, thread);
    add_horned_skull(face, {0, 0, 0}, 5, {bone, shade, black}, light, eye);
}

}  // namespace

// The first of its two decorations is a window (windows.h).
const FloorModels kTempleModels{{add_ghost, add_eye, add_horned_throne, add_marble_basin}, {nullptr, add_merman}};

}  // namespace beyond
