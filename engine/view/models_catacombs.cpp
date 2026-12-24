// The catacombs: tombs, a skull between ribs, a prisoner's bones, and a skull in a niche.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A small house for the dead: two pillars before a dark chamber, a roof with a shield on it, and three steps
void add_vault(Modeller& to) {
    const Paint light{1, 13, Matter::kStone, 0.7}, mid{2, 2, Matter::kStone, 0.84}, roof{2, 2, Matter::kStone, 0.94}, shade{2, 18, Matter::kStone}, dark{12, 14, Matter::kStone, 0.7};
    to.block({0.8, 2.6, 0}, {31.2, 22.6, 4.8}, 0.6, shade);
    to.block({2.6, 27, 0}, {29.4, 32, 1.8}, 0.7, shade);
    to.block({4, 24, 0}, {28, 29, 3.3}, 0.7, mid);
    to.block({5.4, 21, 0}, {26.6, 25.8, 4.8}, 0.7, shade);
    for (const double x : {1.4, 25.6}) to.block({x, 3.4, 4.6}, {x + 5, 18.6, 16.4}, 0.6, shade);
    to.block({6, 3.4, 4.6}, {26, 6, 16.4}, 0.5, dark);
    to.block({6.2, 6, 4.7}, {25.8, 21, 5}, 0.2, dark);
    // Two doors of stone stand open in it.
    for (const double side : {-1.0, 1.0}) {
        to.block({side < 0 ? 6.6 : 23.4, 12, 5}, {side < 0 ? 8.6 : 25.4, 19, 15.8}, 0.4, mid);
        to.turned(16 + side * 12.2, 19.6, {{3.2, 4.4}, {3.2, 5.6}, {2.4, 6.4}, {2.6, 10}, {2.3, 14.4}, {3, 15.2}, {3, 16.2}, {0.1, 16.3}}, mid);
    }
    to.block({0, 1.6, 16}, {32, 21.6, 18.4}, 0.8, roof);
    to.tapered({1.6, 3, 30.4, 20.2, 18.2}, {4.4, 5.2, 27.6, 18, 20.6}, 0.7, mid);
    const Outline shield = oval({16, 11.6}, 7.8, 4.7, 18);
    to.plate(shield, {16, 11.6}, 20.4, 21.3, 0.5, shade);
    to.cord(shield, 21, 0.6, light);
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 3.4, 8.8, 21.4}, 0.5}, {{16, 11.7, 21.6}, 0.6}, {{16 - side * 3.4, 14.6, 21.4}, 0.5}}, mid);
}

// A coffin of stone with an arched lid. In its field lies what else belongs to the grave.
void add_coffin(Modeller& to) {
    const Paint light{1, 3, Matter::kStone, 0.6}, stone{6, 6, Matter::kStone, 0.76}, lid{6, 6, Matter::kStone, 0.84}, inner{10, 14, Matter::kStone, 1, 1}, dark{3, 10, Matter::kStone, 0.8};
    to.block({0.8, 2.8, 0}, {31.2, 32, 2.2}, 0.8, stone);
    to.block({2.6, 4.8, 2}, {29.4, 27.4, 8.4}, 0.8, inner);
    // Four pillars at its corners
    for (const double y : {6.4, 26.2}) {
        for (const double x : {4.4, 27.6}) to.turned(x, y, {{2.2, 2}, {2.2, 3}, {1.5, 3.6}, {1.5, 7}, {2, 7.6}, {2, 8.4}, {0.1, 8.5}}, stone);
    }
    const Outline arch = softened({{2.4, 28.2}, {2.4, 11}, {4.6, 6.6}, {9.4, 3.8}, {16, 3}, {22.6, 3.8}, {27.4, 6.6}, {29.6, 11}, {29.6, 28.2}}, 2);
    to.plate(arch, {16, 16}, 8.4, 11.2, 0.9, lid);
    const Outline field = softened({{6.4, 25.2}, {6.4, 13.4}, {9, 9.6}, {16, 7.8}, {23, 9.6}, {25.6, 13.4}, {25.6, 25.2}}, 2);
    to.plate(field, {16, 17}, 11, 11.3, 0.1, inner);
    to.cord(field, 11.4, 0.6, light);
    // The step before it has the sign of the house.
    to.block({8.4, 27.6, 0}, {23.6, 32, 5}, 0.8, stone);
    Modeller front = to.upright({0, 32, 5});
    front.plate(rounded(10.6, 1, 21.4, 4.6, 0.8), {16, 2.8}, -0.2, 0.3, 0.1, dark);
    front.plate({{16, 1.2}, {18.4, 2.8}, {16, 4.4}, {13.6, 2.8}}, {16, 2.8}, 0.2, 0.9, 0.3, light);
}

// He still hangs in his chains.
void add_prisoner(Modeller& to) {
    const Paint bone{13, 6, Matter::kBone, 0.86}, shade{9, 13, Matter::kBone}, dark{3, 1, Matter::kStone, 0.55}, iron{3, 2, Matter::kIron}, rim{3, 2, Matter::kStone};
    // A hollow in the wall, with a worn edge
    const Outline hollow = softened({{8.2, 22}, {7.4, 14}, {8, 6.6}, {11.4, 3.6}, {20.6, 3.6}, {24, 6.6}, {24.6, 14}, {23.8, 22}}, 2);
    to.plate(hollow, {16, 13}, 0, 0.3, 0.1, dark);
    to.cord(hollow, 0.3, 0.8, rim);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double far) { return 16 + side * far; };
        for (int i = 0; i < 3; i++) to.cord(oval({x(12.6 + (i % 2) * 0.5), 3.6 + i * 1.7}, i % 2 ? 0.6 : 1, 1.2, 8), 1.2, 0.3, iron);
        to.cord(oval({x(12.6), 8.6}, 1.7, 1.2, 10), 1.5, 0.55, iron);
        add_bone(to, {x(6), 13.6, 1.2}, {x(10.6), 17.6, 1.4}, 0.8, bone);
        add_bone(to, {x(10.8), 17, 1.5}, {x(12.6), 9.4, 1.6}, 0.7, bone);
        for (int i = 0; i < 3; i++) to.rod({{{x(12.2 + i * 0.6), 7.6, 1.6}, 0.35}, {{x(11.6 + i * 1.1), 5.6, 2}, 0.26}}, bone);
    }
    for (int i = 0; i < 5; i++) to.ball({16, 14 + i * 1.8, 1.4}, {0.9, 0.8, 0.8}, shade);
    for (int i = 0; i < 4; i++) {
        const double y = 14.4 + i * 1.8, far = 5.6 - i * 0.7;
        for (const double side : {-1.0, 1.0}) {
            to.rod({{{16 + side * 0.8, y, 2.2}, 0.5}, {{16 + side * far * 0.7, y - 0.2, 2.8}, 0.6}, {{16 + side * far, y + 1, 1.4}, 0.4}}, bone);
        }
    }
    add_skull(looking_up(to, {16, 8.6, 1.4}), {0, 0, 0}, 4.2, {bone, shade, dark});
}

// A niche with an arch over it. A skull looks out.
void add_niche(Modeller& to) {
    const Paint stone{8, 2, Matter::kStone, 0.9}, light{12, 4, Matter::kStone, 0.76}, shade{2, 12, Matter::kStone}, dark{12, 8, Matter::kStone, 0.6}, bone{14, 17, Matter::kBone, 0.76};
    to.plate(softened({{7, 21.4}, {7, 10}, {10, 7}, {22, 7}, {25, 10}, {25, 21.4}}, 1), {16, 14}, 0, 0.3, 0.1, dark);
    add_skull(looking_up(to, {16, 15, 1.2}), {0, 0, 0}, 4.4, {bone, stone, dark});
    for (const double side : {-1.0, 1.0}) {
        const auto stone_from = [&](double near, double far, double top, double bottom, double out, const Paint& paint) {
            to.block({16 + std::fmin(side * near, side * far), top, -1}, {16 + std::fmax(side * near, side * far), bottom, out}, 0.7, paint);
        };
        stone_from(8.8, 14.4, 16.6, 21.6, 2.4, shade);
        stone_from(9, 13.8, 12, 16.8, 2.1, stone);
        stone_from(8.8, 14.4, 8.4, 12.2, 2.4, shade);
        // A bone leans in each of its corners.
        add_bone(to, {16 + side * 7.2, 12.4, 1}, {16 + side * 6.2, 20, 1.6}, 0.6, stone);
    }
    // The stones of its arch, each wider at its top
    for (const int i : {-2, 2, -1, 1, 0}) {
        const auto at = [&](double turn, double far) { return Dot{16 + std::sin(turn) * far * 1.12, 13 - std::cos(turn) * far}; };
        const double middle = i * 0.6, half = 0.28;
        const Outline around = {at(middle - half, 6.6), at(middle - half, 10.4), at(middle, i ? 10.8 : 11.6), at(middle + half, 10.4), at(middle + half, 6.6)};
        to.plate(around, at(middle, 8.6), -0.5, i ? 2.6 : 3.4, 0.6, i % 2 ? stone : i ? shade : light);
    }
    to.block({1, 20.6, -1}, {31, 23.2, 4.4}, 0.8, stone);
}

}  // namespace

const FloorModels kCatacombsModels{{add_skull_slab, add_vault, add_coffin, add_pedestal}, {add_prisoner, add_niche}};

}  // namespace beyond
