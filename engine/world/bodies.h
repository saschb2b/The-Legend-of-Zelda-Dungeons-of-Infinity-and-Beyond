// The boxes of all instances, kept ready for questions about collisions.
//
// Whoever has a shape is in a search tree, so a question only looks at what lies near, however many walls the room has. The tree
// also decides which of several hits comes first. So it matters when and in which order instances go into it: who has moved waits
// until somebody asks about its object (docs/WORLD.md, "Which one is hit first").
// Which questions there are and how exactly things touch is in world/shapes.h.
// Two who play on a device each: a picture is drawn on one device only, and asks about what lies there. Between look(true) and look(false) no question leaves a
// trace, or one day the two would hit different things first.
//
//     bodies.settle(object);                                before every question
//     Instance* wall = bodies.first(area, object, &asker, [&](const Body& body) { return meet(body, own); });
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "script/instance.h"
#include "world/lists.h"
#include "world/party.h"
#include "world/shapes.h"
#include "world/sprites.h"
#include "world/tree.h"

namespace beyond {

// The sprite whose shape counts for an instance.
inline int shape_giver(const Instance& instance) { return instance.mask >= 0 ? instance.mask : instance.sprite; }

class Bodies {
public:
    Bodies(Instances& instances, SpriteTable& sprites, const Lists& lists)
        : instances_(instances), sprites_(sprites), lists_(lists), waiting_of_(lists.objects(), 0) {}

    // --- For the world -----------------------------------------------------------------------------------------------
    void add(Instance& instance);
    void remove(Instance& instance);
    // Removes everybody, at the end of a room.
    void clear();
    // After an instance was destroyed. It touches nothing any more, although it stays in some lists for a while.
    void take_out(Instance& instance);
    // After an instance has become one of another object.
    void change_object(Instance& instance);
    // True: from now on everything stays as it is, whatever is asked. False: the picture is ready.
    void look(bool only) {
        put_back_kept();
        only_looks_ = only;
    }

    // --- Single bodies -----------------------------------------------------------------------------------------------
    // Its box as it is now, also that of a sleeping instance.
    const Box& box(Instance& instance) {
        note_sprites();
        if (instance.changed & (kMoved | kReshaped)) {
            if (only_looks_) return shown_ = box_now(instance, shape_of(instance));
            look_at(instance);
        }
        return known(instance).box;
    }
    // The body that an instance would have at another place.
    Body body_at(Instance& instance, float x, float y);

    // --- Before a question -------------------------------------------------------------------------------------------
    // It is about an object, an instance or kAll. Those of the object who wait go into the tree, and the `with` as well.
    void settle(int target, const Instance* with = nullptr) {
        if (only_looks_) keep();
        note_sprites();
        if (!instances_.changed.empty()) look_at_all();
        const bool any = target == kAll ? !waiting_.empty() : lists_.is_object(target) && waiting_of_[static_cast<size_t>(target)] > 0;
        if (any || (with && known(*with).waits >= 0)) put_in(target, with);
    }
    // The region functions do this for everybody whom they look at.
    void settle(Instance& instance) {
        if (only_looks_) keep();
        note_sprites();
        if (instance.changed & (kMoved | kReshaped)) look_at(instance);
        if (known(instance).waits >= 0) put_in(instance);
    }
    // It goes into the tree anew before the next question about its object, although its box is the same as before.
    void wait(Instance& instance);

    // --- For a room that is filled once more after the program has ended (NovaStairs.gml) ---------------------------
    // Which of several hits comes first hangs on everything that was in the tree before, and so does what a floor is like. `told`
    // gives kNumbers for every entry of the tree and changes nothing. After `put_back` the questions are answered in the same
    // order. Whoever was in the tree and is not there any more keeps a place in it that nobody finds. False if these are no such
    // numbers: then everybody goes in anew.
    static constexpr size_t kNumbers = 8;  // level, box (4), object, how many of this object are older, whether it waits
    std::vector<int32_t> told() const;
    bool put_back(const std::vector<int32_t>& told);

    // --- Questions ---------------------------------------------------------------------------------------------------
    // They look for instances that are awake, of an object or its children, or for kAll of every object. `target` can also be
    // the number of one instance. `except` never counts. `area` holds all places where `touches` can say yes to a Body.
    template <typename Touches>
    Instance* first(const Box& area, int target, const Instance* except, Touches&& touches) const {
        Instance* found = nullptr;
        visit(area, target, except, [&](Instance& instance) {
            if (touches(body(instance))) found = &instance;
            return found != nullptr;
        });
        if (found && lists_.party) lists_.party->touched(*found);
        return found;
    }
    // Appends all of them in the order of the tree.
    template <typename Touches>
    void all(const Box& area, int target, const Instance* except, std::vector<Instance*>& into, Touches&& touches) const {
        visit(area, target, except, [&](Instance& instance) {
            if (touches(body(instance))) into.push_back(&instance);
            return false;
        });
        if (lists_.party) {
            for (const Instance* const one : into) {
                if (one->bearer >= 0) lists_.party->touched(*one);
            }
        }
    }
    // Room for such a list, so that it is not made anew for every question.
    std::vector<Instance*> hits;

private:
    friend struct WholeState;
    struct Known {
        Box box;
        const CollisionShape* shape = nullptr;  // nullptr: it touches nothing
        Instance* instance = nullptr;           // nullptr: the place is free, or only its box is left in the tree (`put_back`)
        int object = -1;                        // that of the instance
        int waits = -1;                         // its place in waiting_, -1 if it does not wait
    };

    Known& known(const Instance& instance) { return known_[static_cast<size_t>(instance.body)]; }
    const Known& known(const Instance& instance) const { return known_[static_cast<size_t>(instance.body)]; }
    Body body(const Instance& instance) const;
    const CollisionShape* shape_of(Instance& instance);
    void look_at(Instance& instance);
    void look_at_all();
    Box box_now(const Instance& instance, const CollisionShape* shape) const;
    bool will_wait(const Instance& instance) const;
    void begin_waiting(Instance& instance);
    void end_waiting(Instance& instance);
    void leave(Instance& instance);
    void put_in(int target, const Instance* with);
    void put_in(Instance& instance);
    // Everybody may have another box who has a sprite that has changed.
    void note_sprites() {
        if (!sprites_.changed.empty()) note_all_with_sprites();
    }
    void note_all_with_sprites();
    void keep();
    void put_back_kept();

    // Calls `take` with every instance that the question is about, until it says true.
    template <typename Take>
    void visit(const Box& area, int target, const Instance* except, Take&& take) const {
        if (target >= kFirstInstance) {
            Instance* const instance = instances_.find(target);
            if (instance && instance->active && instance != except) take(*instance);
            return;
        }
        if (lists_.count_all(target) == 0) return;
        tree_.visit(area, [&](int number) {
            const Known& known = known_[static_cast<size_t>(number)];
            const Box& box = known.box;
            if (box.left > area.right || box.right < area.left || box.top > area.bottom || box.bottom < area.top) return false;
            if (!known.instance) return false;  // `put_back` has kept its place
            if (target != kAll && !lists_.is_a(known.object, target)) return false;
            Instance& instance = *known.instance;
            return instance.active && &instance != except && (!lists_.party || lists_.party->can_touch(instance)) && take(instance);
        });
    }

    Instances& instances_;
    SpriteTable& sprites_;
    const Lists& lists_;
    std::vector<Known> known_;        // by InstanceFields::body
    std::vector<int> free_;
    SearchTree tree_;                 // of places in known_. Sleeping ones stay in it
    std::vector<Instance*> waiting_;  // those who are not in the tree with their present box, in any order
    std::vector<int> waiting_of_;     // by object: how many of these are of this object or its children
    std::vector<Instance*> next_;     // only inside of `put_in`

    // While a picture is drawn: how all of this was before the first question. Its memory stays for the next one.
    struct Kept {
        std::vector<Known> known;
        SearchTree tree;
        std::vector<Instance*> waiting;
        std::vector<int> waiting_of;
        std::vector<std::pair<Instance*, uint8_t>> changed;  // whom look_at() has looked at since then, and why
    };
    Kept kept_;
    bool only_looks_ = false, is_kept_ = false;
    Box shown_;                       // for the answer of box()
};

}  // namespace beyond
