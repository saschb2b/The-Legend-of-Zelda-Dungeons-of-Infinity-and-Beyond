#include <algorithm>
#include <cmath>

#include "view/chance.h"
#include "view/models_parts.h"
#include "view/paint_box.h"
#include "view/solids.h"
#include "view/trophies.h"
#include "view/village_models.h"

namespace beyond {

namespace {

using Box = PaintBox;
constexpr double kPi = 3.14159265358979323846, kMiddle = 16;

Modeller::Paint bone(PaintBox::Colour colour, double light = 1, uint8_t flags = 0) { return painted(colour, Matter::kBone, light, 0.75, flags); }

// What the desert has left of a bull that lay down there: its ribs stand in the sand like the hoops of a barrel, and before them lies its skull.
void add_skeleton(Modeller& to, int seed) {
    constexpr int kRibs = 5;
    constexpr double kFirst = 1.2, kApart = 2.7;
    const auto back = [](double y) { return 5.2 + 1.9 * std::sin(kPi * std::min(0.12 + y / 17, 1.0)); };  // how high the spine lies there
    for (int i = 0; i < kRibs; i++) {
        const double y = kFirst + i * kApart, high = back(y), wide = 7.1 * std::sin(kPi * (0.24 + 0.36 * i / (kRibs - 1)));
        for (const int side : {-1, 1}) {
            const double own = chance(seed, i * 2 + (side > 0), 41), far = side * wide * (0.95 + 0.1 * own), south = 4.4 + 0.8 * own;
            const auto at = [&](double aside, double down, double up) { return Vector{kMiddle + far * aside, y + south * down, up}; };
            // From the sand up to the spine, so that what is closer comes later
            to.rod({{at(0.84, 1, -0.4), 0.5}, {at(1, 0.7, 2.1), 0.72}, {at(0.86, 0.36, high * 0.7), 0.85}, {at(0.46, 0.1, high * 0.95), 0.9}, {at(0, 0, high), 0.8}}, bone(Box::kWarmCream, 1 + 0.12 * own));
        }
        const double from = y - 1.2, till = y + kApart;
        to.rod({{{kMiddle, from, back(from) + 0.3}, 0.9}, {{kMiddle, till, back(till) + 0.3}, 0.9}}, bone(Box::kWarmCream, 1.08));
        if (to.is_fine()) to.ball({kMiddle, y, high + 0.7}, {1.5, 0.8, 1.2}, bone(Box::kWarmCream, 1.18));
    }
    to.ball({kMiddle, 18.4, 2.6}, {3.9, 2.6, 2.6}, bone(Box::kSandStone, 0.9));
    Modeller face = to.leaning({0, 17, 4.6}, 1.2).sized({kMiddle, 0, 0}, 0.9);
    add_trophy(face, Trophy::kBull);
}

// The wind has carried a few small ones away.
void add_scattered(Modeller& to, int) {
    const Modeller::Paint pale = bone(Box::kWarmCream, 1.1, kLies);
    add_bone(to, {5.3, 2.4, 0.6}, {2.2, 5.8, 0.7}, 0.8, pale);
    to.ball({6.3, 5.6, 0.4}, {0.8, 1.2, 0.8}, pale);
    to.ball({30, 9.6, 0.4}, {0.8, 1.2, 0.8}, pale);
    add_bone(to, {26.2, 10.2, 0.7}, {29.4, 13.4, 0.6}, 0.8, pale);
}

// Who stands beside it south of its horns hides their points.
constexpr VillageBody kSkeleton = {42, 82, add_skeleton, kMiddle, 15.5, 9, 14.5, true, false, nullptr, add_scattered, 1};

}  // namespace

const VillageBody* find_bones(int column, int row) { return column == kSkeleton.column && row == kSkeleton.row ? &kSkeleton : nullptr; }

}  // namespace beyond
