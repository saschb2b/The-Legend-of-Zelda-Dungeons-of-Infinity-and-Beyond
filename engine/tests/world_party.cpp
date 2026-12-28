// Several heroes in one world: whose moment it is, what is there once for each of them, and whom somebody new belongs to (world/party.h). It needs neither
// the game nor the recordings.
#include <cstdio>
#include <string>
#include <vector>

#include "draw/drawing.h"
#include "script/scripts.h"
#include "world/party.h"
#include "world/world.h"

using namespace beyond;

namespace beyond {
struct Engine {};  // nobody here calls a function of the library
}  // namespace beyond

namespace {

enum Kinds { kHero, kFoe, kPage, kSword, kFruit, kClock, kKinds };

int checks = 0, mistakes = 0;

void check(bool right, const std::string& what) {
    checks++;
    if (right) return;
    mistakes++;
    printf("WRONG: %s\n", what.c_str());
}
void check_same(int is, int should_be, const std::string& what) {
    check(is == should_be, what + ": " + std::to_string(is) + " instead of " + std::to_string(should_be));
}

Game small_game() {
    Game game;
    for (int object = 0; object < kKinds; object++) {
        Game::Object& one = game.objects.emplace_back();
        one.parent = -100, one.sprite = -1, one.visible = true;
        one.persistent = object == kClock;
    }
    return game;
}

// Two rooms beside each other, 256 wide and 224 high, and a hero in the first one.
struct Place {
    Game game = small_game();
    Memory memory;
    Engine engine;
    Scripts scripts{memory, engine};
    Drawing drawing;
    World world{game, memory, scripts, drawing};
    Party& party = world.party;
    Struct& all = scripts.globals();
    std::vector<Instance*> heroes;

    Place() {
        scripts.load(game);
        scripts.set_instances(world);
        be_in(0);
        all.set("Paused", 0), all.set("TransitionRoomIndex", -1), all.set("Rupees", 7), all.set("Song", 1);
        heroes.push_back(&make(kHero, 100, 100));
    }
    Instance& make(int object, float x, float y) { return world.create(object, x, y, 0.0f); }
    // Where the hero of this moment is.
    void be_in(int room) {
        all.set("CurrentRoomIndex", room), all.set("CurrentRoomX", room * 256), all.set("CurrentRoomY", 0);
        all.set("CurrentRoomW", 256), all.set("CurrentRoomH", 224);
    }
    void put(int hero, int room, float x, float y) {
        party.turn_to(hero);
        be_in(room);
        heroes[static_cast<size_t>(hero)]->x = x, heroes[static_cast<size_t>(hero)]->y = y;
    }
    int get(const char* name) { return static_cast<int>(all.get(name).real()); }

    void begin() {
        for (const char* name : {"Paused", "TransitionRoomIndex", "Rupees", "CurrentRoomIndex", "CurrentRoomX", "CurrentRoomY", "CurrentRoomW", "CurrentRoomH"}) {
            party.own(all, memory.names.number(name));
        }
        party.own_object(kPage);
        party.own_tool(kSword);
        party.set_hero(0, *heroes[0]);
    }
    void join() {
        const int number = party.join();
        party.turn_to(number);
        heroes.push_back(&make(kHero, 120, 100));
        party.set_hero(number, *heroes.back());
        party.turn_to(0);
    }
    // Whose moment it is in an event of this one, and whatever else happens there.
    template <typename Run>
    int in_event_of(const Instance& instance, Run&& run) {
        const Party::Running before = party.begin(instance);
        const int hero = party.now();
        run();
        party.end(before);
        return hero;
    }
    int moment_of(const Instance& instance) {
        return in_event_of(instance, [] {});
    }
};

void check_own() {
    Place place;
    Party& party = place.party;
    check(!party.on() && party.size() == 1 && party.now() == 0, "alone");
    place.begin();
    place.join();
    check(party.on() && party.size() == 2 && party.now() == 0, "two of them");
    check_same(place.get("Rupees"), 7, "the first one keeps what he had");
    place.all.set("Rupees", 9);
    party.turn_to(1);
    check_same(place.get("Rupees"), 7, "the second one began with as many");
    place.all.set("Rupees", 3), place.all.set("Song", 2);
    party.turn_to(0);
    check_same(place.get("Rupees"), 9, "each has his own");
    check_same(place.get("Song"), 2, "and what is there once is everybody's");
    party.turn_to(5);
    party.turn_to(-1);
    check_same(party.now(), 0, "there are no such heroes");

    // One of them goes. Whoever stays keeps what is his.
    party.turn_to(0);
    Instance& sword = place.make(kSword, 0, 0);
    party.give(sword, 1);
    party.leave(0);
    check(!party.on() && party.now() == 0, "one is left");
    check_same(place.get("Rupees"), 3, "with his own things");
    check(sword.bearer == -1 && place.heroes[1]->bearer == -1, "and nothing belongs to anybody any more");
}

void check_moments() {
    Place place;
    Party& party = place.party;
    place.begin();
    place.join();
    Instance& foe = place.make(kFoe, 110, 40);
    place.put(0, 0, 100, 100), place.put(1, 0, 200, 100);
    check_same(place.moment_of(*place.heroes[1]), 1, "his own event is his");
    check_same(place.moment_of(foe), 0, "a foe's belongs to the nearest");
    foe.x = 190;
    check_same(place.moment_of(foe), 1, "wherever it goes");
    check_same(place.in_event_of(*place.heroes[0], [&] { check_same(place.moment_of(foe), 0, "what he does to it happens in his moment"); }), 0, "his");
    check_same(party.now(), 0, "and it is his again afterwards");
    place.in_event_of(foe, [&] {
        party.touched(*place.heroes[0]);
        check_same(party.now(), 0, "whom it touches it has to do with");
    });

    party.turn_to(1);
    place.all.set("Paused", 1);
    check_same(place.moment_of(foe), 0, "nothing goes for somebody who stands still");
    party.turn_to(1);
    place.all.set("Paused", 0);
    party.set_light(1, true);
    check_same(place.moment_of(foe), 0, "nor for a light");
    party.set_light(1, false);
    place.put(1, 1, 300, 100);
    check_same(place.moment_of(foe), 0, "nor for somebody in another room, however near he is");
    Instance& other = place.make(kFoe, 400, 100);
    check_same(place.moment_of(other), 1, "that room is his alone");
    party.turn_to(0);
    check(!party.sees(other) && party.sees(foe), "and the first one does not see what is there");
    int found = 0, all = 0;
    place.world.lists.each(kFoe, [&](Instance&) { found++; });
    place.world.lists.each_awake(kFoe, [&](Instance&) { all++; });
    check(found == 1 && all == 2, "but whoever shows both rooms can ask for everything");
    check(party.others_in(1) && !party.others_in(0) && !party.others_in(2), "somebody else is in the other one");

    // The second one walks back through the door, and the picture is on its way
    Instance& ahead = place.make(kFoe, 250, 200);
    place.put(0, 2, 520, 100), place.put(1, 1, 260, 100);
    check_same(place.moment_of(ahead), 1, "where nobody is, the nearest");
    place.put(0, 2, 520, 100), place.put(1, 1, 500, 100);
    check_same(place.moment_of(ahead), 1, "of two who are both elsewhere");
    party.turn_to(0);
    place.all.set("Paused", 1), place.all.set("TransitionRoomIndex", 0);
    place.put(1, 1, 260, 100);
    check_same(place.moment_of(ahead), 0, "but a room into which somebody is just going waits for him, however near the other one is");
    place.put(1, 0, 200, 100);
    check_same(place.moment_of(ahead), 1, "unless somebody is there already");
    check(party.sees(ahead), "whoever goes there sees what is in that room, too, with everybody who is there");
    place.put(1, 1, 300, 100);
    party.turn_to(0);
    check(party.sees(ahead) && !party.sees(other), "but not what is in the room of somebody else, past which his way leads");
    place.all.set("Paused", 0), place.all.set("TransitionRoomIndex", -1);
    place.put(0, 0, 100, 100), place.put(1, 1, 300, 100);

    Instance& clock = place.make(kClock, 0, 0);
    party.turn_to(1);
    check_same(place.moment_of(clock), 0, "a part of the game itself belongs to the first one");
    for (const int hero : {1, 0}) {
        party.draw_for(hero);
        check_same(place.moment_of(foe), hero, "while his picture is drawn everything is his");
    }
    party.draw_for(-1);
}

void check_grudges() {
    Place place;
    Party& party = place.party;
    place.begin();
    place.join();
    Instance& foe = place.make(kFoe, 110, 100);
    place.put(0, 0, 100, 100), place.put(1, 0, 200, 100);
    const auto strike = [&](int hero, int times) {
        party.turn_to(hero);
        for (int i = 0; i < times; i++) party.struck(foe);
        return place.moment_of(foe);
    };
    check_same(strike(1, 2), 0, "two blows are not enough");
    check_same(strike(0, 1), 0, "with one of somebody else's between them");
    check_same(strike(1, 2), 0, "they count anew");
    check_same(strike(1, 1), 1, "the third in a row is");
    check_same(strike(0, 2), 1, "and it stays with him");
    place.put(1, 1, 300, 100);
    check_same(place.moment_of(foe), 0, "until he is gone");
    place.put(1, 0, 200, 100);
    check_same(strike(0, 1), 0, "or somebody else has struck three times");
}

void check_things() {
    Place place;
    Party& party = place.party;
    place.begin();
    place.join();
    Instance& foe = place.make(kFoe, 190, 100);
    place.put(0, 0, 100, 100), place.put(1, 0, 200, 100);
    Instance *page = nullptr, *sword = nullptr, *fruit = nullptr;
    place.in_event_of(*place.heroes[0], [&] {
        page = &place.make(kPage, 0, 0);
        sword = &place.make(kSword, 100, 90);
        fruit = &place.make(kFruit, 100, 110);
    });
    check(page->bearer == 0 && sword->bearer == 0, "his page and his sword are his");
    check_same(fruit->bearer, -1, "and what he drops is everybody's");
    party.turn_to(1);
    check(!party.sees(*page) && !party.sees(*sword) && party.sees(*fruit), "the other one only finds that");
    party.draw_for(1);
    check(!party.sees(*page) && party.sees(*sword), "but sees the sword");
    check(place.world.first(kHero) == place.heroes[1], "and the hero of his picture is himself");
    check_same(place.world.lists.count(kHero), 2, "beside whom the other one stands");
    party.draw_for(-1);
    party.turn_to(1);
    place.in_event_of(*place.heroes[1], [&] {
        check(!party.can_touch(*sword) && party.can_touch(foe), "nor does it touch him");
        place.world.maker = &foe;
        check_same(place.make(kFruit, 190, 100).bearer, -1, "what falls out of a foe is not his who has struck it");
    });

    // Whoever talks with it has it for himself, until it lets go of him.
    Instance& shop = place.make(kFoe, 110, 90);
    Instance* made = nullptr;
    party.turn_to(1);
    party.engage(shop.id);
    party.turn_to(0);
    check(party.engaged(shop.id) == 1 && party.engaged(foe.id) == -1, "it is busy with him");
    check_same(place.in_event_of(shop, [&] { made = &place.make(kFruit, 100, 100); }), 1, "so its moments are his, although somebody else is nearer");
    check_same(place.moment_of(*made), 1, "and those of what it makes, too");
    party.turn_to(1);
    party.engage(-1);
    check(party.engaged(shop.id) == -1 && place.moment_of(shop) == 0, "until it has let go of him");
    party.turn_to(1);
    place.in_event_of(foe, [&] { place.make(kPage, 0, 0); });
    check_same(party.engaged(foe.id), 1, "whatever opens a box with words for him is busy with him by itself");

    // What somebody has in his hands.
    Instance& pot = place.make(kFruit, 200, 90);
    party.turn_to(0);
    place.heroes[0]->set("ItemHolding", pot.id);
    check_same(place.moment_of(pot), 0, "is his");
    party.turn_to(1);
    check(!party.sees(pot), "and nobody else can take it");
}

void check_four() {
    Place place;
    Party& party = place.party;
    place.begin();
    for (int i = 0; i < 3; i++) place.join();
    check_same(party.size(), 4, "four of them");
    for (int hero = 0; hero < 4; hero++) party.turn_to(hero), place.all.set("Rupees", 10 + hero);
    Instance& sword = place.make(kSword, 0, 0);
    party.give(sword, 3);
    party.turn_to(3);
    party.leave(1);
    check(party.size() == 3 && party.now() == 2 && sword.bearer == 2, "those after him move up, also in their own moment");
    check_same(place.get("Rupees"), 13, "with what is theirs");
    party.turn_to(1);
    check_same(place.get("Rupees"), 12, "each of them");
    party.turn_to(0);
    check_same(place.get("Rupees"), 10, "and those before him stay");
    int turns = 0;
    party.take_turns(kFoe);
    const Instance& foe = place.make(kFoe, 100, 100);
    if (party.has_turns(foe)) party.each_turn([&] { turns += place.moment_of(foe) == turns; });
    check_same(turns, 3, "one whose steps run once for each");
}

}  // namespace

int main() {
    check_own();
    check_moments();
    check_grudges();
    check_things();
    check_four();
    printf("%d checks, %d mistakes\n", checks, mistakes);
    return mistakes != 0;
}
