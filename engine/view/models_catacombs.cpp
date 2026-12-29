// The catacombs: tombs, a skull between ribs, a prisoner's bones, and a skull in a niche.
#include <cmath>

#include "view/models.h"
#include "view/models_parts.h"
#include "view/sculpted.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

// A small house for the dead. Two pillars stand beside its dark door, a slab with a round sign lies over it, and steps lead up to it.
void add_vault(Modeller& to) {
    const Paint light{2, 0, Matter::kStone, 0.86}, mid{9, 0, Matter::kStone, 0.94}, shade{1, 0, Matter::kStone}, lintel{8, 10, Matter::kStone}, dark{8, 13, Matter::kStone, 0.8}, black{8, 24, Matter::kStone, 0.6};
    constexpr double kRoof = 20, kFloor = 5;
    // Steps, from the lowest up
    to.block({3, 24, 0}, {29, 31, 1.7}, 0.6, shade);
    to.rod({{{3.6, 30.4, 1.5}, 0.45}, {{28.4, 30.4, 1.5}, 0.45}}, mid);
    to.block({7.2, 8, 0}, {24.8, 26.4, kFloor}, 0.6, shade);
    to.rod({{{7.8, 25.9, kFloor - 0.3}, 0.5}, {{24.2, 25.9, kFloor - 0.3}, 0.5}}, mid);
    to.block({7.8, 8, kFloor - 1}, {24.2, 25, kFloor + 0.1}, 0.2, black);
    to.block({7.4, 7.6, 4}, {24.6, 9.6, 18}, 0.4, dark);
    for (const double x : {4.0, 28.0}) {
        const auto add_block = [&](double wide, double north, double south, double low, double high, const Paint& paint) { to.block({x - wide, north, low}, {x + wide, south, high}, 0.7, paint); };
        add_block(3, 9, 26.2, 0, 4.4, shade);
        to.rod({{{x - 2.5, 25.7, 4.1}, 0.5}, {{x + 2.5, 25.7, 4.1}, 0.5}}, mid);
        add_block(2.8, 9, 22.6, 4, 7.6, shade);
        to.rod({{{x - 2.3, 22.1, 7.3}, 0.5}, {{x + 2.3, 22.1, 7.3}, 0.5}}, mid);
        // The pillar: its foot is darker than the rest, and both have a panel in a pale frame.
        add_block(3.4, 7.6, 19.4, 4, 20.8, mid);
        Modeller front = to.upright({x, 19.4, 20.8});
        front.block({-3.3, 10.4, -0.6}, {3.3, 17.4, 0.5}, 0.5, shade);
        front.cord(rounded(-2.5, 11.4, 2.5, 16.4, 0.5), 0.5, 0.3, mid);
        front.cord(rounded(-2.6, 1, 2.6, 9.6, 0.8), 0.1, 0.42, light);
        const Outline top = softened({{x - 2.7, 17.2}, {x - 2.7, 8.6}, {x + 2.7, 8.6}, {x + 2.7, 17.2}, {x, 18.6}});
        to.cord(top, 20.8, 0.5, light);
    }
    // The slab: its corners are pale around the sign.
    to.block({7.3, 7.8, 15.8}, {24.7, 19.6, kRoof - 0.8}, 0.5, lintel);
    to.block({7.3, 7.8, 17.6}, {24.7, 19.2, kRoof}, 0.6, light);
    const Dot middle{16, drawn_line(5.4, kRoof)};
    to.plate(oval(middle, 8, 5.2, 24), middle, kRoof - 0.2, kRoof + 0.7, 0.5, mid);
    to.plate(oval(middle, 6.4, 3.9, 22), middle, kRoof + 0.6, kRoof + 0.8, 0.1, shade);
    to.plate(oval(middle, 5.8, 3.4, 22), middle, kRoof + 0.6, kRoof + 1.3, 0.5, mid, 0.5);
}

// A tomb. A frame of stone goes around it, and an arch lies on it around the field for what the dead shall have.
void add_tomb(Modeller& to) {
    const Paint white{1, 3, Matter::kStone}, stone{11, 2, Matter::kStone, 0.9}, field{11, 1, Matter::kStone, 0.72, 0.95}, dark{11, 0, Matter::kStone, 0.8};
    constexpr double kTop = 10.6;
    const auto at = [](double x, double row) { return Dot{x, drawn_line(row, kTop + 0.6)}; };
    to.block({0.5, 4, 0}, {31.5, 31, 9}, 0.8, stone);
    to.block({4, 3, 7}, {28, 28.4, 9.6}, 0.4, dark);
    // Its frame: a rail on each side, and one before it
    for (const double x : {0.6, 27.8}) {
        to.block({x, 5, 8.4}, {x + 3.6, 30.8, kTop + 0.3}, 0.8, stone);
        to.block({x + 0.7, 5.6, kTop}, {x + 2.9, 8, kTop + 0.6}, 0.4, white);
    }
    to.block({0.6, at(16, 23.8).y, 8.4}, {31.4, 31, kTop + 0.3}, 0.8, stone);
    // The lid, round at its head
    std::vector<Dot> left;
    for (const Dot& dot : {Dot{5.4, 22.7}, {5.4, 5.6}, {7.4, 2.8}, {11, 1.1}}) left.push_back(at(dot.x, dot.y));
    to.plate(softened(mirrored(left, 16)), at(16, 12), 8.6, kTop + 0.6, 0.6, stone);
    left.clear();
    for (const Dot& dot : {Dot{6.9, 22.8}, {6.9, 14}, {8.4, 12.2}, {11.4, 10.4}}) left.push_back(at(dot.x, dot.y));
    to.plate(softened(mirrored(left, 16)), at(16, 16), kTop, kTop + 0.65, 0.1, field);
    // The arch is thick over the middle, and ends at both sides in a point.
    const auto knot = [&](double x, double row, double thick) { return Modeller::Knot{{x, at(x, row).y, kTop + 0.7}, thick}; };
    to.rod({knot(6, 14.8, 0.3), knot(6.3, 12.6, 0.7), knot(8, 10.6, 0.95), knot(11.4, 8.9, 1.1), knot(16, 8.3, 1.2), knot(20.6, 8.9, 1.1), knot(24, 10.6, 0.95), knot(25.7, 12.6, 0.7), knot(26, 14.8, 0.3)}, white);
    for (const double x : {8.8, 23.2}) to.ball({x, at(x, 5.4).y, kTop + 0.5}, {0.5, 0.6, 0.3}, dark);
    // The step before it, with a pale line that goes up and over it
    Modeller front = to.upright({0, 31, kTop});
    front.block({8.8, 1, -1}, {23.2, 10.4, 0.9}, 0.6, stone);
    front.block({10, 4.2, 0.7}, {22, 7.6, 1}, 0.2, dark);
    front.block({11.8, 6, 0.8}, {20.2, 8.6, 1.5}, 0.4, field);
    front.rod({{{1, 7.8, 0.2}, 0.55}, {{7.6, 7.8, 0.4}, 0.6}, {{8.5, 6, 0.9}, 0.6}, {{8.6, 2.6, 1}, 0.6}, {{9.8, 1.2, 1.1}, 0.6}, {{22.2, 1.2, 1.1}, 0.6}, {{23.4, 2.6, 1}, 0.6}, {{23.5, 6, 0.9}, 0.6}, {{24.4, 7.8, 0.4}, 0.6}, {{31, 7.8, 0.2}, 0.55}}, white);
}

// One who was forgotten: he hangs by his arms, in front of a hollow in the wall.
void add_prisoner(Modeller& to) {
    const Paint bone{15, 6, Matter::kBone, 0.94}, shade{11, 17, Matter::kBone}, dark{7, 22, Matter::kStone, 0.12}, iron{3, 2, Matter::kIron}, rim{3, 2, Matter::kStone};
    const Outline hollow = softened({{8.4, 22}, {8, 14}, {8.4, 6.6}, {11.4, 2.8}, {20.6, 2.8}, {23.6, 6.6}, {24, 14}, {23.6, 22}}, 2);
    to.inlaid().plate(hollow, {16, 13}, 0, 0.3, 0.1, dark);
    to.cord(hollow, 0.3, 0.8, rim);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double far) { return 16 + side * far; };
        // His arm hangs from a ring, and his hand below it.
        to.cord(oval({x(8.6), 2.6}, 1.5, 1.4, 10), 1.3, 0.4, iron);
        add_bone(to, {x(9.2), 4, 1.3}, {x(13.8), 9.4, 1.5}, 0.9, bone);
        to.rod({{{x(14.6), 11.4, 1.2}, 0.7}, {{x(12.4), 11.6, 2.2}, 0.75}, {{x(10.2), 12.8, 1.4}, 0.4}}, bone);
        to.rod({{{x(14.6), 13, 1.2}, 0.6}, {{x(12.6), 15, 2.2}, 0.75}, {{x(9.4), 16.4, 1.4}, 0.4}}, bone);
        to.rod({{{x(14.9), 15.6, 1.2}, 0.6}, {{x(13.6), 17.6, 2}, 0.7}, {{x(11.2), 18.6, 1.4}, 0.4}}, bone);
        to.ball({x(6.4), 9.6, 1.4}, {1.1, 1.6, 1}, bone);
    }
    for (int i = 0; i < 4; i++) to.ball({16, 14.6 + i * 1.9, 1.4}, {0.9, 0.8, 0.8}, shade);
    for (int i = 0; i < 3; i++) {
        const double y = 14.8 + i * 2.2, far = 5.8 - i * 0.6;
        for (const double side : {-1.0, 1.0}) to.rod({{{16 + side * 0.8, y + 0.4, 2.2}, 0.6}, {{16 + side * far * 0.7, y, 2.8}, 0.75}, {{16 + side * far, y - (i ? 0.4 : 1.4), 1.4}, 0.5}}, bone);
    }
    add_skull(looking_up(to, {16, 8, 1.4}), {0, 0, 0}, 4.6, {bone, shade, dark, true});
}

// A smooth arch with a ridge along its inner edge, where a lamp shows first. Webs hang in the hollow below it, and a skull lies on its ledge.
void add_niche(Modeller& to) {
    const Paint stone{12, 2, Matter::kStone, 0.94}, shade{3, 11, Matter::kStone}, dark{7, 12, Matter::kStone, 0.3}, web{11, 10, Matter::kCloth}, bone{15, 18, Matter::kBone};
    to.inlaid().plate(softened({{6.4, 22}, {6.4, 9}, {10, 5.6}, {22, 5.6}, {25.6, 9}, {25.6, 22}}, 1), {16, 14}, 0, 0.3, 0.1, dark);
    for (const double side : {-1.0, 1.0}) {
        const auto x = [&](double far) { return 16 + side * far; };
        to.rod({{{x(4), 7, 0.6}, 0.3}, {{x(5), 9.4, 1.2}, 0.7}, {{x(4.4), 11.6, 0.8}, 0.15}}, web);
        to.rod({{{x(1), 7, 0.6}, 0.2}, {{x(2.4), 8.8, 1}, 0.35}, {{x(5), 9, 1}, 0.3}, {{x(7.6), 11.4, 0.6}, 0.2}}, web);
    }
    // It has a joint on each side where it begins to go down.
    Arch arch(to, {{3.8, 21}, {3.8, 13.8}, {4.2, 8.6}, {8.6, 4.4}, {16, 4}, {23.4, 4.4}, {27.8, 8.6}, {28.2, 13.8}, {28.2, 21}}, false, 0, 3.5);
    arch.body(stone);
    arch.line(1.9, 6.1, -0.15, 0.6, stone);
    for (const double where : {3.0, 5.0}) arch.joint(where, dark);
    // Its ledge is made of five stones.
    for (const auto& [from, until] : {Dot{0.6, 5.9}, {6, 11.9}, {12, 20}, {20.1, 26}, {26.1, 31.4}}) to.inlaid().block({from, 20.8, -1}, {until, 23.6, from < 1 || until > 31 ? 4 : 3.6}, 0.35, until > 12 && from < 20 ? stone : shade);
    add_skull(looking_up(to, {16, 16.4, 2}), {0, 0, 0}, 3.9, {bone, stone, dark, true});
}

}  // namespace

const FloorModels kCatacombsModels{{add_skull_slab, add_vault, add_tomb, add_pedestal}, {add_prisoner, add_niche}};

}  // namespace beyond
