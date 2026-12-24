// The small things on the furniture of the lower floors: tools, a sword that was used, and what is left of the dead. What one eats and drinks from is in
// furniture_things.cpp.
#include <cmath>
#include <utility>
#include <vector>

#include "view/models.h"
#include "view/models_parts.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

void add_tools(Modeller& to) {
    const Paint iron{7, 4, Matter::kIron}, edge{7, 4, Matter::kSteel, 0.8}, wood{8, 7, Matter::kVarnish}, end{8, 9, Matter::kVarnish}, light{19, 4, Matter::kSteel, 0.8};
    to.rod({{{8.4, 5, 1.7}, 0.8}, {{8.4, 9, 1.4}, 0.85}, {{8.4, 13, 1.1}, 1}}, wood);
    to.rod({{{8.4, 11.8, 1.2}, 1.05}, {{8.4, 13.4, 1.1}, 1.05}}, end);
    to.block({5.2, 2.2, 0}, {11.6, 5.6, 3.4}, 0.8, iron);
    to.block({4.8, 2, 0.1}, {6.4, 5.8, 3.6}, 0.6, edge);
    // The two halves of the tongs cross at their rivet.
    for (const double side : {1.0, -1.0}) {
        const double z = side > 0 ? 0.9 : 1.7;
        to.rod({{{21.6 + side * 4.4, 11.8, 0.8}, 0.75}, {{21.6 + side * 2.6, 8.6, z}, 0.8}, {{21.6, 6, z}, 1.1}, {{21.6 - side * 2.6, 3.6, z}, 0.9}, {{21.6 - side * 2, 0.8, z}, 0.6}}, side > 0 ? iron : edge);
    }
    to.ball({21.6, 6, 2.8}, {0.9, 0.9, 0.6}, light);
}

void add_used_sword(Modeller& to) {
    const Paint blood{8, 4, Matter::kWet}, fresh{11, 4, Matter::kWet}, blade{14, 3, Matter::kSteel}, light{15, 3, Matter::kSteel, 0.8}, grip{23, 11, Matter::kCloth}, guard{21, 9, Matter::kGold};
    const auto spot = [&](double x, double y, double wide, double deep, const Paint& paint) {
        Outline around = oval({x, y}, wide, deep, wide > 2 ? 14 : 8);
        for (size_t i = 0; i < around.size(); i++) {
            const double far = 1 + (wide > 2 ? 0.22 : 0.1) * std::sin(static_cast<double>(i) * 2.4 + x);
            around[i] = {x + (around[i].x - x) * far, y + (around[i].y - y) * far};
        }
        to.plate(softened(around), {x, y}, 0, 0.35, 0.2, paint);
    };
    spot(10.6, 6.4, 5.6, 3.2, blood);
    spot(11.6, 5.8, 3, 1.7, fresh);
    for (const auto& [x, y] : {std::pair{5.6, 2.4}, {16.4, 1.8}, {4.6, 10.8}, {8.4, 12}, {15.6, 10.4}}) spot(x, y, 1, 0.8, blood);
    // It lies aslant. Down is to its hilt.
    Modeller sword = to.laid({18, 6.4, 0.5}, {0.69, 0.724, 0}, {0, 0, 1});
    sword.plate({{-1.4, 3}, {-1.4, -5.6}, {0, -8.4}, {1.4, -5.6}, {1.4, 3}}, {0, -1}, 0, 1, 0.6, blade, 0.3);
    sword.rod({{{0, -7, 1.3}, 0.15}, {{0, 2.6, 1.4}, 0.25}}, light);
    sword.rod({{{-3, 3, 0.9}, 0.7}, {{0, 3.6, 1.1}, 0.9}, {{3, 3, 0.9}, 0.7}}, guard);
    sword.rod({{{0, 4, 1}, 0.8}, {{0, 7.4, 1}, 0.8}}, grip);
    sword.ball({0, 8.2, 1}, {1.1, 1.1, 1}, guard);
}

// Somebody is still at home.
void add_dweller(Modeller& to) {
    const Paint bone{6, 14, Matter::kBone, 0.8}, shade{8, 9, Matter::kBone}, dark{5, 6, Matter::kStone};
    add_skull(looking_up(to, {8, 11.4, 3}), {0, 0, 0}, 3.6, {bone, shade, dark});
    for (const double side : {-1.0, 1.0}) add_bone(to, {8 + side * 1.4, 15.4, 0.8}, {8 + side * 6, 13.6, 0.8}, 0.6, shade);
}

// The sign of a family, on the lid of a coffin
void add_sign(Modeller& to) {
    const Paint light{7, 9, Matter::kStone, 0.66}, shade{2, 12, Matter::kStone};
    for (const double side : {-1.0, 1.0}) {
        for (int i = 2; i >= 0; i--) to.rod({{{8 + side * 1.4, 12.6 - i, 0.3}, 0.8}, {{8 + side * (4.4 + i * 0.6), 9.8 - i * 0.9, 0.7}, 0.8}, {{8 + side * (6.4 + i * 0.5), 7.6 - i * 0.8, 0.3}, 0.4}}, i % 2 ? shade : light);
    }
    to.plate({{8, 6}, {10.4, 9.6}, {8, 14.6}, {5.6, 9.6}}, {8, 9.8}, 0, 1.6, 0.6, light);
}

// A shroud of wide bands
void add_shroud(Modeller& to) {
    const Paint light{6, 6, Matter::kCloth, 0.9}, dark{6, 7, Matter::kCloth, 0.9};
    const int pieces = to.is_fine() ? 12 : 6;
    const auto add_band = [&](bool across, int number, const Paint& paint) {
        std::vector<Modeller::Knot> knots;
        for (int i = 0; i <= pieces; i++) {
            const double along = static_cast<double>(i) / pieces, wave = std::cos(along * 6 * 3.14159) * (number % 2 ? 0.45 : -0.45) * (across ? 1 : -1);
            knots.push_back({across ? Vector{2 + along * 12, 6 + number * 1.7, 0.8 + wave} : Vector{3.0 + number * 2, 5 + along * 10, 0.8 + wave}, across ? 0.75 : 0.9});
        }
        to.rod(knots, paint);
    };
    for (int i = 0; i < 6; i++) add_band(false, i, dark);
    for (int i = 0; i < 6; i++) add_band(true, i, light);
}

// A skull upon bones, one of them bent like a rib. `side` is where it lies.
void add_remains(Modeller& to, double side, const Paint& bone, const Paint& shade, const Paint& dark) {
    const auto x = [&](double at) { return 8 + side * at; };
    add_bone(to, {x(-5.4), 12.6, 0.8}, {x(2), 8.6, 1}, 0.75, shade);
    add_bone(to, {x(-4.6), 7, 0.9}, {x(3.6), 13.6, 1.6}, 0.75, bone);
    for (int i = 0; i < 3; i++) to.rod({{{x(-6.8 + i * 1.9), 8.8 - i * 0.6, 0.6}, 0.45}, {{x(-5.2 + i * 1.9), 5 - i * 0.4, 1.8}, 0.6}, {{x(-2.8 + i * 1.9), 4.4 - i * 0.2, 1.4}, 0.45}}, i % 2 ? shade : bone);
    add_skull(looking_up(to, {x(3.8), 6.4, 2.6}), {0, 0, 0}, 3.4, {bone, shade, dark});
}
void add_right_remains(Modeller& to) { add_remains(to, 1, {12, 4, Matter::kBone, 0.72}, {11, 7, Matter::kBone, 0.94}, {10, 9, Matter::kStone, 0.8}); }
void add_left_remains(Modeller& to) { add_remains(to, -1, {2, 4, Matter::kBone, 0.72}, {3, 7, Matter::kBone, 0.94}, {1, 6, Matter::kStone, 0.8}); }

struct Small { int column, row; Model model; };
constexpr Small kSmalls[] = {
    {116, 20, add_tools}, {128, 20, add_used_sword},
    {118, 26, add_dweller}, {124, 26, add_sign}, {126, 26, add_shroud}, {128, 26, add_right_remains}, {130, 26, add_left_remains},
};

}  // namespace

Model find_upon_model(int column, int row) {
    for (const Small& one : kSmalls) {
        if (one.column == column && one.row == row) return one.model;
    }
    return nullptr;
}

}  // namespace beyond
