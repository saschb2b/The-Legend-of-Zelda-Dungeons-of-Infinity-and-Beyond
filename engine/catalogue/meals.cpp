// What people have laid for themselves (view/meals.h). What is in their pans belongs to the bodies of their stoves (furniture.cpp).
#include <utility>

#include "catalogue/gather.h"
#include "view/hen.h"
#include "view/meals.h"

namespace beyond {

namespace {

struct Laid {
    const char* key;
    const char* state;
    Lay lay;
    Mealtime when = {};
};
constexpr Laid kLaid[] = {
    {"meal potter", "in the morning", add_potters_breakfast, {Mealtime::kMorning}},
    {"meal potter", "later", add_potters_breakfast},
    {"meal smith", "", add_smiths_lunch},
    {"meal pirate", "", add_pirates_plate},
    {"meal librarian", "", add_librarians_tea},
    {"meal ill", "", add_cold_soup},
    {"meal guest", "", add_guests_plate},
    {"meal miners", "", add_miners_bread},
    {"meal lady", "in the morning", add_ladys_tea, {Mealtime::kMorning}},
    {"meal lady", "in spring", add_ladys_tea, {Mealtime::kNoon, Season::kSpring}},
    {"meal lady", "with guests", add_ladys_tea, {Mealtime::kAfternoon, Season::kSummer}},
    {"meal lady", "in the evening", add_ladys_tea, {Mealtime::kEvening, Season::kAutumn}},
    {"meal lady", "at night in winter", add_ladys_tea, {Mealtime::kNight, Season::kNone, true}},
};

}  // namespace

void add_meals(Bodies& to) {
    for (const Laid& laid : kLaid) {
        Body body;
        body.key = laid.key;
        body.state = laid.state;
        body.place = Body::kOnFurniture;
        body.build = modelled([&laid](Modeller& modeller) { laid.lay(modeller, {0, 0, 0}, laid.when); });
        to.push_back(std::move(body));
    }
    Body nest;
    nest.key = "nest hen";
    nest.place = Body::kOnFurniture;
    nest.build = modelled([](Modeller& modeller) { add_nest_behind(modeller), add_nest_before(modeller); });
    to.push_back(std::move(nest));
}

}  // namespace beyond
