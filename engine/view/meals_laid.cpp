#include <iterator>
#include <vector>

#include "view/chance.h"
#include "view/furniture.h"
#include "view/meals.h"
#include "view/prop_builder.h"

// Whose meal stands where.

namespace beyond {

namespace {

template <Cook kCook>
void add_stove_of(Modeller& to, int seed) { add_stove(to, seed, kCook); }
template <Cook kCook>
void add_fireplace_of(Modeller& to, int seed) { add_fireplace(to, seed, kCook); }
template <Cook kCook>
void add_range_of(Modeller& to, int seed) { add_range(to, seed, kCook); }

// The dish on a table is a body of its own (kUponTable) with its foot at the front.
template <void (*kDish)(Modeller&, const Vector&, double)>
void add_dish_of(Modeller& to, int) { kDish(to, {8, -7, 0}, 7.4); }

constexpr int kVillage = 6, kMine = 10;
constexpr Vector kPan{16, 20.4, 12.6}, kLargePan{24, 14.6, 17.8}, kKettle{16, 23.4, 16.6};
constexpr double kUnderHood = 15;
constexpr Meal kMeals[] = {
    {kVillage, 8, 72, 76, add_fireplace_of<add_potters_porridge>, kKettle, 0.7, Mealtime::kAlways, kUnderHood},
    {kVillage, 9, 76, 76, add_stove_of<add_cowboys_breakfast>, kPan, 0.7, Mealtime::kMorning},
    {kVillage, 9, 76, 76, add_stove_of<add_cowboys_pan>, kPan, 0.9},
    {kVillage, 11, 50, 90, add_dish_of<add_shopkeepers_noodles>, {8, -7, 2.8}, 0.7},
    {kVillage, 13, 72, 76, add_fireplace_of<add_witchs_brew>, kKettle, 0.9, Mealtime::kAlways, kUnderHood},
    {kVillage, 13, 76, 76, add_stove_of<add_witchs_pan>, kPan, 0.8},
    {kVillage, 16, 76, 76, add_stove_of<add_elders_pan>, kPan, 0.7},
    {kVillage, 16, 58, 76, nullptr, {10.4, 12.6, 15.6}, 0.75},
    {kVillage, 17, 76, 76, add_stove_of<add_doris_pan>, kPan, 0.8},
    {kVillage, 18, 72, 76, add_fireplace_of<add_pea_soup>, kKettle, 0.8, Mealtime::kAlways, kUnderHood},
    {kVillage, 18, 50, 90, add_dish_of<add_philosophers_soup>, {8, -7, 2.8}, 0.7},
    {kVillage, 19, 72, 76, add_fireplace_of<add_potato_soup>, kKettle, 0.8, Mealtime::kAlways, kUnderHood},
    {kVillage, 19, 80, 76, add_range_of<add_pub_pan>, kLargePan, 1},
    {kVillage, 21, 72, 76, add_fireplace_of<add_corn_soup>, kKettle, 0.8, Mealtime::kAlways, kUnderHood},
    {kVillage, 21, 50, 90, add_dish_of<add_farmers_dish>, {8, -8, 2.4}, 0.45},
    {kMine, 30, 72, 76, add_fireplace_of<add_dwarves_potion>, kKettle, 0.8, Mealtime::kAlways, kUnderHood},
    {kMine, 42, 80, 76, add_range_of<add_miners_potatoes>, kLargePan, 0.8},
    {kMine, 42, 76, 76, add_stove_of<add_miners_pan>, kPan, 0.9},
};

// What the game has left empty. The place is that of the middle of the meal in its drawing, in pixels of the room.
struct Laid {
    int floor, room;
    double x, y;
    Lay lay;
    double up = 0;               // The boards of the waved table lie so much higher than its drawing says.
    double wide = 0, deep = 0;   // half of what it darkens on the table
};
constexpr double kWaved = 1;
constexpr Laid kLaid[] = {
    {kVillage, 8, 184, 166, add_potters_breakfast, kWaved, 5.6, 5},
    {kVillage, 12, 168, 186, add_smiths_lunch},
    {kVillage, 14, 168, 193, add_pirates_plate},
    {kVillage, 15, 72, 174, add_librarians_tea, kWaved},
    {kVillage, 17, 58.4, 185.6, add_cold_soup, 0, 5.6, 4.8},
    {kVillage, 19, 176.5, 353.8, add_guests_plate},
    {kVillage, 20, 192, 126, add_ladys_tea, kWaved},
    {kMine, 30, 96, 90, add_miners_bread},
};

}  // namespace

std::vector<Meal> all_meals() { return {std::begin(kMeals), std::end(kMeals)}; }

const Meal* find_meal(const Props::Home& home, int column, int row) {
    for (const Meal& meal : kMeals) {
        if (meal.floor == home.floor && meal.room == home.room && meal.column == column && meal.row == row && home.when.is(meal.when)) return &meal;
    }
    return nullptr;
}

void lay_tables(PropBuilder& builder, Props& props, bool fine) {
    constexpr double kDark = 0.40, kOver = 0.12;
    for (const Laid& laid : kLaid) {
        if (laid.floor != props.home.floor || laid.room != props.home.room) continue;
        const double x = props.x + laid.x, y = props.y + laid.y;
        Spot spot{y, 0, y, y};
        if (!props.find_spot(x, y, false, spot)) continue;  // the game has moved its table
        const Vector foot{x, spot.y, spot.z + laid.up};
        std::vector<Corner> corners;
        for (int i = 0; laid.wide > 0 && i < 4; i++) {
            const PropBuilder::Look look{i % 2 ? 1.0 : -1.0, i / 2 ? 1.0 : -1.0, 1, Matter::kShade};
            corners.push_back(PropBuilder::corner(foot.x + look.across * laid.wide, foot.y + look.down * laid.deep, foot.z + kOver, look, kDark, 0, 0));
        }
        Modeller to(space_on_floor(foot.x, foot.y, foot.z, 0, 0), fine, corners);
        const Steams steams = laid.lay(to, {0, 0, 0}, props.home.when);
        builder.add_body({Props::kOnUpper, builder.row_of(spot.order), PropBuilder::kBodyTurn, spot.order + 0.5, 0}, corners);
        if (steams.much > 0) props.hot.push_back({foot.x + steams.at.x, foot.y + steams.at.y, foot.z + steams.at.z, steams.much, Props::Hot::kHigh, spot.order + 0.5});
    }
}

}  // namespace beyond
