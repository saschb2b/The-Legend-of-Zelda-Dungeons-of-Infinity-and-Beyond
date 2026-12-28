#include "view/meals.h"

#include <cmath>

namespace beyond {

namespace {

using namespace food;
using Paint = Modeller::Paint;
using Box = PaintBox;

Paint glazed(PaintBox::Colour colour, double light = 1, double foot = 0.7) { return painted(colour, Matter::kGlaze, light, foot); }
Paint baked(PaintBox::Colour colour, double light = 1, double foot = 0.7) { return painted(colour, Matter::kClay, light, foot); }
Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
Paint steel(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kSteel, light); }

// With the blade to the left, and flat on the table
void add_table_knife(Modeller& to, const Vector& from, const Vector& till, double wide) {
    const Vector way = till - from, along = unit(way), aside{along.y, -along.x, 0};
    add_stick(to, {{from + way * 0.62 + Vector{0, 0, 0.35}, wide * 0.42}, {till + Vector{0, 0, 0.35}, wide * 0.52}}, wood(Box::kUmber, 1.2));
    to.surface(1, 2, steel(Box::kPaleSteel, 0.95), [&](double across, double below) {
        const double far = (1 - below) * 0.62, half = below > 0.9 ? 0.15 : 0.5;
        return from + way * far + aside * ((across - 0.5) * 2 * half * wide) + Vector{0, 0, 0.32 + 0.12 * across};
    });
}

// A ham on its side. A part of it has been sliced off, so that one sees the pink meat, the white fat around it, and the bone.
void add_ham(Modeller& to, const Vector& at, double size) {
    const bool fine = to.is_fine();
    const Paint rind = glazed(tone::kRind, 1, 0.5), dark = glazed(tone::kBaked, 0.95), fat = glazed(tone::kFat, 1), meat = glazed(tone::kHam, 1.02), bone = painted(tone::kCrumb, Matter::kBone, 1);
    // From above it is an egg, whose thin end is the shank.
    const auto edge = [&](double angle, double wider) {
        const double x = std::cos(angle), y = std::sin(angle), slim = 1 - 0.20 * std::max(x, 0.0);
        return Vector{x * 3.5 * wider, y * 2.75 * slim * wider, 0} * size;
    };
    constexpr double kHigh = 2.7, kLean = 0.16;
    const auto top_at = [&](const Vector& on) { return kHigh * size - kLean * on.y; };
    to.rod({{at + Vector{2.4, -0.7, 1.3} * size, 1.35 * size}, {at + Vector{4.2, -1.5, 1.35} * size, 0.95 * size}, {at + Vector{5.2, -1.95, 1.4} * size, 0.72 * size}}, dark);
    add_stick(to, {{at + Vector{5.3, -2, 1.42} * size, 0.42 * size}, {at + Vector{6.5, -2.55, 1.5} * size, 0.50 * size}}, bone, Ends::kLast);
    const int sides = fine ? 18 : 10;
    const auto wall = [&](double low, double low_wide, double high, double high_wide) {
        to.shell(sides, 1, rind, [&](double across, double below) {
            const double angle = -6.28318530718 * across;
            const Vector on = edge(angle, below > 0.5 ? low_wide : high_wide);
            return at + Vector{on.x, on.y, below > 0.5 ? low * size : high >= 1 ? top_at(on) : high * kHigh * size};
        });
    };
    if (fine) wall(0, 0.86, 0.52, 1.10), wall(0.52 * kHigh, 1.10, 1, 1);
    else wall(0, 0.95, 1, 1);
    const auto cut = [&](double part, double up, const Paint& paint, double x = 0, double y = 0) {
        const int net = part < 0.4 ? 2 : fine ? 5 : 3;
        to.surface(net, net, paint, [&](double across, double below) {
            const double u = across * 2 - 1, v = below * 2 - 1;
            const Vector on = edge(std::atan2(v * std::sqrt(1 - u * u / 2), u * std::sqrt(1 - v * v / 2)), part * std::sqrt(u * u + v * v - u * u * v * v)) + Vector{x, y, 0} * size;
            return at + Vector{on.x, on.y, top_at(on) + up};
        });
    };
    cut(0.99, 0.02, fat);
    cut(0.80, 0.05, meat, 0.05, 0.05);
    cut(0.23, 0.09, bone, -0.7, -0.15);
    if (fine) cut(0.11, 0.12, dark, -0.7, -0.15);
}

void add_ham_slice(Modeller& to, const Vector& at, double turn, double size) {
    Outline oval_of;
    const int dots = to.is_fine() ? 14 : 8;
    for (int i = 0; i < dots; i++) {
        const double angle = 6.28318530718 * (i + 0.5) / dots - 1.5707963;
        oval_of.push_back({std::cos(angle) * 2.3, std::sin(angle) * 1.65});
    }
    add_cut(to, turned(oval_of, {at.x, at.y}, turn, size), {at.x, at.y}, at.z, at.z + 0.32, 0.34, {glazed(tone::kRind), glazed(tone::kFat, 1), glazed(tone::kHam, 1.04)});
}

// Round and thin, with brown blisters. Somebody has torn a piece off it.
void add_flatbread(Modeller& to, const Vector& at, double turn, double size) {
    const bool fine = to.is_fine();
    const auto piece = [&](double from, double till, const Dot& middle, double own_turn) {
        // A part of a round, from one angle to another, closed by the line where it was torn
        Outline round;
        const int dots = fine ? 12 : 8;
        for (int i = 0; i < dots; i++) {
            const double angle = from + (till - from) * i / (dots - 1), far = 3.1 + 0.16 * std::sin(i * 2.6);
            round.push_back({std::cos(angle) * far, std::sin(angle) * far});
        }
        double x = 0, y = 0;
        for (const Dot& dot : round) x += dot.x / dots, y += dot.y / dots;
        for (Dot& dot : round) dot = {dot.x - x, dot.y - y};
        const Outline there = turned(round, {at.x + middle.x * size, at.y + middle.y * size}, turn + own_turn, size);
        add_cut(to, there, {at.x + middle.x * size, at.y + middle.y * size}, at.z, at.z + 0.55, 0.35, {baked(tone::kCrust, 0.9), baked(tone::kCrust, 1), baked(tone::kPaleClay, 1.02)});
    };
    piece(-2.5, 1.9, {0, 0}, 0);
    piece(2.1, 3.6, {-3.5, 0.9}, 0.5);
    if (!fine) return;
    for (const Dot& spot : {Dot{0.9, -1.1}, Dot{1.7, 0.7}, Dot{-0.3, 0.6}, Dot{0.2, -0.2}}) {
        add_lump(to, {at.x + spot.x * size, at.y + spot.y * size, at.z + 0.58}, {0.42, 0.34, 0.12}, spot.x, 0, baked(tone::kBaked, 1, 0.9));
    }
}

// Big bubbles stand on what boils.
void add_bubbles(Modeller& to, const Vessel& in, const Paint& paint, std::initializer_list<Dot> places) {
    double size = 0.86;
    for (const Dot& on : places) add_lump(to, in.at(on.x, on.y, 0.02), {size, size * 0.95, size * 0.55}, 0, 0, paint), size = 1.36 - size;
}

constexpr double kPeas = 1.35;  // The green of peas is a little yellow.

}  // namespace

void add_plain_pan(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, tone::kGravy, 1.1);
    add_morsels(to, pan, {{Kind::kMeat, -0.34, -0.40, 20, 0.9}, {Kind::kPotato, 0.34, -0.36, 60, 0.9}, {Kind::kLeaf, -0.02, -0.12, 30, 0.9}, {Kind::kPotato, -0.52, 0.22, 100, 0.85}, {Kind::kMeat, 0.44, 0.30, 140, 0.85}, {Kind::kCarrot, -0.04, 0.50, 260, 0.9}});
}

void add_pub_pan(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, tone::kTomato);
    add_morsels(to, pan, {{Kind::kOnion, -0.52, -0.55, 20, 0.9}, {Kind::kSausage, 0.10, -0.42, -14, 1}, {Kind::kLeaf, 0.72, -0.30, 60, 1}, {Kind::kSausage, -0.12, 0.05, -20, 1.05}, {Kind::kLeaf, -0.70, -0.05, -30, 1},
                          {Kind::kSausage, 0.12, 0.52, -10, 0.95}, {Kind::kOnion, 0.62, 0.22, 0, 0.8}, {Kind::kLeaf, -0.45, 0.62, 130, 1}, {Kind::kLeaf, 0.16, 0.14, 10, 1}});
}

// Butter melts on it, and it lies in its own fat.
void add_cowboys_breakfast(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, PaintBox::kPumpkinShade, 0.8);  // brown butter
    add_pancake(to, pan.middle + Vector{-0.1, 0.05, 0.05}, pan.radius * 0.80, 0.75);
    add_butter(to, pan.middle + Vector{-0.5, 0.3, 0.84}, 0.5, 1.5);
}

void add_cowboys_pan(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, tone::kGravy);
    add_morsels(to, pan, {{Kind::kBean, -0.45, -0.60, 20}, {Kind::kBean, 0.05, -0.62, 100}, {Kind::kCorn, 0.36, -0.42, 30, 1.2}, {Kind::kBean, -0.70, -0.15, 70}, {Kind::kCorn, -0.30, -0.28, 10, 1.2}, {Kind::kBean, 0.10, -0.16, 10},
                          {Kind::kBean, -0.28, 0.16, 130}, {Kind::kCorn, -0.62, 0.32, 40, 1.2}, {Kind::kBean, 0.62, 0.02, 60}, {Kind::kCorn, 0.24, 0.24, 0, 1.2}, {Kind::kBean, -0.12, 0.58, 0}, {Kind::kBean, 0.42, 0.56, 150},
                          {Kind::kLeaf, 0.02, 0.38, 40, 0.9}, {Kind::kLeaf, 0.42, -0.10, 120, 0.9}});
}

void add_elders_pan(Modeller& to, const Vessel& pan) {
    add_rice(to, pan, tone::kSaffron);
    const Vessel heap{pan.middle + Vector{0, 0, 0.35}, pan.radius, pan.flat};
    add_morsels(to, heap, {{Kind::kPepper, -0.35, -0.55, 20}, {Kind::kPea, 0.20, -0.62}, {Kind::kChickpea, 0.55, -0.35}, {Kind::kPea, -0.66, -0.12}, {Kind::kPepper, 0.30, -0.05, 120}, {Kind::kChickpea, -0.28, -0.05},
                          {Kind::kPepper, -0.48, 0.38, 60}, {Kind::kPea, 0.02, 0.32}, {Kind::kPea, 0.66, 0.18}, {Kind::kChickpea, 0.18, 0.66}, {Kind::kHerbs, 0.44, 0.44, 0, 0.7}});
}

void add_doris_pan(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, tone::kBroth);
    add_eyes(to, pan, tone::kYolk, {{0.02, 0.02}, {0.24, 0.24}, {-0.62, -0.16}, {-0.10, -0.66}, {-0.52, 0.56}, {0.74, -0.26}});
    add_morsels(to, pan, {{Kind::kCarrot, -0.42, -0.45, 80}, {Kind::kPotato, 0.26, -0.45, 20, 0.85}, {Kind::kLeaf, -0.05, -0.20, 40}, {Kind::kCarrot, 0.52, 0.06, 200}, {Kind::kLeaf, -0.70, 0.05, 100},
                          {Kind::kCarrot, -0.26, 0.28, 300}, {Kind::kPotato, 0.20, 0.58, 70, 0.8}, {Kind::kLeaf, 0.60, 0.50, 0}});
}

void add_witchs_pan(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, tone::kCream, 1);
    add_morsels(to, pan, {{Kind::kMushroom, -0.36, -0.48, 200, 0.9}, {Kind::kMushroom, 0.40, -0.40, 330, 0.95}, {Kind::kLeaf, 0.02, -0.40, 90}, {Kind::kMushroom, -0.40, 0.34, 130, 1}, {Kind::kLeaf, 0.66, 0.10, 40},
                          {Kind::kMushroom, 0.36, 0.42, 30, 0.95}, {Kind::kHerbs, 0.02, 0.02, 170, 0.6}});
}

void add_miners_pan(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, Box::kDarkIron, 0.55);  // a little fat on black iron, so the white of the eggs stands out
    add_morsels(to, pan, {{Kind::kEgg, -0.24, -0.28, 10, 0.86}, {Kind::kEgg, 0.30, 0.16, 60, 0.84}, {Kind::kBacon, -0.26, 0.60, 12, 0.72}, {Kind::kLeaf, 0.42, -0.50, 60, 0.7}});
}

void add_potters_porridge(Modeller& to, const Vessel& kettle) {
    add_sauce(to, kettle, tone::kCream, 1.02);
    add_bubbles(to, kettle, baked(tone::kCream, 1.05), {{-0.44, -0.42}, {0.44, 0.40}, {-0.06, 0.12}, {-0.50, 0.46}});
    // Somebody has to stir it.
    add_spoon(to, kettle.at(0.14, -0.10, -0.1), kettle.at(0.98, -0.92, 4.6), 1.5, painted(Box::kHoney, Matter::kWood, 0.9));
}

void add_witchs_brew(Modeller& to, const Vessel& kettle) {
    add_sauce(to, kettle, Box::kAmethyst, 0.62);
    add_bubbles(to, kettle, glazed(Box::kAmethyst, 1), {{-0.42, -0.46}, {0.40, -0.30}, {-0.10, 0.06}, {-0.56, 0.34}, {0.30, 0.52}});
}

void add_pea_soup(Modeller& to, const Vessel& kettle) {
    add_sauce(to, kettle, Box::kStalk, kPeas);
    add_bubbles(to, kettle, glazed(Box::kStalk, kPeas * 1.1), {{-0.46, -0.30}, {0.42, -0.40}, {0.10, 0.40}});
    add_morsels(to, kettle, {{Kind::kPea, -0.10, -0.56}, {Kind::kPea, 0.06, -0.06}, {Kind::kCarrot, 0.54, 0.14, 60, 0.8}, {Kind::kPea, -0.60, 0.22}, {Kind::kCarrot, -0.24, 0.58, 140, 0.8}});
}

void add_potato_soup(Modeller& to, const Vessel& kettle) {
    add_sauce(to, kettle, tone::kBroth, 1);
    add_morsels(to, kettle, {{Kind::kPotato, -0.38, -0.44, 20, 0.9}, {Kind::kLeaf, 0.10, -0.52, 60, 0.8}, {Kind::kPotato, 0.46, -0.20, 70, 0.9}, {Kind::kCarrot, -0.10, 0.02, 200, 0.9}, {Kind::kPotato, -0.50, 0.32, 130, 0.9}, {Kind::kLeaf, 0.44, 0.44, 0, 0.8}, {Kind::kPotato, 0.06, 0.58, 40, 0.8}});
}

void add_corn_soup(Modeller& to, const Vessel& kettle) {
    add_sauce(to, kettle, tone::kYolk, 0.95);
    add_morsels(to, kettle, {{Kind::kCorn, -0.36, -0.50, 20, 1.1}, {Kind::kPepper, 0.24, -0.44, 60}, {Kind::kLeaf, -0.56, -0.02, 30, 0.8}, {Kind::kCorn, 0.10, 0.02, 70, 1.1}, {Kind::kPepper, -0.30, 0.44, 130}, {Kind::kLeaf, 0.56, 0.14, 100, 0.8}, {Kind::kCorn, 0.28, 0.56, 0, 1.1}});
}

void add_dwarves_potion(Modeller& to, const Vessel& kettle) {
    add_sauce(to, kettle, Box::kSapphire, 0.55);
    add_bubbles(to, kettle, glazed(Box::kPaleGlass, 1.05), {{0.40, -0.48}, {-0.36, -0.34}, {0.12, 0.08}, {-0.52, 0.40}, {0.46, 0.40}});
}

void add_miners_potatoes(Modeller& to, const Vessel& pan) {
    add_sauce(to, pan, tone::kGravy, 0.8);
    add_morsels(to, pan, {{Kind::kPotato, -0.10, -0.66, 20, 1.05}, {Kind::kBacon, -0.52, -0.40, 40, 0.6}, {Kind::kPotato, 0.44, -0.44, 70, 1.05}, {Kind::kPotato, -0.14, -0.14, 130, 1.1}, {Kind::kOnion, 0.62, 0, 0, 0.8}, {Kind::kPotato, -0.62, 0.12, 40, 1.05},
                          {Kind::kHerbs, 0.26, 0.10, 20, 1.1}, {Kind::kPotato, 0.50, 0.44, 100, 1.05}, {Kind::kBacon, -0.02, 0.54, -20, 0.6}, {Kind::kPotato, -0.42, 0.58, 10, 1}});
}

// Two slices lie before it, the knife is where he put it down, and he has begun with the bread.
void add_cowboys_ham(Modeller& to, const Vector& foot) {
    to.plate(rounded(foot.x - 5.4, foot.y - 5, foot.x + 5, foot.y + 4.3, 1.6), {foot.x, foot.y}, foot.z, foot.z + 0.8, 0.35, wood(Box::kDark, 1.05));
    const double on = foot.z + 0.8;
    add_ham(to, {foot.x - 1, foot.y - 1.9, on}, 1.04);
    add_ham_slice(to, {foot.x - 2.8, foot.y + 2.4, on}, 0.2, 0.86);
    add_ham_slice(to, {foot.x - 0.5, foot.y + 2.7, on + 0.28}, -0.25, 0.86);
    add_table_knife(to, {foot.x + 2.2, foot.y - 0.2, on}, {foot.x + 4.4, foot.y + 6, on}, 0.95);
    add_bread_slice(to, {foot.x + 7.6, foot.y + 5.4, foot.z}, -0.5, 1.12, true);
    add_crumbs(to, {{foot.x + 5.7, foot.y + 6.6, foot.z}, {foot.x + 9.4, foot.y + 7, foot.z}, {foot.x + 9.9, foot.y + 5.6, foot.z}, {foot.x + 1.2, foot.y + 0.9, on}}, tone::kCrust);
}

// The green heap in its middle is what everybody in the village puts on it.
void add_elders_dish(Modeller& to, const Vector& foot, double size) {
    const Vessel dish = add_bowl(to, foot, size, 2.7, {baked(Box::kTan, 0.95), baked(tone::kPaleClay, 1), glazed(Box::kDark, 0.8)}, 0.98);
    add_sauce(to, dish, tone::kGravy);
    add_spoon(to, dish.at(0.66, -0.52, -0.1), dish.at(1.45, -1.02, 2.6), 1.3, wood(Box::kHoney, 1.05));
    add_morsels(to, dish, {{Kind::kMeat, -0.30, -0.62, 15}, {Kind::kCarrot, 0.18, -0.66, 90}, {Kind::kPotato, -0.68, -0.22, 60}, {Kind::kCarrot, -0.36, -0.14, 200, 0.9}, {Kind::kMeat, 0.52, -0.22, 80}, {Kind::kHerbs, 0.03, -0.04, 30, 1.5},
                           {Kind::kPotato, 0.68, 0.22, 20}, {Kind::kMeat, -0.56, 0.34, 130}, {Kind::kPotato, 0.02, 0.50, 170, 1.05}, {Kind::kCarrot, 0.42, 0.52, 300}, {Kind::kCarrot, -0.30, 0.68, 240}});
    add_flatbread(to, {foot.x + 5.6, foot.y + 7.3, foot.z}, 0.3, 0.84);
}

void add_plain_dish(Modeller& to, const Vector& foot, double size) {
    const Vessel dish = add_bowl(to, foot, size, 2.6, {baked(Box::kCopper, 0.9), baked(Box::kCopper, 1.05), glazed(Box::kDark, 0.8)}, 0.98);
    add_sauce(to, dish, tone::kGravy);
    add_spoon(to, dish.at(0.56, -0.44, -0.1), dish.at(1.36, -1.10, 2.8), 1.3, wood(Box::kHoney, 1.05));
    add_morsels(to, dish, {{Kind::kPotato, -0.40, -0.56, 20}, {Kind::kMeat, 0.10, -0.66, 80}, {Kind::kCarrot, -0.68, 0.04, 200}, {Kind::kHerbs, -0.02, 0, 30, 1.4}, {Kind::kPotato, 0.64, 0.08, 60},
                           {Kind::kMeat, -0.30, 0.50, 130}, {Kind::kCarrot, 0.34, 0.56, 300}});
}

// He eats behind his counter: noodles, half an egg, and what hangs over it. The sticks lie across the bowl.
void add_shopkeepers_noodles(Modeller& to, const Vector& foot, double size) {
    const Vessel bowl = add_bowl(to, foot, size, 3, {glazed(Box::kDarkRed, 1), glazed(Box::kScarlet, 0.9), glazed(Box::kLinen, 0.8)}, 0.98);
    add_sauce(to, bowl, tone::kBroth, 0.86);
    const int threads = to.is_fine() ? 7 : 4;
    for (int i = 0; i < threads; i++) {
        const double row = -0.62 + 1.24 * i / (threads - 1), edge = std::fabs(row) + 0.11, half = std::sqrt(1 - edge * edge) * 0.92;
        to.surface(to.is_fine() ? 9 : 4, 1, painted(i % 2 ? tone::kCrumb : tone::kPotato, Matter::kClay, 1.02, 1), [&](double across, double below) {
            const double x = (across * 2 - 1) * half;
            return bowl.at(x, row + 0.075 * std::sin(x * 9 + i * 2.1) + (below - 0.5) * (to.is_fine() ? 0.13 : 0.22), 0.14 + 0.10 * std::cos(x * 9 + i * 2.1) + 0.02 * i);
        });
    }
    const Vessel heap{bowl.middle + Vector{0, 0, 0.40}, bowl.radius, bowl.flat};  // what lies on them
    const auto egg = [&](double x, double y, double turn) {
        Outline half;
        const int dots = to.is_fine() ? 14 : 8;
        for (int i = 0; i < dots; i++) {
            const double angle = 6.28318530718 * (i + 0.5) / dots - 1.5707963;
            half.push_back({std::cos(angle) * 1.75, std::sin(angle) * 1.35});
        }
        const Vector at = heap.at(x, y);
        add_cut(to, turned(half, {at.x, at.y}, turn), {at.x, at.y}, at.z, at.z + 0.85, 0.62, {glazed(tone::kEggWhite, 0.95), glazed(tone::kEggWhite, 0.98), glazed(tone::kYolk, 1.02)});
    };
    add_morsels(to, heap, {{Kind::kHerbs, 0.30, -0.42, 10, 1.3}, {Kind::kMeat, -0.52, 0.12, 100, 1}, {Kind::kPea, 0.62, 0.10, 0, 0.9}, {Kind::kLeaf, 0.10, 0.66, 20, 1.1}});
    egg(-0.26, -0.44, 0.3), egg(0.18, 0.24, -0.4);
    for (const double y : {-2.1, -0.9}) add_stick(to, {{foot + Vector{size * 0.62, y - 1.6, 3.3}, 0.20}, {foot + Vector{size * 1.36, y + (y < -1.5 ? -4.4 : -3.6), 3.75}, 0.26}}, wood(Box::kDarkRed, 1.1));
}

// Cream in the green, and croutons in a corner of it. The spoon stands ready.
void add_philosophers_soup(Modeller& to, const Vector& foot, double size) {
    const Vessel dish = add_bowl(to, foot, size, 2.7, {glazed(Box::kLinen, 0.86), glazed(Box::kLinen), glazed(Box::kGreyLinen, 0.8)}, 0.98);
    add_sauce(to, dish, Box::kStalk, kPeas);
    add_swirl(to, dish, 0.7, painted(tone::kCream, Matter::kClay, 1.02, 1));
    add_spoon(to, dish.at(0.34, -0.20, 0), dish.at(1.24, -1.12, 3.4), 1.35, steel(Box::kPaleSteel, 0.95));
    for (const Dot& on : {Dot{-0.52, -0.42}, Dot{-0.66, 0.02}, Dot{-0.36, -0.70}, Dot{-0.34, 0.60}, Dot{0.02, 0.76}}) {
        add_lump(to, dish.at(on.x, on.y, 0.05), {0.74, 0.68, 0.62}, on.x * 4, 1, baked(tone::kPaleClay, 1.05));
    }
    add_morsels(to, dish, {{Kind::kPea, -0.10, -0.76}, {Kind::kPea, 0.68, 0.14}, {Kind::kPea, 0.50, 0.42}, {Kind::kPea, 0.36, 0.64}, {Kind::kPea, -0.70, 0.34}});
}

void add_farmers_dish(Modeller& to, const Vector& foot, double size) {
    const Vessel dish = add_plate(to, foot, size * 1.02, {baked(Box::kOldCopper, 0.9), baked(Box::kWornCopper, 0.95), baked(Box::kOldCopper, 1.05)}, 0.98, {0.80});
    add_cob(to, dish.at(0.20, -0.32), 0.12, 0.94, 1);
    add_cob(to, dish.at(0.24, 0.24), -0.20, 0.94, 0.52);
    add_butter(to, dish.at(0.14, -0.33, 1.32), 0.4, 1.05);
    add_morsels(to, dish, {{Kind::kCorn, -0.36, 0.66, 30}, {Kind::kCorn, 0.50, 0.66, 80}});
}

void add_soldiers_platter(Modeller& to, const Vector& foot, double size) {
    const Vessel dish = add_plate(to, foot, size, {wood(Box::kBrown, 0.95), wood(Box::kHoney), wood(Box::kTan, 0.9)}, 0.92);
    add_drumstick(to, dish.at(-0.36, -0.52), 3.0, 0.9);
    add_morsels(to, dish, {{Kind::kPotato, 0.28, -0.64, 20, 1.1}, {Kind::kPotato, 0.72, -0.26, 80, 1.1}, {Kind::kHerbs, 0.04, -0.12, 0, 1.5}, {Kind::kPotato, -0.74, 0.04, 50, 1.1}, {Kind::kCarrot, 0.42, 0.16, 60}});
    add_drumstick(to, dish.at(-0.14, 0.42), 0.25, 0.9);
    add_drumstick(to, dish.at(0.44, 0.66), 2.7, 0.75, true);
}

}  // namespace beyond
