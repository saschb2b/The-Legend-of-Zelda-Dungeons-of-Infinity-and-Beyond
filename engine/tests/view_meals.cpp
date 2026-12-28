// The meals of the village (view/meals.h): whoever has a fire has something over it at every hour, and what is laid lies on a table.
#include "view/meals.h"

#include <algorithm>
#include <string>
#include <vector>

#include "system_checks.h"
#include "view/models.h"
#include "view/prop_builder.h"

using namespace beyond;

namespace {

constexpr Mealtime::Part kParts[] = {Mealtime::kNight, Mealtime::kMorning, Mealtime::kNoon, Mealtime::kAfternoon, Mealtime::kEvening};

struct Box {
    Vector from{1000, 1000, 1000}, to{-1000, -1000, -1000};
    bool holds(const Vector& at, double around) const {
        return at.x > from.x - around && at.x < to.x + around && at.y > from.y - around && at.y < to.y + around && at.z > from.z - around && at.z < to.z + around;
    }
};
Box box_of(const std::vector<Corner>& corners) {
    Box box;
    for (const Corner& corner : corners) {
        const Vector at{corner.x, corner.y, corner.z};
        box.from = {std::min(box.from.x, at.x), std::min(box.from.y, at.y), std::min(box.from.z, at.z)};
        box.to = {std::max(box.to.x, at.x), std::max(box.to.y, at.y), std::max(box.to.z, at.z)};
    }
    return box;
}

void test_hours() {
    const struct {
        double hour;
        Mealtime::Part part;
    } kHours[] = {{0, Mealtime::kNight}, {5.9, Mealtime::kNight}, {6, Mealtime::kMorning}, {11, Mealtime::kNoon}, {14, Mealtime::kAfternoon}, {18, Mealtime::kEvening}, {22, Mealtime::kNight}};
    for (const auto& one : kHours) check(Mealtime::part_at(one.hour) == one.part, "the part of the day at " + std::to_string(one.hour));
}

// No pot over a fire is ever empty, and its steam rises from what is in it.
void test_fires() {
    for (const Meal& meal : all_meals()) {
        const std::string where = std::to_string(meal.floor) + ":" + std::to_string(meal.room) + ", tile " + std::to_string(meal.column) + ", " + std::to_string(meal.row);
        for (const Mealtime::Part part : kParts) {
            Props::Home home;
            home.floor = meal.floor;
            home.room = meal.room;
            home.when.part = part;
            check(find_meal(home, meal.column, meal.row) != nullptr, "there is a meal at every hour in " + where);
        }
        check(meal.much > 0 && meal.much <= 1, "it steams in " + where);
        if (!meal.model) continue;
        for (const bool fine : {true, false}) {
            std::vector<Corner> corners;
            Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
            meal.model(to, 0);
            check(!corners.empty() && box_of(corners).holds(meal.hot, 0), "its steam comes out of it in " + where);
        }
    }
    check(find_meal(Props::Home{}, 72, 76) == nullptr, "everywhere else there is what everybody cooks");
}

// What somebody has laid stands on its table, is no larger than one, and is there in every season.
void test_laid() {
    const Lay kAll[] = {add_cold_soup, add_ladys_tea, add_potters_breakfast, add_librarians_tea, add_pirates_plate, add_miners_bread, add_guests_plate, add_smiths_lunch};
    int number = 0;
    for (const Lay lay : kAll) {
        const std::string which = "meal " + std::to_string(number++);
        for (const Mealtime::Part part : kParts) {
            for (const Season::Kind season : {Season::kNone, Season::kSpring, Season::kSummer, Season::kAutumn}) {
                for (const bool fine : {true, false}) {
                    std::vector<Corner> corners;
                    Modeller to(space_on_floor(0, 0, 0, 0, 0), fine, corners);
                    const Steams steams = lay(to, {0, 0, 0}, {part, season, season == Season::kNone});
                    const Box box = box_of(corners);
                    check(!corners.empty() && box.from.z > -0.05, which + " stands on its table");
                    check(box.to.x - box.from.x < 30 && box.to.y - box.from.y < 26 && box.to.z < 12, which + " is no larger than a table");
                    check(steams.much >= 0 && steams.much <= 1 && (steams.much <= 0 || box.holds(steams.at, 0.5)), which + " steams where it is hot");
                }
            }
        }
    }
}

// The game may have moved a table. Then nothing hangs in the air.
void test_tables() {
    for (const int room : {8, 12, 14, 15, 17, 19, 20}) {
        Props props;
        props.home.floor = 6;
        props.home.room = room;
        PropBuilder builder(props, true);
        lay_tables(builder, props, true);
        builder.finish();
        check(props.corners.empty() && props.hot.empty(), "without its table there is no meal in 6:" + std::to_string(room));
    }
}

}  // namespace

int main() {
    test_hours();
    test_fires();
    test_laid();
    test_tables();
    return result();
}
