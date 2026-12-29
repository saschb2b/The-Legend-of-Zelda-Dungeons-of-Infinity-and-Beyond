// The fortress: a sorcerer, a knight with horns, a demon, hands that hold an orb, and two faces with red eyes.
#include <algorithm>
#include <cmath>
#include <vector>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_backs.h"
#include "view/models_parts.h"
#include "view/paint_box.h"
#include "view/sculpted.h"
#include "view/sculptures.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A sorcerer in a wide robe, with a white head and an angry face, who raises his burning hands
void add_wizard(Modeller& to) {
    const Paint white{14, 1, Matter::kStone, 0.92}, grey{12, 1, Matter::kStone}, robe{8, 10, Matter::kCloth}, night{4, 0, Matter::kCloth}, amber{4, 1, Matter::kStone}, fire{7, 8, Matter::kStone}, red{5, 2, Matter::kStone},
        wine{8, 26, Matter::kCloth}, plate{2, 24, Matter::kStone, 0.86}, edge{1, 30, Matter::kStone, 0.86};
    add_plinth(to, plate, edge);
    if (Sculpture::show(Sculpture::kWizard, to)) return;
    add_under(to, {4, 7, 28, 29, 2.6}, {6, 6.4, 26, 20, 12}, 2.4, night);
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_wizard_back(on, {grey, robe, night}, white, fire);
    on.plate(softened(mirrored({{8.6, 29}, {5.4, 26.6}, {4.4, 22}, {5, 16}, {7, 10}, {10, 6}}, 16)), {16, 18}, -1.8, 1.6, 1.6, night, 2.2);
    // Red shoes below the hems of his robe, which open in front of a pale strip
    add_two_balls(on, {10.4, 27.2, 2}, {2.3, 1.7, 1.7}, red);
    add_two_rods(on, {{{10.8, 14.6, 3.6}, 0.9}, {{10.5, 19.6, 4.4}, 1.8}, {{11.2, 24.8, 3}, 0.7}}, robe);
    add_two_rods(on, {{{10.6, 16, 6}, 0.3}, {{10, 18.8, 6.2}, 0.65}, {{10.4, 21.6, 5.6}, 0.3}}, grey);
    add_two_rods(on, {{{7.2, 21, 3}, 0.4}, {{8.8, 23.2, 4.2}, 0.6}, {{10.4, 25.6, 3.8}, 0.75}}, fire);
    on.plate(softened({{14.6, 17}, {17.4, 17}, {17.8, 21.6}, {19.2, 26}, {12.8, 26}, {14.2, 21.6}}), {16, 21.6}, 2, 5.2, 0.8, grey, 0.6);
    on.plate(softened({{15, 21.4}, {17, 21.4}, {18.2, 24.8}, {13.8, 24.8}}), {16, 23.4}, 5.2, 6.2, 0.5, white);
    add_two_rods(on, {{{13.5, 17.4, 4.8}, 0.45}, {{13.2, 21.6, 5.4}, 0.6}, {{10.4, 25.6, 3.9}, 0.65}}, fire);
    // His sleeves hang down from his wrists, wide open at their ends, with a red hem all along
    add_two_plates(on, softened({{8, 8.4}, {11.2, 12.4}, {11, 17.4}, {8.6, 21.8}, {3, 21.4}, {4.4, 15.4}, {6.2, 10}}), {7.4, 16}, 1.2, 4.4, 1.2, robe, 1.4);
    add_two_plates(on, softened({{4.2, 20.9}, {5.2, 18.6}, {8.6, 18.6}, {7.8, 21.1}}), {6.4, 19.9}, 4, 5.1, 0.3, night);
    add_two_rods(on, {{{8.3, 10.6, 5}, 0.35}, {{7.4, 13.8, 5.7}, 0.8}, {{6.4, 17.6, 5}, 0.3}}, grey);
    add_two_rods(on, {{{7.4, 8.8, 3}, 0.4}, {{5.2, 13.8, 4}, 0.65}, {{3.4, 20.8, 3.8}, 0.65}}, fire);
    add_two_rods(on, {{{12.4, 13.4, 4.8}, 0.4}, {{13.6, 15, 5.4}, 0.55}, {{14.6, 16.8, 5.4}, 0.4}}, red);
    on.rod({{{14.8, 14, 5}, 0.4}, {{16, 15.4, 5.6}, 0.55}, {{17.2, 14, 5}, 0.4}}, red);
    // His head: a white crown whose brows hang low on both sides, deep shade below them, and an amber face with white eyes that runs down to a point
    on.plate(softened(mirrored({{13, 13}, {9.8, 9.6}, {9.5, 5}, {11.2, 2}, {14, 0.4}}, 16)), {16, 6}, 0, 4.2, 1.6, night, 1);
    add_two_rods(on, {{{10.2, 4.6, 4.4}, 0.35}, {{10.4, 6.8, 5}, 0.6}, {{11.4, 8.4, 5.2}, 0.7}}, amber);
    on.plate(softened(mirrored({{15, 12.2}, {12.4, 10.4}, {10.7, 8.6}, {11.2, 7.5}, {13.6, 8}}, 16)), {16, 9}, 3, 5.6, 0.9, amber, 0.8);
    on.ball({16, 2.9, 4}, {5.3, 2.9, 3.6}, white);
    add_two_rods(on, {{{11, 3.9, 5.2}, 0.55}, {{12.4, 5.9, 6.4}, 1.1}, {{14.8, 5.1, 7.2}, 0.6}}, grey);
    on.plate(softened({{14.8, 9.8}, {17.2, 9.8}, {17, 11.2}, {16, 11.9}, {15, 11.2}}), {16, 10.6}, 5.6, 6.7, 0.3, fire);
    on.rod({{{16, 7.4, 5.8}, 0.4}, {{16, 9.1, 7}, 0.65}}, amber);
    add_two_rods(on, {{{13.2, 8.4, 6}, 0.3}, {{14.7, 9, 6.6}, 0.5}}, white);
    add_two_rods(on, {{{9.6, 8, 4.6}, 0.35}, {{10.6, 9.9, 5.4}, 0.7}, {{10, 11.8, 4.8}, 0.35}}, white);
    add_two_rods(on, {{{13, 12, 5.4}, 0.35}, {{14, 13, 5.6}, 0.5}, {{14.6, 14, 5.4}, 0.25}}, white);
    // His hands: three long fingers that end in flames
    add_two_rods(on, {{{5, 12.6, 1.4}, 1}, {{4.4, 10.6, 2}, 1.3}, {{4.2, 8.4, 2.4}, 1.9}}, wine);
    add_two_balls(on, {4.1, 8, 2.6}, {2.4, 2.2, 1.5}, red);
    add_two_rods(on, {{{2.8, 8, 3}, 1}, {{1.5, 5.8, 3.4}, 0.95}, {{1.3, 3.2, 3}, 0.35}}, red);
    add_two_rods(on, {{{4, 7, 3.4}, 1}, {{4.6, 4.2, 4}, 0.95}, {{4.1, 1, 3.2}, 0.3}}, red);
    add_two_rods(on, {{{5.2, 7.8, 3.4}, 1}, {{6.8, 5.4, 3.8}, 0.95}, {{9.4, 3.9, 3}, 0.3}}, red);
    add_two_rods(on, {{{1.5, 5.4, 4.3}, 0.3}, {{1.3, 4.2, 4}, 0.42}, {{1.3, 2.7, 3.2}, 0.16}}, amber);
    add_two_rods(on, {{{4.6, 4, 4.9}, 0.3}, {{4.4, 2.6, 4.3}, 0.42}, {{4, 0.6, 3.2}, 0.16}}, amber);
    add_two_rods(on, {{{6.8, 5.2, 4.7}, 0.3}, {{8.2, 4.3, 4.1}, 0.42}, {{9.8, 3.6, 3}, 0.16}}, amber);
}

// A knight with the horns of a bull, a pale sword in one hand, and a golden shield before it
void add_knight(Modeller& to) {
    const Paint white{15, 3, Matter::kArmour, 0.94}, steel{6, 1, Matter::kArmour}, iron{13, 1, Matter::kArmour}, night{5, 0, Matter::kArmour, 0.9}, blade{4, 5, Matter::kSteel, 0.94}, gold{4, 4, Matter::kGold}, brown{26, 8, Matter::kGold},
        red{12, 10, Matter::kCrystal}, plate{1, 29, Matter::kStone, 0.86}, edge{1, 30, Matter::kStone, 0.86};
    add_plinth(to, plate, edge);
    add_under(to, {3, 7, 29, 29.6, 2.6}, {6, 6.4, 26, 20, 12}, 2.4, night);
    if (Sculpture::show(Sculpture::kKnight, to)) return;
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_knight_back(on, {steel, iron, night}, gold);
    on.plate(softened(mirrored({{11, 29.2}, {4, 28}, {1, 24}, {1.6, 19}, {6, 11}, {11, 7}}, 16)), {16, 18}, -1.7, 1.2, 1.6, night, 2);
    // Skirts of mail and his feet
    add_two_rods(on, {{{4.6, 20.4, 2}, 0.8}, {{2.6, 22.6, 2.6}, 1.2}, {{1.8, 25.4, 2}, 0.7}}, steel);
    add_two_rods(on, {{{7.4, 20, 3}, 0.9}, {{5.8, 23, 3.4}, 1.3}, {{4.6, 26.2, 2.6}, 0.8}}, iron);
    add_two_rods(on, {{{10, 20, 3.6}, 0.9}, {{9, 23.4, 3.8}, 1.4}, {{8.6, 26, 3}, 1}}, iron);
    add_two_balls(on, {8.4, 27.2, 2.4}, {3.2, 1.6, 1.8}, steel);
    // Shoulders, breast and belt
    on.plate(softened(mirrored({{12, 26}, {9.8, 20}, {8, 15}, {9.6, 11.4}}, 16)), {16, 17}, 0, 3.4, 1.4, iron, 1.4);
    add_two_balls(on, {8.8, 12.6, 2.4}, {3, 2.5, 2.2}, steel);
    add_two_rods(on, {{{12.4, 15.4, 4.4}, 0.8}, {{12.6, 18, 5}, 1}, {{13.8, 21, 4.8}, 0.8}}, steel);
    on.rod({{{16, 14, 5.4}, 0.6}, {{16, 19, 6}, 0.8}, {{16, 25.6, 4.4}, 0.6}}, steel);
    for (const double row : {18.6, 21.2, 23.8}) on.rod({{{11, row, 4}, 0.3}, {{16, row + 0.8, 5.8}, 0.36}, {{21, row, 4}, 0.3}}, night);
    // His helmet: two horns, a white crest, and a guard before his nose between two red eyes
    add_two_rods(on, {{{11.4, 7, 3}, 1.7}, {{8.8, 5.9, 3.6}, 1.9}, {{6.9, 3.7, 3.4}, 1.5}, {{5.6, 0.8, 2.4}, 0.35}}, iron);
    add_two_rods(on, {{{8.8, 5, 5}, 0.5}, {{7.2, 3.2, 4.6}, 0.7}, {{5.8, 1, 3}, 0.25}}, steel);
    on.plate(softened(mirrored({{13.4, 16.6}, {11.4, 14}, {10.8, 9}, {11, 4}, {13.2, 0.9}}, 16)), {16, 8}, 0, 4.6, 2, iron, 1.4);
    add_two_rods(on, {{{12.6, 1.6, 4.6}, 0.4}, {{12, 4, 5.4}, 0.7}, {{12.4, 7.2, 5.6}, 0.6}, {{14.4, 8.8, 6.4}, 0.5}}, steel);
    on.ball({16, 4.7, 5.6}, {2.3, 2.6, 1.6}, white);
    on.ball({16, 8.6, 6}, {1, 1.2, 0.9}, white);
    on.plate(softened(mirrored({{13.6, 14.6}, {11.4, 11.8}, {11.4, 9}, {14.4, 10.2}}, 16)), {16, 11.6}, 5, 6, 0.2, night);
    add_two_rods(on, {{{11.7, 9.8, 5.8}, 0.4}, {{13, 10.7, 6.4}, 0.65}, {{14.4, 11.4, 6.6}, 0.35}}, red);
    on.rod({{{16, 9.6, 6.6}, 0.65}, {{16, 13, 7}, 0.8}, {{16, 15.6, 6}, 0.6}}, steel);
    add_two_rods(on, {{{11.4, 12.6, 4.8}, 0.7}, {{12.8, 14.8, 5.6}, 0.85}, {{15, 16.2, 5.8}, 0.7}}, steel);
    // The sword stands upright in his fist.
    on.plate({{2.9, 17.4}, {2.9, 6.6}, {5, 3}, {7.1, 6.6}, {7.1, 17.4}}, {5, 10}, 2, 4, 0.4, gold);
    on.plate({{4, 17.4}, {4, 7}, {5, 4.8}, {6, 7}, {6, 17.4}}, {5, 10}, 3.6, 4.9, 0.5, blade, 0.3);
    on.rod({{{0.9, 15.2, 3.4}, 0.4}, {{1.8, 17, 4.4}, 0.9}, {{5, 18, 5.2}, 1.1}, {{7.6, 17.2, 4.6}, 0.8}}, brown);
    on.ball({4.8, 20, 4}, {2.7, 1.8, 1.8}, brown);
    for (const double x : {3.2, 4.8, 6.4}) on.rod({{{x, 18.8, 5.4}, 0.5}, {{x + 0.1, 20.9, 5.2}, 0.6}}, gold);
    // A white stone in a ring of gold is in his other hand,
    on.ball({27.6, 10.2, 2.4}, {3.6, 2.9, 2}, brown);
    on.cord(oval({27.6, 10.2}, 2.9, 2.2, 16), 3.9, 0.5, gold);
    on.ball({27.6, 10, 3.9}, {1.9, 1.5, 1}, white);
    // and his shield hangs from his arm.
    const Outline shield = softened({{18.4, 16}, {20, 13.3}, {29.2, 13.3}, {30.8, 16}, {30.6, 23.6}, {28.2, 27.8}, {21, 27.8}, {18.6, 23.6}});
    on.plate(shield, {24.6, 20}, 3, 6.4, 0.9, night, 0.6);
    on.cord(shield, 6.4, 1.15, brown);
    on.rod({{{18.6, 17.4, 7.2}, 0.3}, {{18.9, 15.6, 7.4}, 0.45}, {{20.2, 13.7, 7.4}, 0.45}, {{28.6, 13.5, 7.3}, 0.4}}, gold);
    // Its sign: a fork above a knob, and two hooks below that
    on.rod({{{24.6, 14.2, 7}, 0.5}, {{24.6, 20, 7.6}, 0.6}, {{24.6, 27, 6.8}, 0.5}}, brown);
    on.rod({{{21.3, 16.9, 7}, 0.35}, {{21.4, 18.9, 7.2}, 0.6}, {{24.6, 19.7, 7.9}, 0.6}, {{27.8, 18.9, 7.2}, 0.6}, {{27.9, 16.9, 7}, 0.35}}, gold);
    on.ball({24.6, 21.9, 7.9}, {1.6, 1.1, 0.9}, gold);
    for (const double side : {-1.0, 1.0}) on.rod({{{24.6 + side * 3.2, 22.8, 7}, 0.35}, {{24.6 + side * 3.1, 24.3, 7}, 0.6}, {{24.6 + side * 1.9, 25.6, 6.9}, 0.4}}, gold);
}

// A demon with horns before its red cape. Four teeth stand in its open mouth, and it leans on its fists.
void add_demon(Modeller& to) {
    if (Sculpture::show(Sculpture::kDemon, to)) return;
    const Paint pale{10, 2, Matter::kStone, 0.96}, skin{9, 1, Matter::kStone}, dark{14, 1, Matter::kStone}, black{9, 0, Matter::kStone, 0.8}, red{1, 3, Matter::kCloth}, crimson{1, 2, Matter::kCloth}, maroon{4, 2, Matter::kCloth}, wine{1, 1, Matter::kCloth},
        eye{12, 9, Matter::kCrystal}, claw{4, 26, Matter::kStone}, plate{1, 24, Matter::kStone, 0.86}, edge{1, 30, Matter::kStone, 0.86};
    add_plinth(to, plate, edge);
    add_under(to, {3, 7, 29, 29, 2.6}, {4, 6.4, 28, 20, 12}, 2.4, wine);
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_demon_back(on, {red, maroon, wine}, skin, pale);
    // The cape hangs in folds on both sides.
    on.plate(softened({{3, 20}, {0.8, 14}, {0.4, 4}, {3, 1.4}, {29, 1.4}, {31.6, 4}, {31.2, 14}, {29, 20}}), {16, 10}, panel_back(), 0.4, 0.8, wine);
    for (int i = 0; i < 3; i++) {
        const double x = 1.7 + i * 2.6;
        add_two_rods(on, {{{x + 0.5, 2 + (i % 2) * 0.5, 0.6}, 0.8}, {{x, 7, 1 + (i % 2) * 0.4}, 1.3}, {{x + 0.3, 14.6 - i * 0.3, 0.8}, 1}}, i % 2 ? maroon : i == 0 ? crimson : red);
    }
    // Body, arms and fists
    on.plate(softened(mirrored({{10, 28}, {5, 25}, {4, 19}, {6.6, 13}, {11, 10}}, 16)), {16, 18}, -2.4, 2, 1.8, dark, 1.6);
    add_two_rods(on, {{{7.8, 12.6, 2}, 1.7}, {{4.2, 15, 3}, 2.5}, {{3, 18.8, 3.4}, 2.3}, {{5, 22, 3.8}, 2}}, skin);
    add_two_rods(on, {{{5.4, 13.6, 5}, 0.5}, {{3.4, 15.6, 5.6}, 0.85}, {{2.3, 18.2, 5.4}, 0.6}}, pale);
    add_two_balls(on, {8, 22, 3.6}, {3.2, 2.5, 2.2}, dark);
    for (int i = 0; i < 3; i++) add_two_rods(on, {{{5.8 + i * 2.0, 20.4 + i * 0.1, 5}, 0.7}, {{6 + i * 2.0, 22.2, 5.7}, 1.05}, {{6.2 + i * 2.0, 23.8, 4.8}, 0.7}}, i % 2 ? skin : pale);
    // A cloth of red before its belly, wide at its hem
    on.plate({{8.8, 24.4}, {11.6, 21.2}, {15.2, 17.4}, {16.8, 17.4}, {20.4, 21.2}, {23.2, 24.4}}, {16, 22}, 2, 5.6, 0.8, red, 0.8);
    add_two_rods(on, {{{14.8, 19, 6}, 0.3}, {{13.2, 21.4, 6.2}, 0.5}, {{11.4, 24, 5.6}, 0.5}}, crimson);
    on.rod({{{16, 19, 6.4}, 0.3}, {{16, 24, 6.4}, 0.55}}, crimson);
    on.plate(softened({{8.4, 26.8}, {8.4, 24}, {23.6, 24}, {23.6, 26.8}}), {16, 25.4}, 2, 5, 0.7, wine);
    // Red feet with three claws
    for (const double x : {5.2, 7.7, 10.2}) {
        add_two_balls(on, {x, 26.6, 2.8}, {1.5, 1.8, 1.6}, claw);
        add_two_balls(on, {x, 27.9, 3.4}, {0.6, 0.7, 0.8}, plate);
    }
    // A round head without a neck. Pale horns begin at its crown and hang down along its cheeks.
    on.plate(softened(mirrored({{12.4, 17.6}, {8.8, 14.4}, {8.6, 9}, {10.6, 3.6}, {13.6, 0.9}}, 16)), {16, 8.4}, 0, 4.2, 2, skin, 2);
    add_two_rods(on, {{{11, 1.4, 4}, 0.8}, {{9.4, 3.4, 4.8}, 1.4}, {{7.9, 6.2, 4.8}, 1.2}, {{7.3, 9.8, 3.6}, 0.3}}, pale);
    on.ball({16, 4.7, 4.9}, {2.7, 2.8, 1.1}, pale);
    // Its mouth: dark, with two long tusks at its corners and two short teeth between them
    on.plate(softened({{10, 13}, {22, 13}, {23, 15.4}, {21, 18.4}, {17.6, 17.4}, {14.4, 17.4}, {11, 18.4}, {9, 15.4}}), {16, 15.4}, 3, 5.4, 0.3, black);
    add_two_rods(on, {{{10.6, 13.2, 5.6}, 0.85}, {{10.7, 15.4, 6.2}, 1}, {{12, 17.9, 5.6}, 0.35}}, pale);
    add_two_plates(on, {{12.8, 13.4}, {14.4, 13.4}, {13.9, 16}, {13.3, 16}}, {13.6, 14.6}, 4.8, 6.2, 0.4, pale);
    on.rod({{{14, 17.2, 5}, 0.7}, {{16, 16.6, 5.6}, 0.9}, {{18, 17.2, 5}, 0.7}}, skin);
    // Brows, eyes and a broad nose
    add_two_plates(on, softened({{11, 9.6}, {11.6, 7.8}, {14.8, 9.4}, {14.6, 11}, {12.4, 11.2}}), {12.8, 9.8}, 5, 6.4, 0.2, black);
    add_two_rods(on, {{{11.7, 9, 6.4}, 0.45}, {{12.7, 9.9, 6.9}, 0.8}, {{13.9, 10.5, 6.9}, 0.45}}, eye);
    add_two_rods(on, {{{10, 7.2, 5}, 0.7}, {{12.6, 7.7, 6.8}, 1.1}, {{15.2, 9.6, 7.4}, 0.9}}, skin);
    add_two_rods(on, {{{9.8, 11.4, 4.8}, 0.8}, {{12.4, 12.4, 6.2}, 0.9}, {{15.4, 12.8, 7}, 0.9}}, skin);
    on.plate(softened({{14.4, 12}, {17.6, 12}, {18, 16.8}, {14, 16.8}}), {16, 14.6}, 4.6, 6.4, 0.7, skin);
    on.rod({{{16, 8.4, 6.8}, 0.6}, {{16, 11, 7.2}, 0.9}}, pale);
    on.ball({16, 12, 6.8}, {2.4, 1.4, 1.5}, pale);
    add_two_balls(on, {14.9, 12.5, 7.9}, {0.6, 0.5, 0.4}, black);
}

// Two hands of iron grow out of a low slab with a rim, and between their fingers they hold a bowl in which something red glows.
void add_orb(Modeller& to) {
    const Paint white{4, 1, Matter::kArmour, 0.94}, grey{12, 1, Matter::kArmour}, dark{13, 2, Matter::kArmour}, night{4, 0, Matter::kArmour, 0.9}, floor{4, 0, Matter::kStone, 0.7}, orb{13, 4, Matter::kCrystal}, glow{14, 5, Matter::kCrystal};
    // The slab is wider at its foot, and dark inside of its rim.
    constexpr double kSlab = 4.4;
    to.tapered({0.4, 14.8, 31.6, 31.8, 0}, {2.6, 16.6, 29.4, 29.8, kSlab}, 0.7, dark);
    to.inlaid().plate(rounded(4.6, 18.4, 27.4, 27.6, 0.8), {16, 23}, kSlab - 0.4, kSlab + 0.1, 0.1, floor);
    to.inlaid().cord(rounded(3.8, 17.6, 28.2, 28.4, 0.8), kSlab, 0.9, grey);
    to.cord(rounded(3.3, 17.1, 28.7, 29, 0.8), kSlab + 0.7, 0.42, white);
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 12.8, 29.3, kSlab + 0.2}, 0.4}, {{16 + side * 15.2, 31.5, 0.6}, 0.3}}, white);
    // Forearms
    Modeller on = as_drawn(to);
    add_two_rods(on, {{{8.6, 23, 1.2}, 2.5}, {{8.3, 19.6, 2.6}, 2.2}, {{6.6, 15.8, 3}, 1.7}, {{4.2, 12.4, 2.6}, 1.6}, {{2.4, 8.8, 2.4}, 1.5}}, grey);
    add_two_rods(on, {{{8.6, 21.8, 3.9}, 0.6}, {{8, 19.4, 4.8}, 0.85}, {{6.4, 15.6, 4.7}, 0.65}, {{4, 12.2, 4.2}, 0.45}}, white);
    // The bowl hangs level above the slab. One sees its far wall, and a broad belly below its rim.
    constexpr double kDown = 12.4, kRim = 18.2, kFlat = 0.84;
    to.turned(16, kDown, {{2.4, kRim - 12.4}, {4.8, kRim - 11.4}, {6.4, kRim - 8.6}, {7.5, kRim - 4.6}, {7.8, kRim - 1}}, grey, kFlat);
    to.turned(16, kDown, {{7.2, kRim}, {6.6, kRim - 2}, {5.6, kRim - 3.8}}, dark, kFlat);
    to.turned(16, kDown, {{5.8, kRim - 3.4}, {4, kRim - 4.4}, {0.01, kRim - 4.6}}, night, kFlat);
    to.ball({16, kDown + 0.5, kRim - 2.6}, {5.1, 3.4, 2.2}, orb);
    to.ball({16, kDown - 0.4, kRim - 0.7}, {2, 0.7, 0.4}, glow);
    to.turned(16, kDown, {{7.7, kRim - 1.2}, {8.2, kRim - 0.5}, {8.1, kRim + 0.3}, {7.5, kRim + 0.6}, {7, kRim + 0.2}, {6.9, kRim - 0.6}}, white, kFlat);
    // Its fingers, and a thumb that stands up
    const auto add_finger = [&](const Vector& root, const Vector& knuckle, const Vector& joint, const Vector& tip) {
        add_two_rods(on, {{root, 1}, {knuckle, 1.05}, {joint, 0.9}, {tip, 0.35}}, grey);
        const Vector up{0, -0.3, 0.75};
        add_two_rods(on, {{knuckle + up, 0.3}, {(knuckle + joint) * 0.5 + up, 0.5}, {joint + up, 0.35}}, white);
    };
    add_finger({3.2, 11.2, 3}, {4.8, 9.6, 5}, {7.6, 9.4, 6.4}, {9.6, 10.6, 6.2});
    add_finger({2.6, 9.2, 3}, {4.4, 7.2, 5}, {7.2, 6.9, 6.2}, {9.4, 7.8, 5.8});
    add_finger({2.2, 7.2, 3}, {4.2, 5, 4.8}, {7, 4.6, 5.8}, {9.2, 5.2, 5.4});
    add_two_rods(on, {{{1.9, 7.4, 2.6}, 1.1}, {{1.8, 4.6, 3}, 1}, {{3, 2.4, 3}, 0.8}, {{4.5, 0.8, 2.4}, 0.25}}, grey);
    add_two_rods(on, {{{1.6, 5.6, 3.9}, 0.3}, {{2, 3.8, 4}, 0.45}, {{3.6, 1.7, 3.4}, 0.25}}, white);
}

// Eyes of red glass that lie deep under their brows. `left` is the outline of the left one.
void add_red_eyes(Modeller& face, const Outline& left, const Dot& middle, double high, const Paint& red, const Paint& deep) {
    for (const bool is_right : {false, true}) {
        const Outline eye = is_right ? flipped(left, 0) : left;
        const double x = is_right ? -middle.x : middle.x;
        face.plate(softened(eye), {x, middle.y}, high - 0.8, high + 0.5, 0.6, deep, 0.5);
        // Its light lies flat on the glass. A ball would stand out of it on the walls beside a room.
        const Dot light{x, middle.y + 0.2};
        face.plate(oval(light, 1.1, 0.45, face.is_fine() ? 12 : 6), light, high + 0.4, high + 0.6, 0.1, red);
    }
}

// A broad face with heavy brows, which run down to its nose, and with a flat muzzle. Red drops hang below its cheeks.
void add_horned_face(Modeller& to) {
    if (Sculpture::show(Sculpture::kHornedMask, to)) return;
    const Paint pale{2, 2, Matter::kStone}, mid{5, 6, Matter::kStone, 0.9}, dark{1, 12, Matter::kStone, 0.8}, black = painted(PaintBox::kBlack, Matter::kRough, 0.7), red{9, 9, Matter::kCrystal}, deep{10, 11, Matter::kCrystal}, drop{6, 19, Matter::kCrystal};
    Modeller face = looking_up(to, {16, 11.4, 0.6});
    face.plate(softened({{-12.4, 4}, {12.4, 4}, {12.2, 9.4}, {8, 11.6}, {-8, 11.6}, {-12.2, 9.4}}), {0, 7}, -0.8, 0.4, 0.8, black);
    constexpr double kHalf = 11.8;
    const Strokes brow{{10, -6.6, 1.4}, {6, -6.8, 1.7}, {3.4, -3.8, 1.4}, {1.9, 0.4, 0.9}};
    Sculpted head(face, [&](double x, double y) {
        const double aside = std::fabs(x), far = std::min(aside / (kHalf + 0.4), 1.0), edge = std::sqrt(1 - far * far * far * far);
        return 0.8 + 2.4 * edge + 1.5 * ridge(brow, aside, y) - 1.5 * swell(aside - 6.2, y + 0.4, 3.4, 2.2) + 0.7 * swell(aside - 8.4, y - 3.6, 2.4, 2) + 1.7 * swell(x, y - 5.4, 5, 3.8) + 0.9 * swell(x, y - 2.8, 2, 1.6) -
               0.9 * std::exp(-(y - 9.3) * (y - 9.3) / 0.3) * std::clamp((6.4 - aside) / 1.4, 0.0, 1.0);
    });
    head.body(kHalf, [](double x) { return -9.2 + 1.8 * std::pow(std::fabs(x) / kHalf, 4); }, [](double x) {
        const double beside = std::clamp((std::fabs(x) - 7) / 1.8, 0.0, 1.0);
        return 11.2 - 5 * beside * beside * (3 - 2 * beside);
    }, mid);
    head.two_lines({{-3.8, -8.6, 0.4}, {-2.4, -6.4, 0.6}, {-0.4, -4.6, 0.3}}, dark);
    head.worn_line({{0, -9, 1.7}, {0, -7.4, 1.1}, {0, -5.8, 0.2}}, pale);
    head.two_patches({-6.2, -0.6}, 4.2, 2.7, black, 0.16, 0.2);
    head.two_worn_lines({{-10, -6.6, 1}, {-6, -6.8, 1.5}, {-3.4, -3.8, 1.1}, {-1.9, 0.4, 0.6}}, pale, 0.2);
    add_red_eyes(face, {{-9.5, -2.6}, {-4.6, -2.5}, {-3, -1.3}, {-2.9, 0.5}, {-4.2, 1.2}, {-6.8, 1.1}, {-8.8, -0.6}}, {-6.2, -0.7}, head.high(6.2, -0.7), red, deep);
    head.patch({0, 2.8}, 2.2, 1.1, pale, 0.2);
    head.two_patches({-2.4, 4.1}, 1, 0.7, black, 0.16, 0.5);
    head.line({{-5.6, 9.1, 0.25}, {-3, 9.3, 0.5}, {3, 9.3, 0.5}, {5.6, 9.1, 0.25}}, black);
    for (const double side : {-1.0, 1.0}) face.ball({side * 9.8, 8, 0.8}, {1.3, 2.7, 1}, drop);
}

// Tusks stand beside its broad snout. One brow of pale stone goes over both its eyes and down to its nose, and a dark mane goes around it.
void add_tusked_face(Modeller& to) {
    if (Sculpture::show(Sculpture::kTuskedMask, to)) return;
    const Paint pale{3, 3, Matter::kStone}, mid{15, 2, Matter::kStone, 0.9}, dark{2, 12, Matter::kStone}, black = painted(PaintBox::kBlack, Matter::kRough, 0.7), red{11, 12, Matter::kCrystal}, deep{9, 12, Matter::kCrystal}, tusk{4, 3, Matter::kBone};
    Modeller face = looking_up(to, {16, 12, 0.4});
    for (const double side : {-1.0, 1.0}) face.rod({{{side * 10.6, -7.4, 0.2}, 1.4}, {{side * 13, -2, 0.8}, 1.8}, {{side * 13, 4.4, 0.8}, 1.8}, {{side * 10, 9.6, 0.2}, 1.4}}, dark);
    constexpr double kHalf = 11;
    const Strokes brow{{9.6, -2.6, 1}, {8, -4.8, 1.3}, {5, -5, 1.5}, {2.6, -2.6, 1.4}, {0.6, 0, 1.2}};
    Sculpted head(face, [&](double x, double y) {
        const double aside = std::fabs(x), far = std::min(aside / (kHalf + 0.4), 1.0), edge = std::sqrt(1 - far * far * far * far);
        return 0.8 + 2.6 * edge + 1.4 * ridge(brow, aside, y) - 1.4 * swell(aside - 5.8, y - 0.8, 3, 2.4) + 2.4 * swell(x, y - 6, 4.8, 3.6) + 0.7 * swell(x, y - 4.4, 2.6, 1.2) - 0.7 * swell(aside - 1.4, y - 8.2, 0.8, 1.2);
    });
    head.body(kHalf, [](double x) { return -9 + 2.6 * std::pow(std::fabs(x) / kHalf, 3); }, [](double x) { return 11 - 2.6 * std::pow(std::fabs(x) / kHalf, 4); }, mid);
    head.two_patches({-6.4, -7}, 2.2, 1, dark, 0.14, -0.1);
    head.two_patches({-5.8, 0.8}, 3.8, 2.7, black, 0.16, 0.5);
    head.two_worn_lines({{-9.6, -2.6, 0.5}, {-8, -4.8, 0.9}, {-5, -5, 1.2}, {-2.6, -2.6, 1.1}, {-0.4, 0, 1}}, pale, 0.2);
    add_red_eyes(face, {{-8.4, -1.2}, {-6.2, -1.2}, {-3.6, 0.8}, {-3, 2.2}, {-4, 3}, {-6, 2.6}, {-7.8, 0.6}}, {-5.8, 0.7}, head.high(5.8, 0.7), red, deep);
    head.patch({0, 4.5}, 2.7, 1.1, pale, 0.2);
    head.two_patches({-1.4, 8.2}, 0.6, 1.2, black, 0.16);
    for (const double side : {-1.0, 1.0}) face.rod({{{side * 4.6, 10.4, 2.6}, 0.8}, {{side * 5.8, 9.4, 3.8}, 1}, {{side * 6.8, 7, 4}, 0.3}}, tusk);
}

}  // namespace

const FloorModels kFortressModels{{add_wizard, add_knight, add_demon, add_orb}, {add_horned_face, add_tusked_face}};

}  // namespace beyond
