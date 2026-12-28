#include "world/party.h"

#include <algorithm>
#include <utility>

#include "world/world.h"

namespace beyond {

// --- What is there once for each hero --------------------------------------------------------------------------------

Value& Party::value(Own& own) {
    if (own.shape != own.owner->shape_number || own.place < 0) {
        own.place = own.owner->shape->find(own.name);
        if (own.place < 0) {
            own.owner->add(own.name, Value());
            own.place = own.owner->shape->find(own.name);
        }
        own.shape = own.owner->shape_number;
    }
    return own.owner->values[static_cast<size_t>(own.place)];
}

void Party::know_names() {
    if (has_names_) return;
    Names& names = world_.memory.names;
    holding_ = names.number("ItemHolding");
    paused_ = names.number("Paused"), index_ = names.number("CurrentRoomIndex"), next_ = names.number("TransitionRoomIndex");
    x_ = names.number("CurrentRoomX"), y_ = names.number("CurrentRoomY"), width_ = names.number("CurrentRoomW"), height_ = names.number("CurrentRoomH");
    has_names_ = true;
}
void Party::own(Struct& owner, Name name) {
    know_names();
    owns_.push_back({&owner, name, {}});
    owns_.back().kept.assign(heroes_.size(), value(owns_.back()));
}
void Party::own_object(int object) { own_objects_.push_back(object); }
void Party::own_tool(int object) { tools_.push_back(object); }
void Party::take_turns(int object) { turns_.push_back(object); }

int Party::join(int place) {
    if (size() >= most) return -1;
    if (place < 0) {
        for (place = 0; has(place);) place++;
    }
    if (place >= kMost || has(place)) return -1;
    look(now_);
    Hero hero = heroes_[static_cast<size_t>(now_)];
    hero.instance = nullptr;
    hero.engaged.clear();
    if (const Camera* const camera = world_.cameras.find(world_.room.views[1].camera)) hero.camera_x = camera->x, hero.camera_y = camera->y;
    while (place >= places()) {
        heroes_.emplace_back().is_there = false;
        for (Own& own : owns_) own.kept.emplace_back();
    }
    heroes_[static_cast<size_t>(place)] = hero;
    for (Own& own : owns_) own.kept[static_cast<size_t>(place)] = value(own);
    world_.lists.party = this;
    native::now.moments = this;
    world_.version++;
    return place;
}

// The last one is alone again, and nothing here is asked any more.
void Party::leave(int hero) {
    if (hero <= 0 || !has(hero)) return;
    if (now_ == hero) turn_to(0);
    heroes_[static_cast<size_t>(hero)] = {};
    heroes_[static_cast<size_t>(hero)].is_there = false;
    for (Own& own : owns_) own.kept[static_cast<size_t>(hero)] = {};
    while (!heroes_.back().is_there) {
        heroes_.pop_back();
        for (Own& own : owns_) own.kept.pop_back();
    }
    const std::vector<Instance*> all = world_.lists.everybody();
    for (Instance* const instance : all) {
        if (instance->bearer == hero) instance->bearer = 0;
    }
    for (Grudge& one : grudges_) {
        if (one.last == hero) one.last = -1;
        if (one.hated == hero) one.hated = -1;
    }
    world_.version++;
    if (on()) return;
    world_.lists.party = nullptr;
    native::now.moments = nullptr;
    for (Instance* const instance : all) instance->bearer = -1;
    owns_.clear();
    own_objects_.clear();
    tools_.clear();
    turns_.clear();
    grudges_.clear();
    heroes_[0] = {};
}

void Party::set_hero(int hero, Instance& instance) {
    heroes_[static_cast<size_t>(hero)].instance = &instance;
    give(instance, hero);
}
void Party::give(Instance& instance, int hero) {
    instance.bearer = static_cast<int8_t>(hero);
    world_.version++;
}

// The values that a script sees at once: where he is, and whether he stands still.
void Party::look(int number) {
    Hero& hero = heroes_[static_cast<size_t>(number)];
    const auto real = [](const Value& value) { return value.holds_real() ? value.real() : 0; };
    double width = 0, height = 0;
    for (Own& own : owns_) {
        if (own.name == paused_) hero.stands_still = real(value(own)) != 0;
        else if (own.name == index_) hero.room = static_cast<int>(real(value(own)));
        else if (own.name == next_) hero.next_room = static_cast<int>(real(value(own)));
        else if (own.name == x_) hero.left = static_cast<float>(real(value(own)));
        else if (own.name == y_) hero.top = static_cast<float>(real(value(own)));
        else if (own.name == width_) width = real(value(own));
        else if (own.name == height_) height = real(value(own));
    }
    hero.right = hero.left + static_cast<float>(width), hero.bottom = hero.top + static_cast<float>(height);
    hero.holding = -1;
    if (hero.instance && !hero.instance->destroyed) {
        const int place = hero.instance->shape->find(holding_);
        const Value* const it = place < 0 ? nullptr : &hero.instance->values[static_cast<size_t>(place)];
        if (it && it->is_reference()) hero.holding = it->reference().number;
        else if (it && it->holds_real()) hero.holding = static_cast<int>(it->real());
    }
}

void Party::turn_to(int hero) {
    if (hero == now_ || !has(hero)) return;
    look(now_);
    for (Own& own : owns_) {
        Value& there = value(own);
        own.kept[static_cast<size_t>(now_)] = std::move(there);
        there = std::move(own.kept[static_cast<size_t>(hero)]);
    }
    if (Camera* const camera = world_.cameras.find(world_.room.views[1].camera)) {  // oCamera moves it at the end of each step of his
        Hero &before = heroes_[static_cast<size_t>(now_)], &after = heroes_[static_cast<size_t>(hero)];
        before.camera_x = camera->x, before.camera_y = camera->y;
        camera->x = after.camera_x, camera->y = after.camera_y;
    }
    now_ = hero;
    world_.version++;  // the scripts remember who oLink is
}

// --- Whose moment it is ----------------------------------------------------------------------------------------------

void Party::engage(int thing) {
    std::vector<int>& engaged = heroes_[static_cast<size_t>(now_)].engaged;
    if (thing < 0) engaged.clear();
    else if (!is_in(engaged, thing)) engaged.push_back(thing);
}
int Party::engaged(int thing) const {
    for (int number = 0; number >= 0; number = next(number)) {
        if (is_in(heroes_[static_cast<size_t>(number)].engaged, thing)) return number;
    }
    return -1;
}

int Party::nearest(const Instance& instance, uint32_t among) const {
    if (const int busy = engaged(instance.id); busy >= 0) return busy;
    int best = -1;
    int best_rank = -1;
    double best_distance = 0;
    const int hated = hated_by(instance);
    // What is awake where nobody is lies in the room into which somebody is just going. It waits until he is there, as it does for one alone.
    const bool is_ahead = std::none_of(heroes_.begin(), heroes_.end(), [&](const Hero& hero) { return hero.is_there && holds(hero, instance); });
    for (int number = 0; number >= 0; number = next(number)) {
        const Hero& hero = heroes_[static_cast<size_t>(number)];
        if (!hero.instance || hero.instance->destroyed || !(among >> number & 1)) continue;
        if (hero.holding == instance.id) return number;  // what somebody has in his hands is his
        if (hero.is_light) continue;
        if (number == hated && holds(hero, instance) && !hero.stands_still) return number;
        const double across = static_cast<double>(hero.instance->x) - instance.x, down = static_cast<double>(hero.instance->y) - instance.y;
        const double distance = across * across + down * down;
        const bool is_his = is_ahead ? hero.next_room >= 0 : holds(hero, instance);
        const int rank = (is_his ? 2 : 0) + (hero.stands_still ? 0 : 1);
        if (best >= 0 && (rank < best_rank || (rank == best_rank && distance >= best_distance))) continue;
        best = number, best_rank = rank, best_distance = distance;
    }
    return best < 0 ? now_ : best;
}

// Everything that has been struck in this adventure would be too much: whoever was struck last counts.
void Party::struck(const Instance& foe) {
    constexpr size_t kMany = 64;
    constexpr int kEnough = 3;
    if (!on()) return;
    auto found = std::find_if(grudges_.begin(), grudges_.end(), [&](const Grudge& one) { return one.foe == foe.id; });
    if (found == grudges_.end()) {
        if (grudges_.size() >= kMany) grudges_.erase(grudges_.begin());
        found = grudges_.insert(grudges_.end(), {foe.id});
    }
    found->strikes = found->last == now_ ? found->strikes + 1 : 1;
    found->last = now_;
    if (found->strikes >= kEnough) found->hated = now_;
}

int Party::hated_by(const Instance& instance) const {
    for (const Grudge& one : grudges_) {
        if (one.foe == instance.id) return one.hated;
    }
    return -1;
}

Party::Running Party::begin(const Instance& instance) {
    Running before = running_;
    before.hero = now_;
    int hero = now_;
    if (instance.bearer >= 0) hero = instance.bearer;
    else if (drawing_ >= 0) hero = drawn_for(instance);
    else if (turn_.active) hero = turn_.hero;
    else if (running_.instance) hero = now_;  // somebody has caused it
    else if (instance.persistent || (instance.x == 0 && instance.y == 0)) hero = 0;  // it is nowhere: a part of the game itself
    else {
        look(now_);
        hero = nearest(instance);
    }
    turn_to(hero);
    running_ = {&instance, instance.bearer, hero};
    return before;
}

int Party::drawn_for(const Instance& instance) const {
    if (instance.bearer >= 0) return instance.bearer;
    for (int number = 0; number >= 0; number = next(number)) {
        if (heroes_[static_cast<size_t>(number)].holding == instance.id) return number;
    }
    const bool is_nowhere = instance.persistent || (instance.x == 0 && instance.y == 0), is_shared = (shown_ & (shown_ - 1)) != 0;
    return is_shared && !is_nowhere ? nearest(instance, shown_) : drawing_;
}

// An outer event goes on with the hero whom it had. After the last one nobody needs him any more.
void Party::end(const Running& before) {
    running_ = before;
    if (before.instance) turn_to(before.hero);
}

// What falls out of a bush that he cuts is not his: `maker` is the bush.
int Party::heir(const Instance& made, const Struct* maker) {
    if (!on()) return -1;
    if (is_in(own_objects_, made.object)) {
        // Whatever opens a page or a box with words for him is busy with him.
        const Instance* const thing = running_.instance;
        if (thing && running_.bearer < 0 && !thing->persistent && !is_in(turns_, thing->object)) engage(thing->id);
        return now_;
    }
    if (sees_all) return -1;
    const Instance* const by = maker && maker->is_instance ? static_cast<const Instance*>(maker) : running_.instance;
    if (!by) return -1;
    if (by->bearer < 0) {  // and what such a thing makes goes on with him, too
        if (const int busy = engaged(by->id); busy >= 0) heroes_[static_cast<size_t>(busy)].engaged.push_back(made.id);
        return -1;
    }
    return is_in(tools_, made.object) ? by->bearer : -1;
}

bool Party::sees(const Instance& instance) const {
    if (instance.bearer >= 0) {
        if (instance.bearer == now_) return true;
        const bool is_body = !is_in(own_objects_, instance.object);  // no camera, page or box with words
        const bool is_hero = heroes_[static_cast<size_t>(instance.bearer)].instance == &instance;
        return drawing_ >= 0 ? is_body || is_hero : sees_all && is_body && !is_hero;
    }
    if (sees_all || (instance.x == 0 && instance.y == 0)) return true;
    if (drawing_ < 0 && is_held_by_another(instance)) return false;
    const Hero& me = heroes_[static_cast<size_t>(now_)];
    if (holds(me, instance)) return true;
    for (int number = 0; number >= 0; number = next(number)) {
        const Hero& hero = heroes_[static_cast<size_t>(number)];
        const bool is_there = hero.room == me.room || (me.next_room >= 0 && hero.room == me.next_room);
        if (number != now_ && !is_there && holds(hero, instance)) return false;
    }
    return true;
}

bool Party::others_in(int room_index) {
    look(now_);
    for (int number = 0; number >= 0; number = next(number)) {
        const Hero& hero = heroes_[static_cast<size_t>(number)];
        if (number != now_ && (hero.room == room_index || hero.next_room == room_index)) return true;
    }
    return false;
}

}  // namespace beyond
