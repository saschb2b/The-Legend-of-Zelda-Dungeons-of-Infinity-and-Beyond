// The ruins in the forest: a ram and an owl of green stone, a throne with the eyes of an insect, masks in niches, and drops of grey glaze.
#include <algorithm>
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

// A band of pale stone from one point to the other, and below it a mask with the eyes of an insect
void add_mask_back(Modeller& back, const ThroneTones& tones) {
    const Outline whole = softened(mirrored({{7, AllAround::is_on() ? 18.0 : 16.2}, {3, 15.6}, {1.4, 13.2}, {1, 11}, {2.2, 9}, {1.8, 7.6}, {0.2, 6}, {1.5, 3.6}, {0.2, 0.8}, {1.8, -0.4}, {4.6, 1.8}, {7, -0.6}}, 16));
    if (AllAround::is_on()) add_panel_back(back, whole, {16, 8}, 2.4, {tones.gold, tones.olive, tones.dark});
    back.plate(whole, {16, 8}, -2.4, 1, 0.9, tones.olive);
    add_two_rods(back, {{{1.4, 0.2, 1}, 0.7}, {{3.4, 2.4, 1.6}, 1.1}, {{4.6, 4.4, 1.6}, 1}, {{2.4, 6.4, 1.4}, 0.8}, {{3.4, 8.6, 1.2}, 0.6}}, tones.pale);
    add_two_rods(back, {{{2, 10.4, 1}, 0.6}, {{2.4, 12.8, 1.4}, 0.8}, {{4.6, 15.2, 1.2}, 0.6}}, tones.gold);
    back.block({6.4, -0.8, 0.4}, {25.6, 2.2, 2.8}, 0.9, tones.pale);
    back.plate(softened(mirrored({{12.6, 17}, {9, 14}, {7.4, 9.4}, {8.2, 4.6}, {11, 2.6}}, 16)), {16, 9}, 0.6, 1.9, 0.4, tones.dark);
    const Outline mask = softened(mirrored({{13.6, 16.4}, {10.4, 13.6}, {8.6, 9.6}, {9.4, 5.6}, {12, 3.8}}, 16));
    back.plate(mask, {16, 9}, 1.4, 3, 0.9, tones.gold, 0.8);
    // The pale ridge down its middle gets narrow between the eyes.
    back.plate(softened(mirrored({{15, 15.8}, {14.8, 11}, {14.4, 8}, {12.4, 6}, {13, 4.2}}, 16)), {16, 7}, 2.8, 4.6, 0.7, tones.pale, 0.3);
    add_two_plates(back, softened({{10.2, 7.4}, {12, 6}, {14.2, 7.6}, {14.8, 10.6}, {13.8, 12.8}, {11.6, 11.8}, {10.2, 9.8}}), {12.4, 9.2}, 3, 4.1, 0.3, tones.dark);
    back.plate(softened({{10.9, 8.2}, {12.1, 7.2}, {13.7, 8.4}, {14, 10.6}, {13.4, 11.7}, {11.9, 10.9}, {10.9, 9.6}}), {12.4, 9.3}, 3.8, 4.4, 0.3, tones.cloth, 0.6);
    back.plate(flipped(softened({{10.9, 8.2}, {12.1, 7.2}, {13.7, 8.4}, {14, 10.6}, {13.4, 11.7}, {11.9, 10.9}, {10.9, 9.6}}), 16), {19.6, 9.3}, 3.8, 4.4, 0.3, tones.cloth, 0.6);
    add_two_rods(back, {{{8, 3.4, 1.8}, 0.3}, {{6.7, 4.8, 2.4}, 0.95}, {{5.4, 6.6, 1.8}, 0.35}}, tones.fold);
    add_two_rods(back, {{{4.8, 10.8, 1.6}, 0.3}, {{5.8, 12.4, 2.2}, 0.95}, {{7.2, 14.2, 1.6}, 0.35}}, tones.fold);
}

void add_masked_throne(Modeller& to) {
    const Paint pale{8, 0, Matter::kMarble, 0.9}, green{8, 2, Matter::kMarble}, dark_green{1, 2, Matter::kMarble}, dark{0, 0, Matter::kMarble}, cloth{7, 4, Matter::kCloth, 0.96}, fold{7, 5, Matter::kCloth}, deep{7, 3, Matter::kCloth};
    add_throne(to, {pale, green, dark_green, dark, cloth, fold, deep}, add_mask_back);
}

// The head of a ram. Its horns come from its brow, go down beside it, and their ends lie before it.
void add_ram(Modeller& to) {
    const Paint pale{4, 3, Matter::kStone, 0.92}, light{5, 2, Matter::kStone, 0.96}, mid{4, 2, Matter::kStone}, dark{14, 0, Matter::kStone}, black{10, 0, Matter::kStone, 0.8};
    to.block({0.6, 5, 0}, {31.4, 32, 3}, 0.9, dark);
    add_under(to, {1.2, 5.6, 30.8, 31.6, 2.6}, {3, 6, 29, 20, 13.6}, 2, dark);
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_ram_back(on, {light, mid, dark});
    on.plate(softened({{3, 31.4}, {0.6, 28}, {0.6, 4}, {4, 0.8}, {28, 0.8}, {31.4, 4}, {31.4, 28}, {29, 31.4}}), {16, 16}, -0.3, 0.6, 0.8, dark);
    on.plate(softened({{5, 26}, {3.6, 12}, {8, 5}, {24, 5}, {28.4, 12}, {27, 26}}), {16, 16}, 0.2, 1, 0.4, black);
    // The horns, thick where they come to the front, with rings around them
    add_two_rods(on, {{{9, 3.4, 1.6}, 1.4}, {{6, 2.6, 2}, 1.8}, {{3, 5.4, 1.4}, 1.8}, {{2, 11, 0.8}, 1.6}, {{2, 18, 1}, 1.8}, {{3.4, 24.6, 2}, 2.3}, {{7.4, 27.8, 2.8}, 2.3}, {{12.6, 28, 2.8}, 1.4}}, mid);
    add_two_rods(on, {{{7.6, 2.4, 3.6}, 0.4}, {{4.6, 3.4, 3.6}, 0.7}, {{2.9, 6, 3.1}, 0.4}}, pale);
    add_two_rods(on, {{{2.4, 19, 2.8}, 0.4}, {{4, 24.8, 4.2}, 0.8}, {{7.8, 27.4, 5}, 0.9}, {{12.4, 27.6, 4.2}, 0.6}}, pale);
    for (const Dot& at : {Dot{2, 14.6}, {2.6, 20.4}, {5.2, 26.2}, {9.6, 27.9}}) {
        const double lies = at.y > 24;
        add_two_rods(on, {{{at.x - (lies != 0 ? 0.9 : 1.5), at.y + (lies != 0 ? 1.8 : 0.3), 2.4}, 0.22}, {{at.x + 0.2, at.y, 4.4 + lies}, 0.26}, {{at.x + (lies != 0 ? 1.2 : 1.6), at.y - (lies != 0 ? 1.8 : 0.4), 2.4}, 0.22}}, dark);
    }
    // Folds of its neck, one below the other
    for (const int i : {1, 0}) add_two_rods(on, {{{5 + i * 1.2, 15.6 + i, 1.2}, 0.7}, {{5.6 + i * 1.4, 19 + i * 0.6, 1.8}, 1}, {{7.8 + i * 1.6, 22 - i * 0.2, 1.8}, 1}, {{11.4 + i * 0.4, 23.8 - i, 1.4}, 0.7}}, i ? light : mid);
    // Its brow is a fan of locks that runs out to both sides over the eyes.
    on.plate(softened(mirrored({{14.4, 16.4}, {10.8, 12.4}, {8.2, 10.4}, {4.6, 9}, {4.6, 7.4}, {8.8, 6.8}, {9.2, 3.8}, {11.6, 1.4}}, 16)), {16, 7.4}, 0.4, 3.6, 1.4, light, 1.4);
    add_two_rods(on, {{{4.8, 8.4, 2.6}, 0.7}, {{9, 9.6, 4}, 1.2}, {{12, 12.6, 4.6}, 1.4}, {{15, 15.8, 4.4}, 1}}, light);
    add_two_rods(on, {{{8.6, 9.2, 5}, 0.35}, {{11.4, 11.4, 5.8}, 0.6}, {{14, 14.4, 5.8}, 0.4}}, pale);
    add_two_rods(on, {{{10.6, 3.6, 3}, 0.4}, {{10.8, 6.2, 4.2}, 0.6}, {{11.6, 9.2, 4.6}, 0.35}}, mid);
    add_two_rods(on, {{{13, 4, 4}, 0.5}, {{13.1, 7.4, 5.2}, 0.85}, {{13.8, 11.4, 5.4}, 0.4}}, pale);
    on.rod({{{16, 2, 3.6}, 0.5}, {{16, 7, 5.4}, 0.9}, {{16, 12.8, 5.8}, 0.5}}, pale);
    // Small eyes far down in their hollows, and cheeks
    add_two_plates(on, softened({{4.8, 10.8}, {7.8, 10.6}, {10.8, 13.4}, {10.4, 14.4}, {7, 13.2}}), {7.8, 12.2}, 1.4, 2.2, 0.3, black);
    add_two_rods(on, {{{7.6, 14.2, 2.4}, 0.8}, {{9.4, 16, 3.2}, 1.3}, {{12, 17.2, 3.2}, 1}}, light);
    add_two_rods(on, {{{8, 14.2, 3.4}, 0.3}, {{9.8, 15.7, 4.6}, 0.5}, {{11.6, 16.6, 4.4}, 0.3}}, pale);
    // The long muzzle with its nostrils
    on.plate(softened(mirrored({{15, 30.4}, {14, 28}, {13.2, 24}, {12.4, 20.6}, {13.2, 15}}, 16)), {16, 21}, 1, 5.4, 1.8, light, 0.8);
    on.rod({{{16, 20.8, 6.2}, 0.6}, {{16, 24, 6.4}, 1}, {{16, 28.6, 5.6}, 0.5}}, pale);
    add_two_rods(on, {{{14.3, 15.8, 5.8}, 0.4}, {{14.2, 18.4, 5.9}, 0.5}}, black);
    on.rod({{{13, 19.9, 5.2}, 0.3}, {{16, 20, 6.2}, 0.36}, {{19, 19.9, 5.2}, 0.3}}, dark);
}

// An owl that sits and folds its spotted wings before it
void add_sitting_owl(Modeller& to) {
    const Paint pale{10, 8, Matter::kStone, 0.92}, light{8, 1, Matter::kStone, 0.96}, mid{7, 2, Matter::kStone}, dark{9, 4, Matter::kStone}, black{8, 0, Matter::kStone, 0.8}, eye{10, 10, Matter::kCrystal}, deep{10, 11, Matter::kCrystal};
    to.block({1.4, 5.2, 0}, {30.6, 31.6, 2.4}, 0.9, black);
    if (Sculpture::show(Sculpture::kOwl, to)) return;
    add_under(to, {1.8, 5.6, 30.2, 30.6, 2}, {3, 6, 29, 20, 13.6}, 2, dark);
    Modeller on = as_statue(to);
    if (AllAround::is_on()) add_owl_back(on, {light, mid, dark});
    on.plate(softened({{13.4, 30.6}, {5.6, 30}, {2.2, 25}, {0.7, 20}, {0.8, 6}, {4, 1.4}, {9, 0.4}, {23, 0.4}, {28, 1.4}, {31.2, 6}, {31.3, 20}, {29.8, 25}, {26.4, 30}, {18.6, 30.6}}), {16, 15}, -0.8, 0.6, 1, dark);
    // The hood over its head
    on.rod({{{7, 2.2, 1.2}, 1.2}, {{12, 1.6, 2}, 1.4}, {{20, 1.6, 2}, 1.4}, {{25, 2.2, 1.2}, 1.2}}, light);
    on.rod({{{8, 3.3, 1.8}, 0.6}, {{16, 3, 2.6}, 0.7}, {{24, 3.3, 1.8}, 0.6}}, mid);
    add_two_balls(on, {5.2, 3.9, 1}, {3, 2.3, 1.9}, light);
    add_two_rods(on, {{{2, 6.6, 0.8}, 0.9}, {{1.7, 10.4, 1}, 1}, {{2.4, 13.4, 1.2}, 0.9}}, mid);
    on.plate(softened({{7.6, 13}, {7.4, 5}, {24.6, 5}, {24.4, 13}}), {16, 9}, 0, 2.4, 1, dark, 1);
    on.plate(softened(mirrored({{14.2, 12.4}, {13.8, 8.4}, {12, 6.4}, {14, 4.8}}, 16)), {16, 8}, 2.4, 4, 0.7, mid, 0.4);
    on.ball({16, 5.7, 3.8}, {1.4, 0.9, 0.7}, light);
    // Square dark eyes with a violet light in them, below pale lids
    add_two_plates(on, softened({{8.2, 13}, {8, 9}, {13.6, 9}, {13.6, 13}}), {10.9, 11}, 2.4, 3.6, 0.4, black);
    add_two_plates(on, softened({{9.6, 12.2}, {9.6, 9.8}, {12.4, 9.8}, {12.4, 12.2}}), {11, 11}, 3.4, 4, 0.3, deep);
    add_two_balls(on, {11, 10.5, 3.9}, {1.1, 0.8, 0.5}, eye);
    add_two_rods(on, {{{8, 9.8, 3.2}, 0.5}, {{9.6, 8.5, 4.2}, 0.8}, {{12.4, 8.5, 4.2}, 0.8}, {{13.8, 9.6, 3.4}, 0.45}}, pale);
    // Its beak is long and hangs between the wings.
    on.plate(softened({{14.6, 25}, {14.4, 15}, {11, 15}, {8, 17.6}, {12.6, 22.6}, {13.4, 25.6}, {18.6, 25.6}, {19.4, 22.6}, {24, 17.6}, {21, 15}, {17.6, 15}, {17.4, 25}}), {16, 20.4}, 0.4, 1.2, 0.3, black);
    on.plate(softened(mirrored({{15.4, 24.6}, {14.2, 22}, {12.9, 19}, {13.1, 16.8}, {14.7, 14.6}, {14.9, 12.2}}, 16)), {16, 18}, 1, 4.6, 1.5, light, 1);
    on.rod({{{16, 13, 5}, 0.4}, {{16, 17.4, 6.4}, 0.9}, {{16, 21.6, 5}, 0.35}}, pale);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double at) { return 16 + side * (16 - at); };
        // A wing: its shoulder, its edge, and rows of spots on it
        const Outline wing = softened({{4.2, 24.6}, {2, 20.6}, {1, 16.6}, {3.4, 13.4}, {5.6, 14.6}, {8.8, 18}, {13.2, 22.6}, {13.4, 24.4}, {9, 25.6}});
        on.plate(side < 0 ? wing : flipped(wing, 16), {x(6.4), 20}, 0.6, 3, 1.2, mid, 0.9);
        const Outline spotted = softened({{5, 23.8}, {3.8, 20.4}, {6.6, 16.8}, {12.8, 23}, {12.4, 24}, {8.6, 24.8}});
        on.plate(side < 0 ? spotted : flipped(spotted, 16), {x(7.6), 21.6}, 2.6, 4, 0.7, light, 0.6);
        for (const Dot& spot : {Dot{6.4, 18.8}, {8.4, 19.6}, {5.2, 20.6}, {7.2, 21.2}, {9.4, 21.6}, {6, 23}, {8.2, 23.4}, {10.6, 23}}) on.ball({x(spot.x), spot.y, 4.4}, {0.62, 0.62, 0.4}, dark);
        on.rod({{{x(1.4), 17.6, 2.4}, 0.8}, {{x(3.2), 18.8, 3.4}, 1}, {{x(5.2), 16.8, 3.8}, 0.9}, {{x(4.8), 13.8, 2.8}, 0.6}}, pale);
        // Three toes, and the foot that they stand on
        on.block({x(10) - 2.8, 27.6, -0.5}, {x(10) + 2.8, 31, 2.6}, 0.8, mid);
        for (const double toe : {8.3, 10.0, 11.7}) on.rod({{{x(toe), 24.8, 2.6}, 0.7}, {{x(toe), 27, 3.4}, 0.95}, {{x(toe), 28.8, 2.8}, 0.6}}, light);
    }
}

// A mask that looks out of a niche with eight corners. Its brow and the tip of its nose are pale, its eyes lie aslant in dark sockets, and under its pointed
// chin the folds of a thick neck lie one above the other.
void add_mask(Modeller& to) {
    const Paint pale{2.5, 1.5, Matter::kStone}, light{8.5, 9.5, Matter::kStone}, mid{2.5, 15.5, Matter::kStone}, black = painted(PaintBox::kBlack, Matter::kRough, 0.6);
    const Paint eye{12.5, 9.5, Matter::kCrystal, 0.62};
    constexpr double kMiddle = 16, kLeft = 4.4, kTop = 3.3;
    to.inlaid().plate(mirrored({{kLeft, 24}, {kLeft, 9.4}, {9.2, kTop + 0.7}}, kMiddle), {kMiddle, 14}, -1.5, -0.3, 0.1, black);
    // The folds of the neck, from the lowest one up, for each hangs over the next
    const auto fold = [&](const Outline& left, const Dot& middle, double front, const Paint& paint) {
        to.inlaid().plate(left, middle, -0.8, front, 1.3, paint, 0.7);
        to.inlaid().plate(flipped(left, kMiddle), {2 * kMiddle - middle.x, middle.y}, -0.8, front, 1.3, paint, 0.7);
    };
    to.plate(softened({{14.7, 19.6}, {17.3, 19.6}, {17.8, 22}, {17.2, 24}, {14.8, 24}, {14.2, 22}}), {kMiddle, 22}, -0.8, 1.9, 0.9, mid, 0.4);
    fold(softened({{6.8, 19.4}, {13.4, 19.6}, {14, 21.6}, {12.9, 23.8}, {8.2, 24}, {6.4, 22}}), {10, 21.8}, 2.0, mid);
    fold(softened({{6.2, 13.4}, {9.4, 14.2}, {13.6, 17.4}, {13, 19.2}, {8, 19.2}, {6, 17.2}}), {9.4, 16.8}, 3.0, mid);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double at) { return kMiddle + side * (kMiddle - at); };
        to.rod({{{x(7), 20.6, 1.5}, 0.3}, {{x(9), 20.2, 2.4}, 0.5}, {{x(11.4), 20.2, 2.4}, 0.5}, {{x(13.2), 20.7, 1.6}, 0.3}}, light);
        to.rod({{{x(6.4), 15.1, 2.2}, 0.3}, {{x(8), 15.6, 3.2}, 0.5}, {{x(10), 16.2, 3.5}, 0.5}, {{x(11.6), 17.3, 3.1}, 0.3}}, light);
        // The rim of the niche, from its foot to the middle of its top
        to.rod({{{x(kLeft), 23.3, 0.6}, 1.05}, {{x(kLeft), 16, 0.6}, 1.05}, {{x(kLeft), 9.8, 0.6}, 1.05}, {{x(kLeft + 0.5), 8.6, 0.6}, 1.05}, {{x(8.2), 3.9, 0.6}, 1.05}, {{x(9.4), kTop, 0.6}, 1.05}, {{kMiddle, kTop, 0.6}, 1.05}}, mid);
    }
    Modeller face = looking_up(to, {kMiddle, 11.4, 0.5});
    constexpr double kHalf = 10.8;
    Sculpted head(face, [&](double x, double y) {
        const double aside = std::fabs(x), far = std::min(aside / (kHalf + 0.8), 1.0);
        const double nose = std::exp(-x * x / 2.6) * std::clamp((y + 4.5) / 6, 0.0, 1.0);
        return 1.0 + 3.6 * std::sqrt(1 - far * far * far * far) + 0.7 * swell(x, y + 6, 4.5, 2.6) - 1.3 * swell(aside - 3.7, y + 1.8, 2.3, 2.4) + 1.5 * nose + 0.5 * swell(aside - 7.4, y + 0.6, 2, 3);
    });
    const auto below = [](double x) { return 6.6 - std::max(std::fabs(x) - 1.2, 0.0) * 0.62; };
    head.body(kHalf, [](double x) { return -7.4 + std::max(std::fabs(x) - 6, 0.0) * 0.96; }, below, light);
    // Pale on its brow, down to between the eyes, and on the tip of its nose
    face.surface(to.is_fine() ? 12 : 6, to.is_fine() ? 8 : 4, {pale.column, pale.row, pale.matter, 1, 1, 0}, [&](double across, double down) {
        const double x = (2 * across - 1) * (0.25 + 4.7 * std::pow(1 - down, 1.7)), y = -7.1 + 5.9 * down;
        return Vector{x, y, head.high(x, y) + 0.12};
    });
    head.patch({0, 2.6}, 0.8, 1.4, pale, 0.12);
    constexpr double kAslant = 0.6;
    head.two_patches({-3.7, -1.9}, 2.9, 3, mid, 0.18, -kAslant);
    head.two_patches({-3.5, -1.7}, 2.15, 2.4, black, 0.26, -kAslant);
    for (const double side : {-1.0, 1.0}) {
        const double high = head.high(3.5, -1.7);
        Outline around;
        for (const Dot& dot : oval({0, 0}, 1.5, 1.8, to.is_fine() ? 14 : 8)) around.push_back({dot.x * std::cos(kAslant) - dot.y * std::sin(kAslant) + 3.5, dot.x * std::sin(kAslant) + dot.y * std::cos(kAslant) - 1.7});
        face.inlaid().plate(side > 0 ? around : flipped(around, 0), {side * 3.5, -1.7}, high - 0.6, high + 0.5, 0.5, eye, 0.4);
    }
}

}  // namespace

const FloorModels kRuinsModels{{add_masked_throne, add_ram, add_sitting_owl, add_ruins_pedestal}, {add_mask, add_knotted_roots}};

}  // namespace beyond
