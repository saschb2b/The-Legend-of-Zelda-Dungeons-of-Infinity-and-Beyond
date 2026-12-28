#include "view/globe_shards.h"

#include <cmath>

#include "view/matter.h"
#include "view/modeller.h"
#include "view/paint_box.h"
#include "view/shard_maker.h"
#include "view/snow_globes.h"
#include "view/solids.h"

namespace beyond {

namespace {

using Paint = ShardMaker::Paint;
constexpr double kPi = 3.14159265358979323846;
constexpr double kHigh = kGlobeMiddle.z, kSnow = -3.6;  // Its snow lies up to there, from the middle of the ball.
constexpr double kUnder = 0.70;                         // Below that angle its glass is in the snow.
constexpr float kVeil = 0.15f;                          // So much light its glass has everywhere, on both sides.

Paint paint_of(PaintBox::Colour colour, Matter::Kind matter, float light = 1) {
    const Modeller::Paint box = painted(colour, matter);
    return {static_cast<float>(box.column), static_cast<float>(box.row + Modeller::kPlain), static_cast<int>(matter), light, light};
}

// A place on the ball, so far around it and so high over its middle
Vector on_ball(double around, double up, double far = 1) {
    return Vector{std::cos(around) * std::cos(up) * kGlobeRadius * far, std::sin(around) * std::cos(up) * kGlobeRadius * far, kHigh + std::sin(up) * kGlobeRadius * far};
}

// From the place in the snow where something stands, and as the whole one draws it: so much larger, and so far back
ShardMaker::Place in_snow(double size, double leans) {
    const Vector foot{0, 1.1, kHigh + kSnow + 0.6}, down{0, std::cos(leans), std::sin(leans)}, up{0, -std::sin(leans), std::cos(leans)};
    return [=](const Vector& at) { return foot + (Vector{1, 0, 0} * at.x + down * at.y + up * at.z) * size; };
}

Shard weighed(Shard shard, bool is_large) {
    shard.weigh();
    shard.is_large = is_large, shard.is_chip = !is_large, shard.is_soft = true;
    return shard;
}

// Two balls of snow, each with what is on it
std::vector<Shard> snowman(const ShardMaker::Place& place) {
    const Paint snow = paint_of(PaintBox::kGlobeSnow, Matter::kCloth), coal = paint_of(PaintBox::kBlack, Matter::kClay), gold = paint_of(PaintBox::kFlame, Matter::kClay), twig = paint_of(PaintBox::kWine, Matter::kWood);
    Shard body, head;
    ShardMaker below(body, place), above(head, place);
    below.ball({0, 0, 1.6}, {2.4, 2.3, 2.1}, 9, 5, snow);
    for (const double z : {1.45, 2.65}) below.ball({-0.45, 2.05 - 0.3 * std::fabs(z - 1.85), z}, {0.42, 0.42, 0.42}, 5, 2, coal);
    for (const double side : {-1.0, 1.0}) {
        below.rod({side * 1.6, 0.2, 2.1}, {side * 3.0, 0.5, 2.7}, 0.34, 0.3, 4, twig);
        below.rod({side * 2.9, 0.5, 2.6}, {side * 4.1, 0.6, 3.7}, 0.3, 0.18, 4, twig);
    }
    above.ball({0, 0, 4.3}, {1.65, 1.6, 1.5}, 9, 5, snow);
    above.rod({-0.35, 1.3, 4.1}, {-0.75, 2.7, 3.9}, 0.44, 0.10, 5, gold);
    above.turned({0, 0, 0}, {{1.9, 5.15}, {2.1, 5.35}, {2.0, 5.6}}, 9, coal);
    above.turned({0, 0, 0}, {{1.25, 5.55}, {1.2, 6.9}, {1.0, 7.2}}, 9, coal);
    return {weighed(std::move(body), true), weighed(std::move(head), true)};
}

// Three skirts of twigs on a trunk, with snow on the end of each twig. Between two of them the edge is higher and further in.
std::vector<Shard> fir(const ShardMaker::Place& place) {
    struct Skirt {
        double wide, foot, narrow, top;
    };
    constexpr Skirt kSkirts[] = {{3.8, 1.4, 1.0, 4.3}, {2.95, 3.2, 0.7, 5.7}, {2.0, 4.85, 0.12, 7.6}};
    constexpr size_t kSides = 14;
    constexpr double kDroop = 0.45, kShade = 0.45;  // From there on it lies in the shade of the next one.
    const Paint green = paint_of(PaintBox::kDarkGreen, Matter::kCloth, 0.94f), dark = paint_of(PaintBox::kDarkGreen, Matter::kCloth, 0.60f), snow = paint_of(PaintBox::kGlobeSnow, Matter::kCloth), trunk = paint_of(PaintBox::kWornCopper, Matter::kWood);
    Shard tree;
    ShardMaker make(tree, place);
    make.turned({0, 0, 0}, {{1.0, -0.5}, {0.85, 2.4}}, 5, trunk);
    for (const Skirt& skirt : kSkirts) {
        const auto ring = [&](double at_end, double between) {
            std::vector<Vector> corners;
            for (size_t i = 0; i < kSides; i++) {
                const double angle = 2 * kPi * static_cast<double>(i) / static_cast<double>(kSides), up = i % 2 ? between : at_end, edge = i % 2 ? 0 : 1 - up;
                const double far = skirt.narrow + (skirt.wide * (0.84 + 0.16 * edge) - skirt.narrow) * std::pow(1 - up, 1.25);
                corners.push_back({std::cos(angle) * far, std::sin(angle) * far, skirt.foot + (skirt.top - skirt.foot) * up - kDroop * edge});
            }
            return corners;
        };
        std::vector<std::vector<Vector>> rings{ring(0, 0), ring(0.24, 0.04), ring(kShade, kShade), ring(1, 1)};
        std::vector<const Paint*> paints{&snow, &green, &dark};
        if (&skirt == kSkirts) {  // One sees it from below when it lies there.
            std::vector<Vector>& inner = *rings.insert(rings.begin(), rings.front());
            for (Vector& at : inner) at = {at.x * 0.3, at.y * 0.3, skirt.foot + 0.3};
            paints.insert(paints.begin(), &dark);
        }
        make.tube(rings, paints);
    }
    make.ball({0, 0, 7.5}, {0.45, 0.45, 0.5}, 5, 3, snow);
    return {weighed(std::move(tree), true)};
}

}  // namespace

Shell globe_glass() {
    constexpr int kSides = 12, kRows = 6;
    const Paint glass = paint_of(PaintBox::kIce, Matter::kShade, kVeil);
    std::vector<Corner> wall;
    for (int row = 0; row < kRows; row++) {
        for (int i = 0; i < kSides; i++) {
            for (int corner = 0; corner < 4; corner++) {
                const double around = 2 * kPi * (i + corner % 2) / kSides, up = -kUnder + (kPi / 2 + kUnder) * (row + corner / 2) / static_cast<double>(kRows);
                const Vector at = on_ball(around, up), out = unit(at - Vector{0, 0, kHigh});
                wall.push_back({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z), body_colour(out.x, out.y, 255 * glass.light, Matter::kShade), glass.u, glass.v});
            }
        }
    }
    return Shell(wall);
}

ShellCut globe_cut(bool fine) {
    constexpr double kFoot = -11, kChip = 9;
    constexpr int kGlass = static_cast<int>(Matter::kShade) | kGleams;
    ShellCut cut;
    cut.dice = 23;
    cut.rough = 1.0;
    cut.thick = 0.32;
    cut.seeds = {{on_ball(0, -kPi / 2), kFoot, true, false, true}};
    // Four around its middle, each a little higher or lower than the next one, and two of its top
    for (const auto& [around, up] : {std::pair{1.35, 0.05}, {2.95, -0.12}, {4.4, 0.10}, {6.1, -0.05}, {0.5, 1.0}, {3.7, 0.95}}) cut.seeds.push_back({on_ball(around, up), 0, true, false, true});
    if (fine) {
        for (const auto& [around, up] : {std::pair{2.15, 0.42}, {5.25, 0.38}, {0.55, 0.18}, {3.65, -0.38}}) cut.seeds.push_back({on_ball(around, up), kChip, false, true, true});
    }
    const Paint pale = paint_of(PaintBox::kIce, Matter::kGlass), glass = paint_of(PaintBox::kIce, Matter::kShade);
    cut.matter = kGlass, cut.inner_matter = kGlass, cut.edge_matter = pale.matter;
    cut.inner_light = kVeil, cut.edge_light = 0.8f, cut.is_clear = true;
    cut.inner_u = glass.u, cut.inner_v = glass.v, cut.edge_u = pale.u, cut.edge_v = pale.v;
    return cut;
}

Shard globe_foot(const Shard& ring) {
    constexpr size_t kSides = 14;
    const auto silver = [](float light) { return paint_of(PaintBox::kGlobeFoot, Matter::kSteel, light); };
    const auto snow = [](float light) { return paint_of(PaintBox::kGlobeSnow, Matter::kCloth, light); };
    // Less light comes to its waist and below the snow, and into the hollow where something stood.
    const Paint rim = silver(0.95f), slope = silver(0.75f), waist = silver(0.5f), below = snow(0.42f), side = snow(0.72f), top = snow(0.86f), hollow = snow(0.66f);
    Shard foot;
    ShardMaker make(foot);
    make.turned({0, 0, 0}, {{4.3, 0}, {4.4, 0.8}, {3.7, 1.3, &slope}, {3.3, 1.9, &waist}, {3.4, 2.5}}, kSides, rim);
    make.turned({0, 0, 0}, {{2.9, 2.3, &below}, {4.1, 3.2, &side}, {4.55, 3.8}, {3.8, 4.25}, {2.6, 4.7, &hollow}, {1.6, 4.2}}, kSides, top);
    make.add(ring);
    return weighed(std::move(foot), true);
}

std::vector<Shard> globe_figures(bool is_tree, bool is_upright) {
    return is_tree ? fir(in_snow(is_upright ? 0.98 : 1.03, is_upright ? 0 : 0.75)) : snowman(in_snow(is_upright ? 1.05 : 1.22, is_upright ? 0 : 0.34));
}

}  // namespace beyond
