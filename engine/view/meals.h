// The meals of the village: what is in the pans and on the tables of each home, who cooked it, and who was just eating it. Nobody can take any of it. What one can
// take is drawn by the game.
//
// Where the game has drawn a dish, a pan or a ham there is one here, too, and it is what its drawing says. What that leaves open is what these people would cook.
// On a few tables that it has left empty somebody eats as well (lay_tables).
//
// Plain functions, so they can be tested by themselves.
#pragma once

#include <vector>

#include "view/food.h"
#include "view/props.h"
#include "view/village_models.h"

namespace beyond {

class PropBuilder;

// In pans
void add_plain_pan(Modeller& to, const food::Vessel& pan);          // stew, wherever nobody is known
void add_pub_pan(Modeller& to, const food::Vessel& pan);            // sausages in tomatoes
void add_cowboys_breakfast(Modeller& to, const food::Vessel& pan);  // a pancake,
void add_cowboys_pan(Modeller& to, const food::Vessel& pan);        // and for the rest of the day beans and corn
void add_elders_pan(Modeller& to, const food::Vessel& pan);         // yellow rice of the desert
void add_doris_pan(Modeller& to, const food::Vessel& pan);          // broth with carrots
void add_witchs_pan(Modeller& to, const food::Vessel& pan);         // mushrooms
void add_miners_pan(Modeller& to, const food::Vessel& pan);         // eggs and bacon,
void add_miners_potatoes(Modeller& to, const food::Vessel& pan);    // and fried potatoes

// In kettles over a fire
void add_potters_porridge(Modeller& to, const food::Vessel& kettle);
void add_witchs_brew(Modeller& to, const food::Vessel& kettle);     // Merv's own, against baldness
void add_pea_soup(Modeller& to, const food::Vessel& kettle);        // the philosopher's
void add_potato_soup(Modeller& to, const food::Vessel& kettle);     // of the pub
void add_corn_soup(Modeller& to, const food::Vessel& kettle);       // of the farmer
void add_dwarves_potion(Modeller& to, const food::Vessel& kettle);  // They sell it.

// Dishes that the game has drawn. `foot` is the middle of what they stand around, on the table, and a dish is `size` wide from there.
void add_cowboys_ham(Modeller& to, const Vector& foot);
void add_elders_dish(Modeller& to, const Vector& foot, double size);
void add_plain_dish(Modeller& to, const Vector& foot, double size);         // stew, wherever nobody is known
void add_shopkeepers_noodles(Modeller& to, const Vector& foot, double size);
void add_philosophers_soup(Modeller& to, const Vector& foot, double size);  // of peas, with cream
void add_farmers_dish(Modeller& to, const Vector& foot, double size);       // maize
void add_soldiers_platter(Modeller& to, const Vector& foot, double size);   // for all of them

// What people have laid for themselves (meals_own.cpp), and where it steams, as seen from `foot`
struct Steams {
    Vector at;
    double much = 0;
};
using Lay = Steams (*)(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_cold_soup(Modeller& to, const Vector& foot, const Mealtime& when);  // Doris is too ill to come to her table.
Steams add_ladys_tea(Modeller& to, const Vector& foot, const Mealtime& when);  // for three. The cake grows smaller all day long.
Steams add_potters_breakfast(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_librarians_tea(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_pirates_plate(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_miners_bread(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_guests_plate(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_prisoners_bowl(Modeller& to, const Vector& foot, const Mealtime& when);
Steams add_smiths_lunch(Modeller& to, const Vector& foot, const Mealtime& when);

struct Meal {
    int floor, room;                // of these people
    int column, row;                // the first tile of the piece of furniture (pieces.h) or of the thing on one (kUponTable) which the game has drawn there
    VillageModel model;             // the same with their meal. nullptr: it is on it everywhere
    Vector hot;                     // where that steams, as seen from the corner where the model begins,
    double much = 0;                // and how much, up to 1. 0: it is cold
    int when = Mealtime::kAlways;
    double high = Props::Hot::kHigh;  // how far that rises. Under a hood it goes up the chimney with the smoke.
};
std::vector<Meal> all_meals();
// nullptr: there it is as everywhere else.
const Meal* find_meal(const Props::Home& home, int column, int row);
// After all pieces: what stands where the game has left a table empty
void lay_tables(PropBuilder& builder, Props& props, bool fine);

}  // namespace beyond
