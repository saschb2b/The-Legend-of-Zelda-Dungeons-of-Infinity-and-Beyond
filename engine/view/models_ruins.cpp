// The ruins in the forest: birds of green stone, a throne and masks with the eyes of an insect, and drops of grey glaze.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

struct MaskTones {
    Paint face, edge, dark, eye, shine;
};

// A shield with a ridge down its middle and two slanted eyes, seen from the front. It is as wide as `size` to both sides.
void add_mask(Modeller& to, const Dot& middle, double size, const MaskTones& tones) {
    const auto at = [&](double x, double y) { return Dot{middle.x + x * size, middle.y + y * size}; };
    const auto place = [&](double x, double y, double z) { return Vector{middle.x + x * size, middle.y + y * size, z * size}; };
    const Outline shield = softened(mirrored({at(0, 1.02), at(-0.44, 0.62), at(-0.86, 0.16), at(-1, -0.34), at(-0.74, -0.76), at(0, -0.9)}, middle.x), 1);
    to.plate(shield, at(0, 0), 0, 0.24 * size, 0.14 * size, tones.face, 0.12 * size);
    to.cord(shield, 0.12 * size, 0.09 * size, tones.edge);
    for (const double side : {-1.0, 1.0}) {
        // Its eyes are large and look aside.
        const Outline around = softened({at(side * 0.16, 0.1), at(side * 0.24, -0.34), at(side * 0.56, -0.52), at(side * 0.76, -0.24), at(side * 0.62, 0.16), at(side * 0.34, 0.32)}, 2);
        const Outline hollow = side > 0 ? around : Outline(around.rbegin(), around.rend());
        to.plate(hollow, at(side * 0.46, -0.1), 0.2 * size, 0.33 * size, 0.04 * size, tones.dark);
        to.ball(place(side * 0.47, -0.1, 0.32), Vector{0.2, 0.27, 0.13} * size, tones.eye);
        to.ball(place(side * 0.4, -0.22, 0.43), Vector{0.06, 0.08, 0.04} * size, tones.shine);
        // A heavy lid
        to.rod({{place(side * 0.88, -0.3, 0.28), 0.07 * size}, {place(side * 0.56, -0.6, 0.38), 0.11 * size}, {place(side * 0.14, -0.4, 0.42), 0.1 * size}}, tones.edge);
    }
    to.rod({{place(0, -0.84, 0.28), 0.1 * size}, {place(0, -0.3, 0.42), 0.13 * size}, {place(0, 0.42, 0.42), 0.15 * size}, {place(0, 0.92, 0.26), 0.05 * size}}, tones.edge);
}

void add_mask_back(Modeller& back, const ThroneTones& tones) {
    back.plate(softened(mirrored({{16, 20}, {8.4, 17}, {5.4, 9.6}, {7.4, 3.4}, {16, 1}}, 16), 1), {16, 10}, 2.2, 2.9, 0.4, tones.dark);
    Paint lit = tones.edge;
    lit.light = 0.8;
    add_mask(back, {16, 9.4}, 8.4, {tones.frame, lit, tones.dark, tones.gem, tones.edge});
    for (const double side : {-1.0, 1.0}) {
        back.ball({16 + side * 11, 5.6, 2.6}, {1.2, 1.9, 0.9}, tones.gem);
        back.ball({16 + side * 10.8, 14.8, 2.6}, {1.1, 1.7, 0.9}, tones.gem);
    }
}

void add_masked_throne(Modeller& to) {
    const Paint stone{3, 6, Matter::kMarble}, pale{8, 0, Matter::kMarble, 0.84}, dark{9, 28, Matter::kMarble}, cloth{13, 10, Matter::kCloth, 0.9}, pad{13, 22, Matter::kCloth}, gem{13, 22, Matter::kCrystal};
    add_throne(to, {stone, pale, dark, cloth, cloth, pad, gem}, add_mask_back);
}

// The head of a bird of prey. Its crest lies back over its crown, and its feathers stand off below its cheeks.
void add_bird_head(Modeller& to) {
    const Paint pale{15, 5, Matter::kStone, 0.76}, light{11, 4, Matter::kStone, 0.86}, mid{13, 3, Matter::kStone}, green{13, 3, Matter::kStone, 0.84}, dark{4, 14, Matter::kStone}, black{4, 17, Matter::kStone, 0.8};
    add_plinth(to, dark, mid);
    to.tapered({3.4, 6, 28.6, 29.4, kPlinthHigh}, {6, 8, 26, 27, 12}, 2.4, dark, 0.4);
    // From its cheeks outwards, those further down first
    for (const int i : {0, 1, 2}) {
        for (const double side : {-1.0, 1.0}) {
            const double low = 4.6 + i * 3.8, far = 12.4 - i * 0.6;
            to.rod({{{16 + side * 5, 25.4, low + 5}, 2}, {{16 + side * (far - 3), 26.6, low + 2.6}, 2.2}, {{16 + side * far, 25.6, low + 0.4}, 1.5}, {{16 + side * (far + 0.8), 24.8, low - 1}, 0.5}}, i % 2 ? mid : green);
        }
    }
    to.ball({16, 16, 14}, {10.4, 9.8, 9.4}, mid);
    for (const int i : {-2, 2, -1, 1, 0}) {
        const double aside = i * 2.7;
        to.rod({{{16 + aside * 0.6, 24, 20}, 1.2}, {{16 + aside, 18.4, 23.4 - std::abs(i) * 0.5}, 2}, {{16 + aside * 1.4, 11, 23.6 - std::abs(i) * 1.1}, 1.9}, {{16 + aside * 1.7, 5.4, 20.4 - std::abs(i) * 1.4}, 0.6}}, i % 2 ? green : light);
    }
    for (const double side : {-1.0, 1.0}) {
        to.ball({16 + side * 5.4, 23.8, 14.4}, {3.6, 2, 2.9}, black);
        to.ball({16 + side * 5.2, 24.9, 14.8}, {2.4, 1.4, 1.7}, pale);
        to.ball({16 + side * 4.6, 25.9, 15}, {1.1, 0.8, 1.2}, black);
        // Its brows meet over the beak.
        to.rod({{{16 + side * 11.4, 20.4, 19.4}, 0.9}, {{16 + side * 7.4, 24, 18.6}, 2}, {{16 + side * 2, 26.4, 16}, 1.7}}, green);
    }
    to.rod({{{16, 23.4, 16.6}, 2.4}, {{16, 27.4, 15}, 3}, {{16, 30, 11}, 2.5}, {{16, 30.4, 7}, 1.4}, {{16, 29.6, 4.4}, 0.3}}, mid);
    to.rod({{{16, 24.6, 18.8}, 0.5}, {{16, 28.6, 17}, 0.9}, {{16, 31.4, 12.2}, 0.8}, {{16, 31.5, 8.6}, 0.3}}, pale);
    for (const double side : {-1.0, 1.0}) to.ball({16 + side * 1.8, 28.6, 15.6}, {0.6, 0.7, 0.6}, black);
}

// It sits with folded wings that have dots.
void add_sitting_bird(Modeller& to) {
    const Paint light{5, 3, Matter::kStone, 0.84}, pale{15, 17, Matter::kStone, 0.76}, mid{2, 11, Matter::kStone}, dark{5, 9, Matter::kStone}, black{10, 15, Matter::kStone, 0.8}, eye{10, 11, Matter::kCrystal},
        shine{10, 10, Matter::kCrystal};
    add_plinth(to, dark, mid);
    for (const double side : {-1.0, 1.0}) {
        for (int i = -1; i < 2; i++) to.rod({{{16 + side * 4.8 + i * 1.6, 27, 4}, 1.2}, {{16 + side * 5 + i * 2.2, 30, 3.9}, 0.9}, {{16 + side * 5 + i * 2.4, 31.2, 3.4}, 0.4}}, light);
    }
    to.ball({16, 17.4, 11}, {10.6, 10, 9.6}, mid);
    // Feathers of its breast, in rows that lie over the ones below
    for (int row = 3; row >= 0; row--) {
        for (int i = 0; i < 3 + row % 2; i++) {
            const double x = 16 + (i - (2 + row % 2) / 2.0) * 3.2, turned = (x - 16) / 10.6;
            to.ball({x, 26.2 - turned * turned * 4 - std::fabs(row - 2.4) * 0.5, 15.4 - row * 2.7}, {2, 1.1, 2.7}, row % 2 ? dark : light);
        }
    }
    for (const double side : {-1.0, 1.0}) {
        const Vector middle{16 + side * 8.6, 18.4, 11.4}, size{4.6, 9, 9};
        to.ball(middle, size, mid);
        const auto on = [&](double turn, double lean) {
            return middle + Vector{side * std::cos(turn) * std::cos(lean) * size.x, std::sin(turn) * std::cos(lean) * size.y, std::sin(lean) * size.z};
        };
        for (const auto& [turn, lean] : {std::pair{0.3, 0.9}, {1.1, 0.8}, {0.7, 0.45}, {1.3, 0.3}, {1.0, 0.0}, {-0.4, 1.0}}) to.ball(on(turn, lean), {0.9, 0.9, 0.9}, dark);
        // The edge of the wing, and the tips of its feathers
        to.rod({{on(-0.9, 0.9), 0.5}, {on(1.2, 1.25), 0.9}, {on(1.65, 0.6), 1}, {on(1.6, -0.1), 0.8}, {on(1.5, -0.8), 0.4}}, light);
    }
    to.ball({16, 16, 21}, {8.4, 7.6, 6.8}, mid);
    to.rod({{{9, 13, 26}, 0.6}, {{16, 16.4, 28.2}, 1.3}, {{23, 13, 26}, 0.6}}, dark);
    for (const double side : {-1.0, 1.0}) {
        to.ball({16 + side * 4.2, 21, 22.2}, {3.5, 2.2, 3.1}, light);
        to.ball({16 + side * 4, 22.2, 22.4}, {2.5, 1.4, 2.1}, black);
        to.ball({16 + side * 3.9, 22.8, 22.4}, {1.9, 1.1, 1.5}, eye);
        to.ball({16 + side * 3.5, 23.7, 22.9}, {0.5, 0.4, 0.4}, shine);
        to.rod({{{16 + side * 9.4, 16.4, 25.4}, 0.7}, {{16 + side * 6, 21, 25.4}, 1.6}, {{16 + side * 1.4, 23.4, 23.8}, 1.4}}, dark);
    }
    to.rod({{{16, 21, 24}, 1.6}, {{16, 24.4, 21.8}, 2.1}, {{16, 27, 17.6}, 1.5}, {{16, 27.6, 14}, 0.3}}, light);
    to.rod({{{16, 22, 25.4}, 0.4}, {{16, 25.6, 23}, 0.7}, {{16, 28.3, 18.4}, 0.4}}, pale);
}

// A mask between dark feathers
void add_owl(Modeller& to) {
    const Paint pale{3, 1, Matter::kStone, 0.64}, mid{0, 3, Matter::kStone, 0.96}, dark{9, 2, Matter::kStone}, black{9, 3, Matter::kStone, 0.8}, eye{11, 9, Matter::kCrystal}, shine{12, 8, Matter::kCrystal};
    for (const double side : {-1.0, 1.0}) {
        // Three rows that hang down beside it, the lowest one first
        for (const int row : {2, 1, 0}) {
            for (int i = 2; i >= 0; i--) {
                const double x = 16 + side * (5.4 + i * 3.3 + row * 0.5), y = 8 + row * 4.6 + i * 0.5;
                const Outline feather = softened({{x - 1.9, y + 4.6}, {x - 2.1, y - 1.4}, {x + 2.1, y - 1.4}, {x + 1.9, y + 4.6}, {x, y + 6.8}}, 1);
                to.plate(feather, {x, y + 2}, -0.4, 1.9 - row * 0.4 - i * 0.2, 0.6, (row + i) % 2 ? dark : mid, 0.4);
            }
        }
    }
    Modeller face = looking_up(to, {16, 11.6, 1.8});
    add_mask(face, {0, 0}, 9.4, {mid, pale, black, eye, shine});
}

}  // namespace

const FloorModels kRuinsModels{{add_masked_throne, add_bird_head, add_sitting_bird, add_pedestal}, {add_owl, add_drops}};

}  // namespace beyond
