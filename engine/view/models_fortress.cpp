// The fortress: a wizard, a knight with horns, an ogre, hands that hold an orb, and two faces with red eyes.
#include <cmath>
#include <vector>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// He raises his hands for a spell.
void add_wizard(Modeller& to) {
    const Paint white{15, 2, Matter::kStone, 0.66}, grey{13, 5, Matter::kStone, 0.9}, skin{12, 8, Matter::kStone, 0.8}, red{4, 9, Matter::kCloth}, hem{10, 24, Matter::kCloth}, robe{9, 14, Matter::kCloth, 0.86},
        shade{4, 12, Matter::kCloth}, dark{12, 12, Matter::kStone}, stone{0, 30, Matter::kStone}, edge{4, 23, Matter::kStone, 0.9};
    add_plinth(to, stone, edge);
    // Wide sleeves, with the red lining at their ends
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 3.4, 17, 16}, 2.6}, {{16 + side * 8.4, 18, 17.4}, 2.8}, {{16 + side * 11.4, 16.4, 20.4}, 2.9}}, robe);
        to.rod({{{16 + side * 11, 17.4, 19}, 2.6}, {{16 + side * 11.6, 16.6, 21.2}, 2.6}}, red);
    }
    to.turned(16, 17, {{10.6, kPlinthHigh}, {10.4, 5}, {8.6, 8}, {7, 12}, {6, 15.4}, {4.4, 17.8}, {2.4, 18.8}, {0.1, 19}}, shade, 0.9);
    for (const double turn : {-1.3, -0.8, 0.8, 1.3}) {
        const auto at = [&](double far, double z) { return Vector{16 + std::sin(turn) * far, 17 + std::cos(turn) * far * 0.9, z}; };
        to.rod({{at(4.6, 16.6), 0.9}, {at(7.4, 10.6), 1.3}, {at(10.2, 4.4), 1.5}}, robe);
    }
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 2.6, 20.4, 17}, 0.6}, {{16 + side * 2.4, 23, 11.4}, 0.8}, {{16 + side * 4, 26, 3.8}, 1}}, hem);
    // His face below the white hood, and his beard
    to.ball({16, 16.4, 21.6}, {4.7, 4.4, 4.6}, skin);
    to.ball({16, 15, 23.2}, {5.3, 4.9, 3.8}, grey);
    for (const int i : {-2, 2, -1, 1, 0}) to.rod({{{16 + i * 1.7, 19, 24.6 - std::abs(i) * 0.6}, 0.8}, {{16 + i * 1.9, 15.6, 26.6 - std::abs(i) * 0.7}, 1.2}, {{16 + i * 1.5, 11, 25 - std::abs(i) * 0.6}, 0.6}}, white);
    to.rod({{{11, 17.4, 21}, 0.8}, {{12.8, 19.4, 24}, 1.1}, {{16, 20.4, 25}, 1.2}, {{19.2, 19.4, 24}, 1.1}, {{21, 17.4, 21}, 0.8}}, grey);
    for (const double side : {-1.0, 1.0}) {
        to.ball({16 + side * 1.9, 20.5, 22.2}, {1.1, 0.7, 0.9}, dark);
        to.rod({{{16 + side * 3.2, 20.2, 24}, 0.35}, {{16 + side * 0.8, 21, 23}, 0.5}}, white);
    }
    for (const int i : {-2, 2, -1, 1, 0}) to.rod({{{16 + i * 1.2, 20.4, 19.6}, 0.9}, {{16 + i * 1.1, 22.6, 15.4}, 1.1}, {{16 + i * 0.6, 24, 11 + std::abs(i) * 1.4}, 0.4}}, i % 2 ? grey : white);
    for (const double side : {-1.0, 1.0}) {
        const double x = 16 + side * 11.8;
        to.ball({x, 16, 23}, {1.9, 1.8, 1.9}, skin);
        for (int i = -1; i < 3; i++) to.rod({{{x + i * 0.9, 16, 24.2}, 0.7}, {{x + i * 1.5, 14.4 + std::abs(i) * 0.4, 27.4 - std::abs(i) * 0.5}, 0.4}}, skin);
    }
}

// The shield of a knight, seen from the front: wide at its top, with a cross and two rings
void add_shield(Modeller to, const Paint& frame, const Paint& light, const Paint& field) {
    const Outline outline = softened({{-6, 6.6}, {-6.4, -5.6}, {0, -7}, {6.4, -5.6}, {6, 6.6}, {0, 9.4}}, 1);
    to.plate(outline, {0, 0.6}, 0, 1.8, 0.8, field, 0.8);
    to.cord(outline, 1.4, 0.95, frame);
    to.rod({{{0, -6, 2.4}, 0.6}, {{0, 1, 3}, 0.7}, {{0, 8.4, 2.2}, 0.6}}, frame);
    to.rod({{{-5.6, -1.4, 2.2}, 0.6}, {{0, -1.4, 3}, 0.6}, {{5.6, -1.4, 2.2}, 0.6}}, frame);
    for (const double side : {-1.0, 1.0}) to.cord(oval({side * 2.9, 3.6}, 1.5, 1.8, 10), 2.4, 0.4, light);
    to.ball({0, -1.4, 3.2}, {1.6, 1.6, 1.1}, light);
}

void add_knight(Modeller& to) {
    const Paint light{14, 2, Matter::kArmour, 0.8}, steel{12, 2, Matter::kArmour}, dark{3, 4, Matter::kArmour}, plume{14, 4, Matter::kCloth, 0.8}, blade{4, 6, Matter::kSteel, 0.86}, glow{3, 13, Matter::kGold},
        hilt{2, 18, Matter::kGold}, frame{23, 13, Matter::kGold}, pale{22, 14, Matter::kGold, 0.9}, eye{12, 10, Matter::kCrystal}, stone{0, 30, Matter::kStone}, edge{4, 29, Matter::kStone, 0.9};
    add_plinth(to, stone, edge);
    for (const double side : {-1.0, 1.0}) {
        to.tapered({16 + side * 4 - 3, 14, 16 + side * 4 + 3, 26, kPlinthHigh}, {16 + side * 3.4 - 2.4, 14, 16 + side * 3.4 + 2.4, 21, 9}, 1.2, dark);
        to.ball({16 + side * 4, 24, 4.6}, {2.8, 4, 2.2}, steel);
    }
    to.tapered({8.6, 11.4, 23.4, 22, 8}, {6.8, 10.4, 25.2, 21.6, 17}, 3, dark, 0.6);
    to.tapered({11, 13, 21, 23.4, 9}, {10, 12, 22, 23.6, 16.6}, 2.4, steel, 0.6);
    // Horns that bend up from his helmet
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 4, 14, 22}, 1.7}, {{16 + side * 8.4, 13, 22.6}, 1.8}, {{16 + side * 10.8, 11.6, 25.4}, 1.3}, {{16 + side * 10.4, 10.6, 28.6}, 0.3}}, steel);
    for (const double side : {-1.0, 1.0}) to.ball({16 + side * 9.4, 16.4, 16.8}, {4, 4.2, 3.6}, steel);
    to.ball({16, 15.6, 21.6}, {5.4, 5.2, 5.2}, dark);
    to.ball({16, 14.6, 23}, {5.2, 4.8, 4.2}, steel);
    to.rod({{{16, 9.6, 23.4}, 0.8}, {{16, 13.4, 27.4}, 1.7}, {{16, 18.4, 26.6}, 1.5}, {{16, 20.8, 22.6}, 0.7}}, plume);
    for (const double side : {-1.0, 1.0}) {
        to.ball({16 + side * 2.4, 20.2, 21.6}, {1.5, 0.8, 0.9}, eye);
        to.rod({{{16 + side * 4.8, 18.6, 23.2}, 0.6}, {{16 + side * 0.9, 20.8, 22.4}, 0.8}}, light);
        to.rod({{{16 + side * 4.4, 18.6, 19.4}, 0.8}, {{16 + side * 1.6, 21, 17.8}, 0.9}}, steel);
    }
    // His sword stands before him in one hand.
    to.rod({{{8, 18, 15.4}, 2.1}, {{6, 23.4, 12.4}, 2}, {{5.4, 26, 11}, 1.8}}, steel);
    Modeller sword = to.upright({4.6, 26.6, 26});
    sword.plate({{-1.9, 14.4}, {-1.9, 3}, {0, -0.8}, {1.9, 3}, {1.9, 14.4}}, {0, 8}, -0.8, 0.4, 0.3, glow);
    sword.plate({{-1.1, 14.4}, {-1.1, 3}, {0, 0.8}, {1.1, 3}, {1.1, 14.4}}, {0, 8}, -0.2, 1, 0.4, blade, 0.2);
    sword.rod({{{-4, 13.4, 0.4}, 0.7}, {{0, 15.2, 0.8}, 1}, {{4, 13.4, 0.4}, 0.7}}, hilt);
    sword.rod({{{0, 15, 0.4}, 0.8}, {{0, 19.4, 0.4}, 0.8}}, hilt);
    sword.ball({0, 20.4, 0.4}, {1.2, 1.2, 1.2}, glow);
    to.ball({5, 27.2, 9}, {2, 1.6, 1.8}, dark);
    // It leans a little, so that one sees it from above.
    add_shield(to.leaning({23.6, 25.8, 12}, 0.5), frame, pale, dark);
}

void add_ogre(Modeller& to) {
    const Paint light{15, 4, Matter::kStone, 0.88}, skin{12, 5, Matter::kStone}, shade{5, 17, Matter::kStone, 0.9}, red{3, 10, Matter::kCloth}, collar{4, 8, Matter::kCloth}, eye{4, 8, Matter::kCrystal},
        cloth{15, 22, Matter::kCloth}, fold{15, 19, Matter::kCloth}, foot{4, 26, Matter::kStone}, black{8, 14, Matter::kStone}, stone{2, 24, Matter::kStone}, edge{12, 28, Matter::kStone, 0.9};
    add_plinth(to, stone, edge);
    // His cape stands around him in folds.
    const auto cape = [](double across, double below) {
        const double turn = (across - 0.5) * 3.9, wave = (0.3 + 0.9 * below) * std::sin(turn * 7), wide = 12.4 + 2.4 * below + wave;
        return Vector{16 + std::sin(turn) * wide, 15 - std::cos(turn) * (6.4 + 3 * below + wave), 22 - 18.8 * below - (turn * turn) * 0.9 * (1 - below)};
    };
    to.surface(to.is_fine() ? 36 : 14, to.is_fine() ? 5 : 2, red, cape);
    std::vector<Modeller::Knot> top;
    for (int i = 0; i <= 12; i++) top.push_back({cape(i / 12.0, 0), 0.8});
    to.rod(top, collar);
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 4.6, 18, 6}, 3.4}, {{16 + side * 6, 24, 5.4}, 3}, {{16 + side * 6.4, 28.4, 4.8}, 2.4}}, shade);
    to.ball({16, 16.6, 11}, {10, 7.8, 8}, shade);
    // The cloth before his belly
    to.surface(to.is_fine() ? 10 : 5, 4, cloth, [](double across, double below) {
        const double x = (across - 0.5) * 2, wide = 4 + 3.4 * below;
        return Vector{16 + x * wide, 24.6 + 3.6 * below - x * x * 1.6 + 0.35 * std::cos(x * 9), 13.4 - 9 * below};
    });
    for (const double x : {-0.5, 0.0, 0.5}) to.rod({{{16 + x * 7.4, 25.2 - x * x, 12.6}, 0.35}, {{16 + x * 14, 29 - x * x * 2, 5}, 0.6}}, fold);
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 8, 16, 16}, 3.4}, {{16 + side * 12, 20, 12}, 3.4}, {{16 + side * 12.4, 25, 8}, 2.9}, {{16 + side * 10.6, 27.6, 6.4}, 2.6}}, skin);
        for (int i = 0; i < 3; i++) to.ball({16 + side * (8.6 + i * 1.9), 29.4 - i * 0.4, 5.4}, {1.2, 1.4, 1.5}, light);
        for (int i = -1; i < 2; i++) to.ball({16 + side * 6 + i * 1.9, 30.6, 3.6}, {1.1, 1.2, 1}, foot);
    }
    // Horns, and a head between his shoulders
    for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 4.4, 15, 21.6}, 1.9}, {{16 + side * 7.6, 14.4, 23.4}, 1.7}, {{16 + side * 8.4, 13, 26.4}, 1}, {{16 + side * 7, 12, 28.4}, 0.3}}, light);
    to.ball({16, 17, 19.4}, {6.6, 6, 6.2}, skin);
    to.block({10.6, 19, 14.2}, {21.4, 25, 18}, 1.9, shade, 0.4);
    to.block({11.6, 21, 16.4}, {20.4, 25.3, 17.6}, 0.6, black);
    for (const double side : {-1.0, 1.0}) {
        to.tapered({16 + side * 3.4 - 0.9, 24, 16 + side * 3.4 + 0.9, 25.8, 16}, {16 + side * 3.4 - 0.3, 25, 16 + side * 3.4 + 0.3, 25.8, 20}, 0.4, light);
        to.ball({16 + side * 2.9, 22, 20.6}, {1.5, 0.9, 1}, eye);
        to.rod({{{16 + side * 6.2, 19, 22.4}, 1.1}, {{16 + side * 3.6, 21.4, 23.6}, 1.5}, {{16 + side * 0.8, 23, 21.8}, 1.2}}, skin);
    }
    to.ball({16, 23.6, 19}, {1.8, 1.7, 1.4}, light);
}

// Two arms grow out of a slab of iron and hold a ring with an orb in it.
void add_orb(Modeller& to) {
    const Paint light{8, 19, Matter::kMarble, 0.62}, grey{10, 21, Matter::kMarble, 0.92}, dark{5, 29, Matter::kMarble}, orb{14, 7, Matter::kCrystal}, shine{15, 5, Matter::kCrystal}, stone{13, 20, Matter::kStone},
        plate{5, 29, Matter::kStone}, edge{10, 21, Matter::kStone, 0.86}, foot{13, 20, Matter::kStone};
    to.block({0.6, 3, 0}, {31.4, 32, 2.6}, 0.9, foot);
    to.tapered({2, 4.4, 30, 30.8, 2.4}, {3.4, 5.6, 28.6, 27.4, 6.4}, 0.8, plate);
    to.block({5, 7, 6.2}, {27, 25.8, 7}, 0.4, stone);
    to.cord(rounded(4.4, 6.6, 27.6, 26.4, 0.9), 6.6, 0.5, edge);
    for (const double side : {-1.0, 1.0}) to.turned(16 + side * 8.4, 20.6, {{3.6, 6.6}, {3.8, 7.6}, {3, 8.4}, {2.4, 9}, {0.1, 9.2}}, dark);
    // The far fingers, the orb in its ring, and those before it
    for (const double side : {-1.0, 1.0}) {
        to.rod({{{16 + side * 8.4, 20.4, 8.4}, 2.1}, {{16 + side * 10.8, 18.4, 12.4}, 1.8}, {{16 + side * 10.2, 15.6, 16.4}, 2}}, grey);
        for (int i = 0; i < 2; i++) to.rod({{{16 + side * 10, 14.4 - i * 2, 17.4}, 1.1}, {{16 + side * 9.4, 11.0 - i * 2, 20.6}, 0.9}, {{16 + side * 7, 9.8 - i * 1.6, 23}, 0.4}}, dark);
    }
    Modeller ring = to.laid({16, 14, 19}, {0, 0.86, -0.5}, {0, 0.5, 0.86});
    ring.ball({0, 0, 0}, {6.9, 6.2, 5.6}, orb);
    ring.ball({-1.6, -2.4, 4.7}, {2.2, 0.9, 0.7}, shine);
    ring.cord(oval({0, 0}, 7.6, 6.8, 22), 1.4, 1.1, grey);
    ring.cord(oval({0, 0}, 7.4, 6.6, 22), 2.3, 0.4, light);
    for (const double side : {-1.0, 1.0}) {
        for (int i = 0; i < 3; i++) to.rod({{{16 + side * 10.6, 17.2 + i * 1.2, 16.4 - i * 0.8}, 1.2}, {{16 + side * (9.6 - i * 0.8), 18.6 + i * 1.5, 20.4 - i * 1.4}, 1}, {{16 + side * (6.6 - i * 0.8), 18.4 + i * 1.7, 23 - i * 1.6}, 0.45}}, i == 1 ? grey : light);
    }
}

struct FaceTones {
    Paint light, mid, dark, black, eye;
};

// Two slanted eyes below heavy brows, seen from the front
void add_glare(Modeller& face, const FaceTones& tones, double apart, double drop) {
    for (const double side : {-1.0, 1.0}) {
        const Outline around = softened({{side * apart - side * 3.4, 1.4}, {side * apart - side * 2.4, -0.6}, {side * apart + side * 2.6, -2.8}, {side * apart + side * 3.2, -0.4}, {side * apart + side * 0.4, 2.4}}, 1);
        face.plate(side > 0 ? around : Outline(around.rbegin(), around.rend()), {side * apart, 0}, 1, 2.2, 0.2, tones.black);
        face.ball({side * apart, 0, 2.2}, {2.5, 1.5, 1.1}, tones.eye);
        face.rod({{{side * (apart + 5), -5.4, 1.4}, 1}, {{side * (apart + 0.6), -3.2, 3.2}, 1.7}, {{side * 1.6, drop, 3.8}, 1.4}}, tones.light);
    }
}

// A face with horns that end in the wall
void add_horned_face(Modeller& to) {
    const FaceTones tones{{3, 1, Matter::kStone, 0.76}, {6, 5, Matter::kStone}, {1, 5, Matter::kStone}, {3, 5, Matter::kStone, 0.7}, {8, 9, Matter::kCrystal}};
    const Paint cheek{5, 19, Matter::kCrystal};
    Modeller face = looking_up(to, {16, 11.4, 1.4});
    for (const double side : {-1.0, 1.0}) face.rod({{{side * 7, -4, 0}, 2.4}, {{side * 11.4, -6.4, 1.4}, 2.1}, {{side * 14.2, -5, 1.6}, 1.4}, {{side * 14.8, -1.4, 1}, 0.4}}, tones.light);
    face.plate(softened(mirrored({{0, 10.6}, {-5.4, 9.4}, {-10, 2}, {-9.6, -5}, {-5, -8}, {0, -7}}, 0), 2), {0, 0}, -4, 1.2, 1.2, tones.mid, 0.6);
    for (const double side : {-1.0, 1.0}) {
        face.rod({{{side * 9, 0.6, 0.8}, 1.2}, {{side * 7.4, 6, 1.6}, 1.5}, {{side * 3, 9.6, 1.4}, 1}}, tones.dark);
        face.ball({side * 9.8, 6.8, 0.6}, {1, 2.2, 0.8}, cheek);
    }
    // Its jaw is shut, and two teeth stand over its lip.
    face.rod({{{-4.4, 6.6, 2}, 0.5}, {{0, 7.6, 2.8}, 0.6}, {{4.4, 6.6, 2}, 0.5}}, tones.black);
    for (const double side : {-1.0, 1.0}) face.tapered({side * 3 - 0.8, 6, side * 3 + 0.8, 7.4, 2}, {side * 3 - 0.2, 4.4, side * 3 + 0.2, 5, 3.4}, 0.3, tones.light);
    add_glare(face, tones, 5.2, 1);
    face.rod({{{0, -4, 2.6}, 1.2}, {{0, 1.4, 4}, 1.6}, {{0, 4.2, 4}, 2}}, tones.mid);
    for (const double side : {-1.0, 1.0}) face.ball({side * 1, 4.9, 5}, {0.6, 0.5, 0.6}, tones.black);
}

// A face of stone with tusks, in folds of heavy skin
void add_tusked_face(Modeller& to) {
    const FaceTones tones{{8, 1, Matter::kStone, 0.76}, {3, 0, Matter::kStone, 0.8}, {1, 10, Matter::kStone}, {0, 10, Matter::kStone, 0.8}, {8, 12, Matter::kCrystal}};
    const Paint shade{9, 10, Matter::kStone}, tusk{9, 19, Matter::kBone, 0.8};
    Modeller face = looking_up(to, {16, 12, 1.2});
    for (const double ring : {2.0, 1.0}) {
        const double far = ring * 2.4;
        for (const double side : {-1.0, 1.0}) face.rod({{{side * (7 + far), -7 - ring, 0.4}, 1.5}, {{side * (9.2 + far), 0, 1.2}, 1.8}, {{side * (6.6 + far), 8.4 + ring, 0.4}, 1.4}}, ring < 1.5 ? tones.mid : shade);
    }
    face.plate(softened(mirrored({{0, 10}, {-6.6, 9.4}, {-9.4, 3}, {-9, -5}, {-5, -8.4}, {0, -7.6}}, 0), 2), {0, 0}, -4, 1.4, 1.2, shade, 0.6);
    add_glare(face, tones, 5, 0.4);
    // A broad snout, and the tusks that grow beside it
    face.block({-4.2, 2.6, 0}, {4.2, 8.6, 4.2}, 1.9, tones.mid, 0.5);
    for (const double side : {-1.0, 1.0}) {
        face.ball({side * 1.6, 5.6, 4.6}, {0.9, 0.7, 0.6}, tones.black);
        face.rod({{{side * 4.6, 9, 1.6}, 1.2}, {{side * 6.2, 7.6, 3}, 1}, {{side * 6.4, 4.8, 3.8}, 0.3}}, tusk);
    }
    face.rod({{{-3.6, 8, 3.4}, 0.4}, {{0, 8.8, 3.8}, 0.4}, {{3.6, 8, 3.4}, 0.4}}, tones.black);
    face.rod({{{0, -5, 2.4}, 1.2}, {{0, 0, 3.6}, 1.5}, {{0, 3.2, 4.2}, 1.7}}, tones.mid);
}

}  // namespace

const FloorModels kFortressModels{{add_wizard, add_knight, add_ogre, add_orb}, {add_horned_face, add_tusked_face}};

}  // namespace beyond
