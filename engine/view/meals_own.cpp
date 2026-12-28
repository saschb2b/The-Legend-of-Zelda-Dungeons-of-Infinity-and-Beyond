#include <cmath>

#include "view/meals.h"

// What people have laid for themselves. The game has left their tables empty.

namespace beyond {

namespace {

using namespace food;
using Paint = Modeller::Paint;
using Box = PaintBox;

Paint glazed(PaintBox::Colour colour, double light = 1, double foot = 0.7) { return painted(colour, Matter::kGlaze, light, foot); }
Paint baked(PaintBox::Colour colour, double light = 1, double foot = 0.7) { return painted(colour, Matter::kClay, light, foot); }
Paint wood(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kWood, light); }
Paint steel(PaintBox::Colour colour, double light = 1) { return painted(colour, Matter::kSteel, light); }

struct On {
    const Vector& foot;
    double up = 0;
    Vector operator()(double x, double y) const { return {foot.x + x, foot.y + y, foot.z + up}; }
};

// She bakes what the year gives: with violets in spring, strawberries in summer, pumpkin and nuts in autumn, gingerbread with cranberries when it snows, and
// chocolate at any other time.
Cake cake_of(const Mealtime& when) {
    if (when.snows) return {tone::kBaked, tone::kIcing, Box::kSnow, Box::kCarmine};
    switch (when.season) {
        case Season::kSpring: return {tone::kSponge, tone::kYolk, tone::kIcing, Box::kAmethyst};
        case Season::kSummer: return {tone::kSponge, tone::kBerry, tone::kIcing, tone::kBerry};
        case Season::kAutumn: return {tone::kBaked, tone::kCream, tone::kCarrot, Box::kUmber};
        case Season::kNone: break;
    }
    return {Box::kPumpkinShade, tone::kIcing, Box::kPumpkinShade, tone::kIcing};
}

}  // namespace

// A neighbour has filled the bowl from her pan and laid the spoon beside it. Both are as they were put there.
Steams add_cold_soup(Modeller& to, const Vector& foot, const Mealtime&) {
    const Vessel bowl = add_bowl(to, foot, 4.6, 2.6, {glazed(Box::kLinen, 0.92), glazed(Box::kLinen), glazed(Box::kSky, 0.85)}, 0.96);
    add_sauce(to, bowl, tone::kBroth, 0.96);
    add_eyes(to, bowl, tone::kYolk, {{0.12, -0.16}, {0.34, 0.50}, {-0.62, 0.08}, {-0.04, -0.70}, {0.08, 0.62}});
    add_morsels(to, bowl, {{Kind::kCarrot, -0.34, -0.36, 90, 0.9}, {Kind::kLeaf, 0.26, -0.44, 30, 0.9}, {Kind::kCarrot, 0.44, 0.06, 190, 0.9}, {Kind::kLeaf, -0.10, 0.10, 100, 0.9}, {Kind::kCarrot, -0.26, 0.50, 300, 0.85}});
    add_spoon(to, {foot.x + 6.1, foot.y - 1.6, foot.z}, {foot.x + 6.7, foot.y + 4.4, foot.z + 0.3}, 1, steel(Box::kPaleSteel, 0.9));
    return {};
}

// Her best cloth lies on the table. She bakes a cake every morning, and in the afternoon she has guests: tea, and a cup before each stool. Late at night a last
// piece is left.
Steams add_ladys_tea(Modeller& to, const Vector& foot, const Mealtime& when) {
    const Ware white{glazed(Box::kLinen, 0.92), glazed(Box::kBlush, 0.95), glazed(Box::kLinen, 0.96)}, inside{glazed(Box::kLinen, 0.92), glazed(Box::kBlush, 0.95), glazed(Box::kSpice, 0.9)};
    const Cake cake = cake_of(when);
    constexpr double kSeams = 0.3;  // of the boards of her table
    const On at{foot, kSeams + 0.15};
    const bool has_guests = when.is(Mealtime::kAfternoon), eats = has_guests || when.is(Mealtime::kNoon);
    add_cloth(to, foot, {7, -5}, {7, 5}, Box::kMauve, Box::kLinen, kSeams);
    const auto cup = [&](const Vector& there, const Dot& ear) {
        add_plate(to, there, 2.45, white, 1, {0.68, 1.33});
        add_sauce(to, add_cup(to, there + Vector{0, 0, 0.62}, 1.6, 2, inside, ear), tone::kTea, 0.92);
    };
    if (has_guests) cup(at(4.6, -7), {0.9, -0.4});
    if (eats) add_teapot(to, at(-3.8, -5), 2.6, -2.75, white);
    // As the hands of a clock go from the east. One looks into the cut in the south.
    struct Gone {
        double from, till;
    };
    const Gone gone = when.is(Mealtime::kMorning) ? Gone{0, 0} : when.is(Mealtime::kNoon) ? Gone{1.25, 2.05} : has_guests ? Gone{1, 2.3} : when.is(Mealtime::kEvening) ? Gone{0.35, 3.25} : Gone{0.45, 5.75};
    const Vessel stand = add_plate(to, at(4.4, 0.5), 5.6, white, 1, {0.86, 4.2, gone.from, gone.till});
    add_cake(to, stand.middle, 4.4, 3.2, gone.from, gone.till, cake);
    if (when.is(Mealtime::kEvening | Mealtime::kNight)) add_crumbs(to, {stand.at(-0.24, 0.33, 0.05), stand.at(0.08, 0.47, 0.05), stand.at(-0.41, 0.08, 0.05)}, cake.sponge);
    if (when.is(Mealtime::kMorning | Mealtime::kNight)) return {};
    const Vessel plate = add_plate(to, at(-7.4, 1.8), 3.5, white);
    if (eats) add_cake_slice(to, plate.middle, 3.7, 2.7, 0.5, 0.62, cake);
    add_crumbs(to, {plate.at(0.75, -0.2, 0.05), plate.at(0.5, 0.6, 0.05)}, cake.sponge);
    if (!eats) {
        add_fork(to, plate.at(-0.5, 0.2, 0.1), plate.at(0.9, -0.5, 0.9), 0.7);
        return {};
    }
    cup(at(-1.4, 7.4), {0.8, 0.6});
    return {{-7.8, -6.6, 4.2}, 0.6};
}

// She eats from her own work: porridge with honey and berries, and milk. Later the bowl stands there empty, for she has gone back to her wheel.
Steams add_potters_breakfast(Modeller& to, const Vector& foot, const Mealtime& when) {
    const On at{foot};
    const Paint blue = glazed(Box::kBlueGlass, 1.1, 0.6);
    add_jug(to, at(6.6, -5), 2.5, 5, blue, Box::kLinen);
    const Vessel bowl = add_bowl(to, at(-1.4, -0.4), 4.9, 2.8, {blue, glazed(Box::kPaleGlass), glazed(Box::kBlueGlass, 0.9)}, 0.97);
    const Paint spoon = wood(Box::kHoney, 1.05);
    if (when.is(Mealtime::kMorning)) {
        add_sauce(to, bowl, tone::kCream, 1.06);
        add_swirl(to, bowl, 0.9, glazed(Box::kYolk, 0.95, 0.95));
        for (const Dot& on : {Dot{-0.10, -0.22}, Dot{0.22, 0.02}, Dot{-0.16, 0.14}}) add_lump(to, bowl.at(on.x, on.y, 0.1), {0.72, 0.68, 0.66}, 0, 0, glazed(tone::kBerry, 1.05, 0.55));
        add_spoon(to, bowl.at(0.55, 0.30, -0.1), bowl.at(1.62, 0.62, 2), 1, spoon);
        add_bread_slice(to, at(6, 3.6), 0.4, 1);
        add_butter(to, at(6.1, 3.5) + Vector{0, 0, 0.66}, 0.3);
        return {{-1.4, -0.4, 2.6}, 0.7};
    }
    const Vessel left{bowl.middle + Vector{0, 0, -0.05}, bowl.radius, bowl.flat};
    add_sauce(to, left, Box::kPaleGlass, 0.8);
    add_swirl(to, left, 0.5, glazed(tone::kCream, 1, 0.95));
    add_spoon(to, left.at(-0.10, 0.05), left.at(1.30, 0.90, 1.8), 1, spoon);
    add_crumbs(to, {at(5.4, 3), at(6.6, 4.2), at(4.7, 4.6)}, tone::kCrust);
    return {};
}

// He reads while he eats. That is forbidden, but not to him.
Steams add_librarians_tea(Modeller& to, const Vector& foot, const Mealtime& when) {
    const On at{foot};
    const Ware white{glazed(Box::kLinen, 0.92), glazed(Box::kSteelBlue), glazed(Box::kLinen, 0.96)};
    const bool sleeps = when.is(Mealtime::kNight);
    const Vessel plate = add_plate(to, at(-3.5, 0.6), 4.3, white, 1, {0.74});
    if (!sleeps) add_biscuit(to, plate.at(-0.47, -0.27), 1.45);
    if (when.is(Mealtime::kMorning | Mealtime::kNoon)) add_biscuit(to, plate.at(0.47, -0.27), 1.45);
    if (!sleeps) add_biscuit(to, plate.at(0, 0.54), 1.45, {1, 0.6});
    add_crumbs(to, {plate.at(0.58, 0.44, 0.05), plate.at(0.62, 0.62, 0.05)}, tone::kCrust);
    add_plate(to, at(4, -1.4), 2.5, white, 1, {0.68, 1.37});
    add_sauce(to, add_cup(to, at(4, -1.4) + Vector{0, 0, 0.62}, 1.65, 2.1, {white.outside, white.rim, glazed(Box::kSpice, 0.9)}, {0.8, 0.6}), tone::kTea, sleeps ? 0.6 : 0.92);
    return sleeps ? Steams{} : Steams{{4, -1.4, 2.6}, 0.45};
}

// What is left of his catch, on a plate of tin
Steams add_pirates_plate(Modeller& to, const Vector& foot, const Mealtime&) {
    const Vessel plate = add_plate(to, foot, 6.2, {steel(Box::kSteel, 0.8), steel(Box::kPaleSteel, 0.95), steel(Box::kSteel, 0.9)}, 0.92);
    add_fishbones(to, plate.at(0.08, 0.02), 0.35, 0.94);
    add_lump(to, plate.at(-0.42, 0.72), {1.15, 0.6, 0.62}, 0.5, 0.2, glazed(Box::kYolk, 1.05));
    return {};
}

// Down there they eat what keeps: bread and an onion, in the cloth in which somebody has given it to them.
Steams add_miners_bread(Modeller& to, const Vector& foot, const Mealtime&) {
    const On at{foot, 0.25};
    add_cloth(to, foot, {7.4, 0.9}, {-0.7, 5.4}, Box::kLinen, Box::kDarkRed);
    add_loaf(to, at(-0.6, 3.1), 2.5, 6.2, 2.8, 1.05);
    add_onion(to, at(4.2, -1.8), 1.05, false);
    add_onion(to, at(4.4, 2), 1, true);
    return {};
}

// A guest has sat here a moment ago.
Steams add_guests_plate(Modeller& to, const Vector& foot, const Mealtime&) {
    const On at{foot};
    const Vessel plate = add_plate(to, foot, 5.4, {glazed(Box::kLinen, 0.9), glazed(Box::kSea, 1.1), glazed(Box::kLinen, 0.94)}, 0.97, {0.74});
    add_morsels(to, plate, {{Kind::kPotato, -0.40, -0.52, 20, 0.92}, {Kind::kPotato, 0.26, -0.60, 80, 0.92}, {Kind::kPea, 0.74, -0.32}, {Kind::kPea, 0.42, -0.08}, {Kind::kPea, 0.80, 0.10}});
    add_drumstick(to, plate.at(-0.20, 0.30), 0.36, 0.98);
    add_fork(to, at(7, -2.6), at(7.3, 3.4) + Vector{0, 0, 0.3}, 0.8);
    return {{0, 0, 1.9}, 0.6};
}

// Nobody has brought anything better.
Steams add_prisoners_bowl(Modeller& to, const Vector& foot, const Mealtime&) {
    const Vessel bowl = add_bowl(to, foot, 4, 2.2, {steel(Box::kDullSteel, 0.9), steel(Box::kSteel, 0.95), steel(Box::kDullSteel, 0.75)}, 0.96);
    add_sauce(to, bowl, Box::kOldStone, 0.7);
    add_lump(to, {foot.x + 5.6, foot.y + 1.4, foot.z}, {1.7, 1.2, 1}, 0.5, 0.4, baked(tone::kCrust, 0.9, 0.55));
    return {};
}

// The smith has to stay with his goods, so he has it with him.
Steams add_smiths_lunch(Modeller& to, const Vector& foot, const Mealtime&) {
    const On at{foot, 0.25};
    add_cloth(to, foot, {6.1, -1.1}, {0.9, 4.9}, Box::kSea, Box::kLinen);
    add_cheese(to, at(-2.2, -0.6), 0.5, 1.1);
    add_bread_slice(to, at(2.6, -1), 0.3, 1);
    add_onion(to, at(1.4, 2.6), 0.8, true);
    return {};
}

}  // namespace beyond
