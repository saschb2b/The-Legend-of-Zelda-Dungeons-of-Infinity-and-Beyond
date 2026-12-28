// The great fairy in stone, twice in her own cave: her arms are spread down over the water of a basin.
#include <cmath>

#include "view/all_around.h"
#include "view/models.h"
#include "view/models_backs.h"
#include "view/models_parts.h"
#include "view/sculptures.h"

namespace beyond {

namespace {

using Paint = Modeller::Paint;

constexpr double kBrim = 7;  // of the basin for which her body from shapes was made

// One long feather from its root to its tip
void add_feather(Modeller& to, const Dot& root, const Dot& tip, double wide, double z, const Paint& paint, const Paint& edge) {
    const double x = tip.x - root.x, y = tip.y - root.y, far = std::hypot(x, y), across = -y / far * wide, down = x / far * wide;
    const auto at = [&](double along, double aside) { return Dot{root.x + x * along + across * aside, root.y + y * along + down * aside}; };
    const bool right = x > 0;  // the outline has to go around as the hands of a clock do, and that is the same way for both wings
    to.plate({at(0, -0.8), at(0.86, -1), at(0.99, -0.45), at(0.99, 0.45), at(0.86, 1), at(0, 0.8)}, at(0.5, 0), z - 1.4, z, 0.5, paint);
    const double side = right ? -0.62 : 0.62;
    const Dot from = at(0.08, side), until = at(0.9, side);
    to.rod({{{from.x, from.y, z}, 0.2}, {{until.x, until.y, z}, 0.34}}, edge);
}

void add_figure(Modeller& to, const Paint& pale, const Paint& gold, const Paint& brown, const Paint& black) {
    Modeller seen = as_statue(to, drawn_line(18.6, kBrim + 1), kBrim + 21);
    if (AllAround::is_on()) {
        add_fairy_back(seen, {pale, gold, brown});
        Modeller behind = other_side(seen);
        for (const bool right : {false, true}) {
            const auto x = [right](double left) { return right ? 32 - left : left; };
            add_feather(behind, {x(10.8), 7.2}, {x(3.5), 0.5}, 1.5, 1.6, gold, pale);
            add_feather(behind, {x(10.4), 8.8}, {x(1.3), 1.9}, 1.55, 2.2, gold, gold);
            add_feather(behind, {x(10), 10.2}, {x(1), 3.7}, 1.5, 2.8, brown, gold);
        }
    }
    // Three feathers to a wing. The upper one lies before the others.
    for (const bool right : {false, true}) {
        const auto x = [right](double left) { return right ? 32 - left : left; };
        add_feather(seen, {x(10), 10.2}, {x(1), 3.7}, 1.5, -1.4, brown, gold);
        add_feather(seen, {x(10.4), 8.8}, {x(1.3), 1.9}, 1.55, -0.7, gold, gold);
        add_feather(seen, {x(10.8), 7.2}, {x(3.5), 0.5}, 1.5, 0, gold, pale);
    }
    // A cloak over its shoulders, whose sleeves fall to both sides, and the hands that it folds
    seen.plate(softened({{12.4, 7}, {19.6, 7}, {22.4, 9}, {21.9, 12.2}, {19.8, 17}, {12.2, 17}, {10.1, 12.2}, {9.6, 9}}), {16, 11.6}, -1, 2, 1.2, brown, 0.8);
    seen.plate(oval({16, 15.4}, 3.5, 4), {16, 15.4}, 1, 3, 1.2, gold, 0.8);
    for (const double fold : {-1.7, 0.0, 1.7}) seen.rod({{{16 + fold * 0.7, 14.6, 3.7}, 0.2}, {{16 + fold, 17, 3.7}, 0.3}, {{16 + fold * 1.1, 18.8, 3}, 0.2}}, brown);
    for (const bool right : {false, true}) {
        const auto x = [right](double left) { return right ? 32 - left : left; };
        seen.rod({{{x(10.4), 8.4, 1.8}, 0.5}, {{x(11.6), 10, 2.2}, 0.75}, {{x(12), 11.2, 2}, 0.5}}, pale);
        seen.rod({{{x(11.4), 12, 1.9}, 0.8}, {{x(11), 14.2, 2.3}, 0.95}, {{x(9.8), 16, 2.1}, 0.8}, {{x(8.4), 17.4, 1.6}, 0.5}}, gold);
        seen.rod({{{x(11.8), 12.4, 2.6}, 0.9}, {{x(13.4), 13.7, 3.2}, 0.9}, {{x(15.4), 14.1, 3.4}, 0.8}}, gold);
    }
    seen.ball({16, 14, 3.6}, {2.1, 1.2, 1}, pale);
    // Its hood, with a light seam around the dark in which its face is
    seen.plate(softened({{16, 0.4}, {18.8, 1.6}, {20.3, 4.4}, {20.5, 8.2}, {19, 11.3}, {13, 11.3}, {11.5, 8.2}, {11.7, 4.4}, {13.2, 1.6}}), {16, 6.2}, 0, 3.2, 1.6, gold, 1.4);
    seen.plate(oval({16, 7.8}, 2.9, 3.7), {16, 7.8}, 3.2, 4.3, 0.3, black);
    seen.ball({16, 8.3, 4.2}, {1.5, 2.3, 0.9}, gold);
    seen.rod({{{13, 10.2, 3.9}, 0.45}, {{12.8, 7.4, 4.3}, 0.75}, {{13.6, 4.7, 4.7}, 0.85}, {{16, 3.5, 4.9}, 0.9}, {{18.4, 4.7, 4.7}, 0.85}, {{19.2, 7.4, 4.3}, 0.75}, {{19, 10.2, 3.9}, 0.45}}, pale);
    seen.ball({16, 1.3, 3}, {1.3, 0.7, 0.7}, pale);
}

}  // namespace

void add_fairy_statue(Modeller& to, double water) {
    // Seen from above her foot stays where it is drawn, however high the water is.
    if (Sculpture::show(Sculpture::kFairy, to.laid({0, drawn_line(17.8, water), water}, {0, 1, 0}, {0, 0, 1}))) return;
    // The one that is built from shapes stands on a drum with a hollow in it.
    constexpr Matter::Kind kStone = Matter::kClay;
    const Paint pale{4, 12, kStone, 0.86}, gold{3, 3, kStone}, brown{6, 28, kStone}, black{7, 18, Matter::kRough, 0.35, 0.9};
    const double foot = drawn_line(18.6, water + 0.8);
    to.turned(16, foot, {{5.2, water - 0.2}, {5.3, kBrim + 0.9}, {4.7, kBrim + 1.9}, {4.2, kBrim + 2.1}}, gold);
    to.turned(16, foot, {{4.2, kBrim + 2.1}, {3.4, kBrim + 2.2}, {0.01, kBrim + 2.2}}, brown);
    add_figure(to, pale, gold, brown, black);
}

}  // namespace beyond
