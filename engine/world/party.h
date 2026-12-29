// Several heroes in one world.
//
// The scripts know one hero: oLink, oCamera, global.Inventory, global.CurrentRoom. With several of them every event runs for one, the hero of
// this moment, and all these names mean him and what is his:
//
//   1. in an event of himself, or of a thing that he has made: him
//   2. in an event that another one has caused: the same as there
//   3. while a picture is drawn: the hero whose picture it is. In a picture for all of them everything in the room has the hero of 4 and 5, who lights it
//   4. of a thing that is busy with one of them, because it talks with him or holds him: him, until it has let him go
//   5. otherwise the nearest one in the same room who does not stand still, until a question about what somebody touches finds another one: then that one.
//      An enemy goes for whoever has struck it three times in a row instead, as long as that one is there. Where nobody is yet everything waits for the one
//      who is just going there
//
// What somebody makes belongs to him if it is one of his tools, a sword or an arrow. All else that lies in a room or runs around there is everybody's.
//
// `with`, instance_exists and the like pass over what belongs to another hero or is in his hands, and over what lies in a room where only others are.
// Alone nothing of this happens.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "script/instance.h"
#include "script/struct.h"

namespace beyond {

class World;

class Party final : public Moments {
public:
    explicit Party(World& world) : world_(world) {}

    // So many can play together. Each of them has a place that stays his, whoever else comes and goes, and that is his number everywhere. The first one is always
    // there, because it is his adventure. Of the others any can be empty.
    static constexpr int kMost = 4;
    // And so many are let in as yet. A third and a fourth only come in tests, until everything is right for them (docs/PARTY.md). Whatever asks for how many there is room asks this
    static constexpr int kOpen = 2;
    int most = kOpen;
    int fits = 0;  // of them on one screen, for tests. 0: as many as the device can draw
    bool on() const { return heroes_.size() > 1; }
    int size() const { return static_cast<int>(std::count_if(heroes_.begin(), heroes_.end(), [](const Hero& hero) { return hero.is_there; })); }
    int places() const { return static_cast<int>(heroes_.size()); }  // up to the last one who is there
    bool has(int hero) const { return hero >= 0 && hero < places() && heroes_[static_cast<size_t>(hero)].is_there; }
    int next(int hero) const {                 // who comes after this one, or -1: for (int hero = 0; hero >= 0; hero = party.next(hero))
        while (++hero < places()) {
            if (has(hero)) return hero;
        }
        return -1;
    }

    // --- For the scripts ---------------------------------------------------------------------------------------------
    void own(Struct& owner, Name name);        // This variable exists once for each hero. It begins for all of them as it is
    void own_object(int object);               // what is made of it always belongs to the hero of the moment
    void own_tool(int object);                 // what he makes of it is his, and nobody else's thing
    void take_turns(int object);               // its steps run once for each hero
    int join(int place = -1);                  // One more, at the first place that is empty or at this one. What is his begins as a copy of what the hero of this moment has
    void leave(int hero);                      // This one is there no more, and his place is empty. His things have to be gone, or somebody else's. The first one stays
    void set_hero(int hero, Instance& instance);
    void give(Instance& instance, int hero);
    void turn_to(int hero) override;
    bool others_in(int room_index);            // whether another one than the hero of this moment is in this room of the floor
    int room_for(int number) const {          // where he is, or where the door takes him
        const Hero& hero = heroes_[static_cast<size_t>(number)];
        return hero.next_room < 0 ? hero.room : hero.next_room;
    }
    void set_light(int hero, bool is_light) { heroes_[static_cast<size_t>(hero)].is_light = is_light; }  // he has fallen, or is away: nothing is his affair
    bool is_light(int hero) const { return heroes_[static_cast<size_t>(hero)].is_light; }
    void engage(int thing);                    // The hero of this moment has to do with this one, too. -1: with nothing any more
    int engaged(int thing) const;              // who has to do with it, or -1
    void struck(const Instance& foe);          // by the hero of this moment
    bool sees_all = false;                     // while a floor is thrown away

    // --- For the world -----------------------------------------------------------------------------------------------
    struct Running {
        const Instance* instance = nullptr;    // whose event it is
        int bearer = -1;
        int hero = 0;                          // of the moment when an inner event began
    };
    Running begin(const Instance& instance);
    void end(const Running& before);
    bool has_turns(const Instance& instance) const { return !turn_.active && instance.bearer < 0 && is_in(turns_, instance.object); }
    template <typename Run>
    void each_turn(Run&& run) {                // calls `run` once for each hero
        turn_.active = true;
        for (int hero = 0; hero >= 0; hero = next(hero)) {
            turn_.hero = hero;
            run();
        }
        turn_.active = false;
    }
    void draw_for(int hero, uint32_t with = 0) {  // -1: the picture is ready. `with`: a bit for each of all who share it
        if (on()) look(now_);
        drawing_ = hero;
        shown_ = hero < 0 ? 0 : with | 1u << hero;
        if (on()) turn_to(hero < 0 ? 0 : hero);
    }
    template <typename Run>
    void each_shown(Run&& run) {               // calls `run` in the moment of each hero to whom this picture belongs
        const int before = now_;
        for (int hero = 0; hero >= 0; hero = next(hero)) {
            if (shown_ ? !(shown_ >> hero & 1) : hero != before) continue;
            turn_to(hero);
            run(hero);
        }
        turn_to(before);
    }
    int drawn_for(const Instance& instance) const;        // in whose moment this one is drawn
    template <typename Run>
    void each_hero(Run&& run) {                // calls `run` in the moment of each of them
        const int before = now_;
        for (int hero = 0; hero >= 0; hero = next(hero)) {
            turn_to(hero);
            run(hero);
        }
        turn_to(before);
    }
    template <typename Visit>
    void each_kept(Visit&& visit) {            // calls `visit` with every value that belongs to a hero whose moment it is not
        for (Own& own : owns_) {
            for (Value& value : own.kept) visit(value);
        }
    }
    int heir(const Instance& made, const Struct* maker);  // whose a new instance is
    bool sees(const Instance& instance) const;            // whether the scripts of this moment find it. On his way through a door he finds the next room, too
    bool is_of_another(const Instance& instance) const { return instance.bearer >= 0 && instance.bearer != now_; }
    bool can_touch(const Instance& instance) const {
        if (running_.bearer < 0) return true;
        return instance.bearer >= 0 ? instance.bearer == running_.bearer : !is_held_by_another(instance);
    }
    void touched(const Instance& instance) {
        if (running_.instance && running_.bearer < 0 && drawing_ < 0 && instance.bearer >= 0 && instance.bearer != now_) turn_to(instance.bearer);
    }

private:
    friend struct WholeState;
    struct Own {
        Struct* owner;
        Name name;
        std::vector<Value> kept;               // of the heroes whose moment it is not
        uint32_t shape = kNoShape;             // as long as the owner has this one, the variable lies at `place`
        int place = -1;
    };
    struct Hero {
        bool is_there = true;
        Instance* instance = nullptr;
        float left = 0, top = 0, right = 0, bottom = 0;  // of the room where he is
        int room = -1, next_room = -1;         // the next one while he goes through a door
        bool stands_still = false;             // global.Paused is his
        bool is_light = false;
        int holding = -1;                      // the instance that he has in his hands
        std::vector<int> engaged;              // the instances that are busy with him
        float camera_x = 0, camera_y = 0;      // of the view that follows him
    };

    bool is_held_by_another(const Instance& instance) const {
        for (int number = 0; number >= 0; number = next(number)) {
            if (number != now_ && heroes_[static_cast<size_t>(number)].holding == instance.id) return true;
        }
        return false;
    }
    static bool is_in(const std::vector<int>& list, int object) {
        for (const int one : list) {
            if (one == object) return true;
        }
        return false;
    }
    Value& value(Own& own);
    void know_names();
    void look(int hero);                       // at the values of the hero of this moment
    static constexpr uint32_t kAll = ~0u;
    int nearest(const Instance& instance, uint32_t among = kAll) const;  // of those with their bit in it
    int hated_by(const Instance& instance) const;
    bool holds(const Hero& hero, const Instance& instance) const {
        return instance.x >= hero.left && instance.x < hero.right && instance.y >= hero.top && instance.y < hero.bottom;
    }

    World& world_;
    std::vector<Hero> heroes_ = std::vector<Hero>(1);
    std::vector<Own> owns_;
    std::vector<int> own_objects_, tools_, turns_;
    struct Grudge {
        int foe = -1, last = -1, strikes = 0, hated = -1;  // who struck it last, how often in a row, and whom it goes for
    };
    std::vector<Grudge> grudges_;
    int drawing_ = -1;
    uint32_t shown_ = 0;                       // and a bit for each whose picture it is as well, while one is drawn
    struct { bool active = false; int hero = 0; } turn_;
    Running running_;
    Name paused_{}, x_{}, y_{}, width_{}, height_{}, index_{}, next_{}, holding_{};
    bool has_names_ = false;
};

// As long as this is there it is the moment in which that instance is drawn.
class DrawnFor {
public:
    DrawnFor(Party& party, const Instance& instance) : party_(party), before_(party.now()) { if (party.on()) party.turn_to(party.drawn_for(instance)); }
    ~DrawnFor() { party_.turn_to(before_); }
    DrawnFor(const DrawnFor&) = delete;
    DrawnFor& operator=(const DrawnFor&) = delete;

private:
    Party& party_;
    const int before_;
};

}  // namespace beyond
