// The temple below the water: two idols and an altar of blue glaze, a basin, and a merman between folds.
#include <algorithm>
#include <cmath>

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

// One great face with pointed ears and a third eye on its brow. Its tongue hangs out of its mouth, between the strands of its beard.
void add_idol(Modeller& to) {
    const Paint pale{14, 2, Matter::kGlaze, 0.9}, light{11, 2, Matter::kGlaze, 0.94}, blue{11, 1, Matter::kGlaze}, night{11, 0, Matter::kGlaze, 0.8}, shine{15, 8, Matter::kCrystal}, violet{15, 7, Matter::kCrystal}, plum{15, 6, Matter::kCrystal},
        grey{14, 24, Matter::kMarble}, white{15, 25, Matter::kMarble, 0.9}, stone{1, 1, Matter::kStone, 0.86}, edge{1, 30, Matter::kStone, 0.86};
    add_plinth(to, stone, edge);
    add_under(to, {3, 6.4, 29, 29.6, 2.6}, {5, 6.4, 27, 20, 12}, 2.4, night);
    if (Sculpture::show(Sculpture::kIdol, to)) return;
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_idol_back(on, {pale, blue, night});
    on.plate(softened({{10, 28}, {4.4, 26}, {2.4, 21}, {3, 15}, {6, 12}, {26, 12}, {29, 15}, {29.6, 21}, {27.6, 26}, {22, 28}}), {16, 20}, -2.4, 1.4, 1.2, night);
    // Ears, light on their inner side
    add_two_plates(on, softened({{4.8, 14}, {2.6, 12.4}, {1.8, 7}, {2.8, 1.4}, {5, 4.4}, {8, 6.6}, {8, 13}}), {4.8, 8.6}, -1, 2, 0.9, blue);
    add_two_rods(on, {{{3.2, 3.4, 2}, 0.35}, {{3.7, 6.6, 2.4}, 1}, {{4.6, 10.4, 2.4}, 0.5}}, pale);
    // The head, its brow lit from above
    on.plate(softened(mirrored({{11.6, 22}, {7.4, 20.4}, {5.6, 15}, {5.2, 9.4}, {7.2, 4.6}, {11, 1.4}}, 16), 2), {16, 11}, -4, 2.4, 2, light, 3.4);
    for (const double far : {8.6, 6.2}) add_two_rods(on, {{{16 - far, 11.6 - far * 0.1, 4.6 - far * 0.2}, 0.5}, {{16 - far * 0.86, 7 - far * 0.3, 5.4 - far * 0.24}, 0.8}, {{16 - far * 0.42, 4.6 - far * 0.32, 5.4 - far * 0.24}, 0.5}}, far > 7 ? light : pale);
    on.plate(softened({{12.2, 8.6}, {14.2, 5.6}, {17.8, 5.6}, {19.8, 8.6}, {17.8, 11.8}, {14.2, 11.8}}), {16, 8.7}, 4.6, 6.6, 0.4, night);
    on.ball({16, 8.7, 6.4}, {2.7, 2.5, 1.5}, violet);
    on.ball({15.5, 7.9, 7.5}, {1, 0.8, 0.5}, shine);
    // Half open eyes below heavy lids
    add_two_plates(on, softened({{8.4, 17.4}, {8.8, 14.6}, {11, 13.4}, {14, 14.4}, {14.8, 17}, {13, 18.8}, {10, 18.8}}), {11.6, 16.4}, 3, 5.4, 0.4, night);
    add_two_balls(on, {11.8, 16.6, 5}, {2.3, 1.7, 1.1}, plum);
    add_two_balls(on, {11.6, 15.7, 5.9}, {1, 0.6, 0.4}, shine);
    add_two_rods(on, {{{7.8, 16, 4}, 0.6}, {{9.6, 13.6, 5.8}, 1.1}, {{12.6, 13.4, 6.4}, 1.1}, {{14.8, 15.2, 6.2}, 0.7}}, pale);
    on.rod({{{16, 12.8, 5.8}, 0.6}, {{16, 15.6, 6.8}, 1}, {{16, 18.2, 6.6}, 1.2}}, pale);
    on.block({14.2, 18.8, 4}, {17.8, 20, 6}, 0.4, night);
    add_two_rods(on, {{{8, 18.4, 3.8}, 0.5}, {{10.4, 19.6, 5}, 0.9}, {{13.4, 19.5, 5.4}, 0.6}}, light);
    on.rod({{{11.6, 20.6, 4}, 0.5}, {{16, 21, 5}, 0.9}, {{20.4, 20.6, 4}, 0.5}}, pale);
    // The two halves of its tongue with a furrow between them, wet where the tip bends into the light, and three strands of its beard on each side
    add_two_rods(on, {{{14.6, 21.6, 2.4}, 1.5}, {{14.5, 24.2, 4.2}, 1.6}, {{14.9, 26.6, 4}, 1.4}}, grey);
    on.ball({15.5, 25.9, 5.4}, {1, 0.5, 0.3}, white);
    add_two_rods(on, {{{4.8, 15.2, 1.8}, 1}, {{3.4, 19, 2.4}, 1.25}, {{4.4, 24, 2.8}, 1.2}, {{8.4, 27.4, 3}, 0.8}}, blue);
    add_two_rods(on, {{{6.8, 16.8, 2.4}, 1}, {{6, 20.6, 3.2}, 1.3}, {{7.4, 24.6, 3.6}, 1.25}, {{11.2, 27.4, 4}, 0.8}}, light);
    add_two_rods(on, {{{9, 19.4, 3}, 0.9}, {{8.9, 22.2, 3.8}, 1.2}, {{10.2, 24.8, 4.4}, 1.1}, {{13, 27, 5}, 0.75}}, light);
    add_two_rods(on, {{{5.8, 18.6, 4.2}, 0.3}, {{6, 21.4, 4.6}, 0.5}, {{7.6, 24.6, 4.9}, 0.3}}, pale);
    add_two_rods(on, {{{8.9, 21, 4.7}, 0.3}, {{9.4, 23.4, 5.2}, 0.5}, {{11, 25.4, 5.5}, 0.3}}, pale);
}

// The other one crouches on its feet, with round ears and a single eye that looks at whoever comes.
void add_one_eyed(Modeller& to) {
    const Paint pale{8, 2, Matter::kGlaze, 0.9}, light{7, 2, Matter::kGlaze, 0.94}, blue{6, 1, Matter::kGlaze}, night{6, 0, Matter::kGlaze, 0.8}, white{14, 11, Matter::kMarble, 0.84}, grey{1, 2, Matter::kMarble, 0.9},
        violet{15, 14, Matter::kCrystal}, plum{14, 14, Matter::kCrystal}, black{14, 15, Matter::kCrystal}, stone{2, 4, Matter::kStone}, edge{1, 29, Matter::kStone, 0.9};
    add_plinth(to, stone, edge);
    add_under(to, {2.6, 6.4, 29.4, 29.4, 2.6}, {4.6, 6.4, 27.4, 20, 12}, 2.4, night);
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_one_eyed_back(on, {light, blue, night});
    on.plate(softened({{9, 28}, {3, 25}, {1, 20}, {0.6, 14}, {3, 9}, {4, 3}, {8, 0.4}, {24, 0.4}, {28, 3}, {29, 9}, {31.4, 14}, {31, 20}, {29, 25}, {23, 28}}), {16, 15}, -2.4, 1, 1.2, night);
    add_two_balls(on, {7.4, 4.6, 0.6}, {4.3, 4.7, 2.2}, blue);
    add_two_plates(on, oval({7.8, 5}, 2.6, 2.9, 14), {7.8, 5}, 1.6, 2.8, 0.2, night);
    add_two_rods(on, {{{4.6, 7, 1.8}, 0.4}, {{4.4, 3.8, 2.5}, 0.8}, {{6.6, 1.5, 2.8}, 0.95}, {{9.4, 1.6, 2.8}, 0.8}, {{11, 3.6, 2.2}, 0.4}}, pale);
    on.plate(softened(mirrored({{11.6, 12}, {11.2, 6}, {12.4, 2}, {14, 0.6}}, 16)), {16, 6}, 0, 3.2, 1.6, light, 1.4);
    on.rod({{{13, 3.6, 3.6}, 0.5}, {{16, 2.2, 4.4}, 0.95}, {{19, 3.6, 3.6}, 0.5}}, pale);
    for (const double row : {6.4, 9.0}) on.rod({{{12, row + 0.4, 3}, 0.3}, {{16, row, 4.8}, 0.42}, {{20, row + 0.4, 3}, 0.3}}, night);
    // Its shoulders go down beside the eye.
    add_two_rods(on, {{{9.4, 7.4, 1.6}, 1.2}, {{8.4, 11, 2.2}, 1.6}, {{8.8, 15.6, 2.2}, 1.5}, {{10.4, 19.8, 2.6}, 1.5}, {{11.6, 22.4, 2.6}, 0.9}}, blue);
    on.plate(oval({16, 14.2}, 5.8, 4.9, 20), {16, 14.2}, 1, 4.4, 0.6, night);
    on.ball({16, 14, 3.8}, {4.6, 3.8, 2.9}, white);
    on.ball({16, 15.2, 5.8}, {2.3, 1.9, 1.1}, violet);
    on.ball({16, 15.5, 6.5}, {1.5, 1.3, 0.7}, plum);
    on.ball({16, 15.8, 6.9}, {0.8, 0.8, 0.5}, black);
    on.ball({15.2, 14.5, 7}, {0.5, 0.5, 0.4}, white);
    on.rod({{{10.4, 14.4, 3.8}, 0.6}, {{12, 10.8, 5.2}, 0.95}, {{16, 9.7, 6}, 1.1}, {{20, 10.8, 5.2}, 0.95}, {{21.6, 14.4, 3.8}, 0.6}}, light);
    on.rod({{{10.6, 15.4, 3.8}, 0.5}, {{12.4, 17.9, 4.8}, 0.7}, {{16, 18.8, 5.2}, 0.8}, {{19.6, 17.9, 4.8}, 0.7}, {{21.4, 15.4, 3.8}, 0.5}}, blue);
    on.ball({16, 20.6, 3}, {4.2, 1.7, 2}, light);
    on.rod({{{13.6, 20.4, 4.4}, 0.35}, {{16, 20, 5}, 0.55}, {{18.4, 20.4, 4.4}, 0.35}}, pale);
    on.rod({{{12.4, 23, 2.4}, 0.8}, {{16, 23.4, 3}, 1}, {{19.6, 23, 2.4}, 0.8}}, blue);
    // Arms with a ring of grey stone around each wrist, and large hands
    add_two_rods(on, {{{5.6, 9.8, 1.6}, 1.4}, {{3.6, 12.4, 2.2}, 2}, {{3.4, 15.6, 2.2}, 1.9}}, blue);
    add_two_rods(on, {{{5.2, 9.6, 3}, 0.35}, {{3.6, 11.4, 4}, 0.65}, {{2.9, 14, 4}, 0.35}}, pale);
    add_two_balls(on, {3.8, 21.2, 2.4}, {2.9, 2.7, 2.2}, blue);
    for (const double x : {2.0, 3.9, 5.7}) add_two_rods(on, {{{x, 21.4, 3.6}, 0.8}, {{x + 0.5, 23.6, 3.8}, 0.95}, {{x + 1.1, 25.2, 3}, 0.6}}, light);
    add_two_plates(on, softened({{2.2, 18.6}, {2.6, 15.8}, {6.4, 15.4}, {7.2, 18.4}, {5, 19.4}}), {4.6, 17.4}, 1.4, 4.4, 1, grey);
    // Feet with three toes
    add_two_balls(on, {9.6, 25, 2}, {3, 2.6, 2.4}, light);
    for (const double x : {7.6, 9.6, 11.6}) add_two_balls(on, {x, 27.1, 2.6}, {1.05, 1.1, 1.1}, x > 9 && x < 10 ? pale : light);
}

// A niche with a horned skull over the bowls of an altar, all of blue glaze
void add_skull_back(Modeller& back, const ThroneTones& tones) {
    const Paint bone{14, 7, Matter::kBone, 0.86}, shade{14, 5, Matter::kBone}, night{14, 4, Matter::kGlaze, 0.8}, red{15, 14, Matter::kCloth}, eye{13, 11, Matter::kCrystal}, deep{13, 4, Matter::kGlaze};
    const Outline niche = softened({{4, 19.4}, {1.6, 10}, {1, 4}, {4, 0.4}, {28, 0.4}, {31, 4}, {30.4, 10}, {28, 19.4}});
    back.plate(niche, {16, 9}, panel_back(), 0.6, 1, tones.dark);
    if (AllAround::is_on()) add_panel_back(back, niche, {16, 9}, -panel_back(), {tones.gold, tones.olive, tones.dark});
    // The rim above it, with a block in its middle
    back.rod({{{1.6, 5.6, 1}, 0.9}, {{4.2, 2.1, 1.6}, 1.3}, {{12, 2, 1.8}, 1.35}}, tones.gold);
    back.rod({{{30.4, 5.6, 1}, 0.9}, {{27.8, 2.1, 1.6}, 1.3}, {{20, 2, 1.8}, 1.35}}, tones.gold);
    back.block({13.4, 0.2, 0.4}, {18.6, 4.4, 3.8}, 0.9, tones.gold);
    back.block({14.4, 0.8, 3.4}, {17.6, 2.8, 4.2}, 0.4, tones.pale);
    back.plate(softened(mirrored({{11, 18.4}, {8, 16.4}, {6.8, 12}, {7.8, 7}, {11.6, 5}}, 16)), {16, 11}, 0.4, 1.2, 0.3, night);
    // Horns go out from its jaws, up at both sides, and their ends are light.
    add_two_rods(back, {{{11.8, 14.2, 2}, 0.8}, {{9.6, 12.4, 2.8}, 1.15}, {{8.4, 10, 2.8}, 1}, {{8.5, 7.2, 2}, 0.35}}, shade);
    add_two_rods(back, {{{9.7, 12, 3.8}, 0.4}, {{8.7, 10, 3.8}, 0.5}, {{8.5, 8, 2.8}, 0.3}}, bone);
    // The skull itself: its brow, eyes that glow, and a red mouth between two long teeth
    back.plate(softened(mirrored({{13.6, 17.4}, {11.2, 16.6}, {11.6, 13.6}, {12.6, 11}, {12, 8}, {13.4, 4.8}}, 16)), {16, 10.4}, 0.4, 2.2, 1, shade, 0.8);
    back.plate(softened(mirrored({{14.6, 10}, {13.4, 8}, {14.2, 5.4}}, 16)), {16, 7.6}, 2.4, 4, 0.8, bone, 0.5);
    add_two_plates(back, softened({{12.2, 12.4}, {12.6, 10.4}, {15, 11.4}, {15.2, 13}, {13.4, 13.6}}), {13.8, 12.2}, 2, 3.4, 0.2, night);
    add_two_balls(back, {13.8, 12.1, 3.2}, {1.1, 0.8, 0.7}, eye);
    back.rod({{{16, 9.6, 3.8}, 0.7}, {{16, 13, 4}, 0.6}}, bone);
    back.plate(softened({{13.8, 16.4}, {14.2, 13.8}, {17.8, 13.8}, {18.2, 16.4}}), {16, 15.2}, 2.2, 3.2, 0.2, red);
    add_two_rods(back, {{{10.8, 14.4, 2}, 0.7}, {{12, 15.4, 2.8}, 0.65}, {{13, 16.6, 2.8}, 0.4}}, bone);
    back.rod({{{11.8, 17, 1.6}, 0.45}, {{16, 17.2, 2.8}, 0.65}, {{20.2, 17, 1.6}, 0.45}}, bone);
    back.rod({{{6, 18.8, 1.2}, 0.5}, {{26, 18.8, 1.2}, 0.5}}, deep);
}

void add_altar(Modeller& to) {
    const Paint pale{4, 1, Matter::kGlaze, 0.92}, light{17, 1, Matter::kGlaze, 0.94}, blue{14, 1, Matter::kGlaze}, night{4, 0, Matter::kGlaze}, water{6, 9, Matter::kCrystal}, shine{8, 15, Matter::kCrystal}, grey{13, 26, Matter::kMarble}, dull{14, 27, Matter::kMarble};
    constexpr double kBowl = 9.6;
    to.block({1, 9, 0}, {31, 32, 3}, 1.2, night);
    Modeller back = as_statue(to, kPanelStands, kPanelHigh);
    add_skull_back(back, {pale, light, blue, night, water, shine, night});
    if (AllAround::is_on()) to.block({4, 11, 2.6}, {28, 23, kBowl + 1.4}, 0.8, night);
    to.block({4, drawn_line(18.2, kBowl), 2.6}, {28, 30, kBowl}, 0.8, night);
    // Two bowls full of bright water, and what lies between them
    for (const double side : {-1.0, 1.0}) {
        const auto at = [&](double x, double row) { return Dot{x, drawn_line(row, kBowl)}; };
        const Outline bowl = softened({at(5.6, 21.2), at(6, 19), at(9.6, 18.8), at(13.2, 21.4), at(13, 23), at(8, 23)});
        const Outline here = side < 0 ? bowl : flipped(bowl, 16);
        const Dot middle{16 + side * 7, at(9, 21.2).y};
        to.plate(here, middle, kBowl - 0.4, kBowl + 0.5, 0.3, water, 0.3);
        to.cord(here, kBowl + 0.4, 0.42, blue);
        to.ball({16 + side * 8, middle.y - 0.8, kBowl + 0.7}, {1.6, 0.6, 0.25}, shine);
    }
    to.block({13.4, drawn_line(18.4, 10.8), 8.6}, {18.6, drawn_line(22.4, 10.8), 10.8}, 0.9, light);
    // Its arms, and the rim that goes from one of them to the other before the bowls
    for (const double x : {3.0, 29.0}) {
        to.block({x - 2.2, 10.8, 2}, {x + 2.2, 31.6, 9.6}, 0.8, blue);
        to.block({x - 2.5, 10.4, 9}, {x + 2.5, 31.8, 12}, 1, light);
        to.block({x - 1.1, 11.6, 11.7}, {x + 1.1, 30.6, 12.5}, 0.5, pale);
    }
    to.block({4.6, 29.8, 7}, {27.4, 32, 10.8}, 0.9, light);
    to.rod({{{5, 30.8, 10.8}, 0.45}, {{27, 30.8, 10.8}, 0.45}}, pale);
    // The sign on its foot
    Modeller front = to.upright({0, 32, 7});
    front.block({4.6, 0, -1}, {27.4, 6.8, 0.2}, 0.5, night);
    front.plate({{10.8, 0.8}, {21.2, 0.8}, {16, 6}}, {16, 2.4}, 0, 0.8, 0.3, grey);
    front.plate({{13, 1.4}, {19, 1.4}, {16, 4.4}}, {16, 2.3}, 0.7, 1.2, 0.3, dull);
    for (const double x : {2.6, 29.4}) front.rod({{{x, 0, 0.4}, 0.6}, {{x + (x < 16 ? 0.4 : -0.4), 6.2, 0.4}, 0.6}}, blue);
}

// Curtains of stone hang at both sides of him, and he holds them apart.
void add_merman(Modeller& to) {
    const Paint bone{15, 10, Matter::kBone}, white{15, 11, Matter::kBone, 0.88}, black = painted(PaintBox::kBlack, Matter::kRough, 0.7), eye{13, 15, Matter::kCrystal}, mouth{13, 16, Matter::kStone, 0.24}, pale{3, 3, Matter::kGlaze}, light{15, 1, Matter::kGlaze},
        mid{5, 22, Matter::kGlaze}, blue{10, 9, Matter::kGlaze}, thread{6, 17, Matter::kGlaze}, dark{6, 7, Matter::kGlaze, 0.5};
    to.inlaid().plate(rounded(4, 5, 28, 23, 2), {16, 14}, -0.4, 0.4, 0.2, dark);
    for (const double side : {-1.0, 1.0}) {
        for (int i = 3; i >= 0; i--) {
            const double x = 16 + side * (6.9 + i * 2.4), end = 22.4 - i * 0.6;
            to.rod({{{x, 5, 1}, 1.4}, {{x + side * 0.5, 13, 1.4}, 1.6}, {{x - side * 0.2, end, 1 + (i % 2) * 0.4}, 1.5}}, i % 2 ? mid : blue);
        }
    }
    for (const double side : {-1.0, 1.0}) {
        if (!to.is_fine()) break;
        for (const double far : {9.6, 11.6}) to.rod({{{16 + side * far, 8.6, 2.7}, 0.3}, {{16 + side * (far + 0.3), 18, 3.1}, 0.3}}, thread);
    }
    // The cloth above, in bows
    for (const int i : {-2, 2, -1, 1, 0}) {
        const double x = 16 + i * 5.4;
        to.rod({{{x - 3, 4, 1}, 1.2}, {{x - 1.6, 5.6, 1.8}, 1.7}, {{x + 1.6, 5.6, 1.8}, 1.7}, {{x + 3, 4, 1}, 1.2}}, i % 2 ? light : pale);
    }
    to.inlaid().block({1.6, 1.8, -1}, {30.4, 4.8, 2.9}, 1, pale);
    Modeller face = looking_up(to, {16, 13.6, 1.7});
    // His bony arms are laid around him like a ring, with a pale knuckle at every joint, and his hands end beside his head.
    for (const double side : {-1.0, 1.0}) {
        face.rod({{{side * 7.2, -2.6, 1.2}, 0.4}, {{side * 8.8, -2.2, 1.4}, 1}, {{side * 9.4, 0, 1.4}, 1.1}, {{side * 7.4, 2, 1.4}, 1.2}, {{side * 5.6, 4.2, 1.2}, 1.1}, {{side * 5, 6.2, 1.4}, 1.2}, {{side * 2.6, 8, 1.8}, 1.3}, {{0, 8.6, 2}, 1.3}}, bone);
        face.rod({{{side * 8.8, 0, 1.6}, 0.8}, {{side * 7, 0.2, 2.2}, 0.6}, {{side * 6.2, -0.6, 1.8}, 0.25}}, bone);
        for (const Dot& joint : {Dot{8.7, -2.3}, Dot{7.6, 1.8}, Dot{4.7, 6}}) face.ball({side * joint.x, joint.y, 2.2}, {0.85, 0.75, 0.55}, white);
    }
    // A broad pale dome, eyes that slant down to the nose, and a narrow face below them with a small mouth
    constexpr double kHalf = 4.7;
    Sculpted head(face, [&](double x, double y) {
        const double far = std::min(std::fabs(x) / (kHalf + 0.2), 1.0), aside = std::fabs(x);
        return 0.6 + 3 * std::sqrt(1 - far * far) + 1.7 * swell(x, y + 1.6, 4.4, 2.6) - 1 * swell(aside - 2.3, y - 2, 1.4, 0.9) + 0.7 * std::exp(-x * x) * std::clamp(y / 3, 0.0, 1.0);
    });
    head.body(kHalf, [](double x) { return -4.6 + 2.8 * std::pow(std::fabs(x) / kHalf, 3); }, [](double x) {
        const double aside = std::fabs(x);
        return aside < 2 ? 6 - 0.2 * aside * aside : aside < 3.2 ? 5.2 - (aside - 2) * 2 : 2.8 - (aside - 3.2) * 2.4;
    }, bone);
    head.inside({{-2.6, -3.1, 0}, {0, -3.4, 0}, {2.6, -3.1, 0}, {2.4, -2, 0}, {1, -1.5, 0}, {0.8, -0.4, 0}, {-0.8, -0.4, 0}, {-1, -1.5, 0}, {-2.4, -2, 0}, {-2.6, -3.1, 0}}, {0, -2.2}, white, 0.1);
    const auto eye_of = [](double more) { return Strokes{{-3.6 - more, 0.7 - more, 0}, {-2.6, 0.9 - more, 0}, {-0.9 + more, 2.4, 0}, {-1 + more, 2.9 + more, 0}, {-2.6, 2.9 + more, 0}, {-3.6 - more, 2.2, 0}, {-3.6 - more, 0.7 - more, 0}}; };
    head.two_insides(eye_of(0.45), {-2.4, 2}, black, 0.12);
    head.two_insides(eye_of(0), {-2.4, 2}, eye, 0.24);
    head.inside({{-0.9, 3.9, 0}, {0.9, 3.9, 0}, {1.1, 4.7, 0}, {0.9, 5.7, 0}, {-0.9, 5.7, 0}, {-1.1, 4.7, 0}, {-0.9, 3.9, 0}}, {0, 4.8}, mouth, 0.14);
}

}  // namespace

// The first of its two decorations is a window (windows.h).
const FloorModels kTempleModels{{add_idol, add_one_eyed, add_altar, add_temple_basin}, {nullptr, add_merman}};

}  // namespace beyond
