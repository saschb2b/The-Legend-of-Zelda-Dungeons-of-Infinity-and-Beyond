// Which instances there are, in the orders that GameMaker keeps (docs/WORLD.md, "Lists of instances").
//
// What happens to an instance counts at once: whether it is awake, and how many there are of its object. Its places in the lists
// only change when the present kind of event is over, that is `tidy`. Until then those who left are still there and everybody
// passes them over by looking at `active`.
//
// The lists do not own the instances, World does.
#pragma once

#include <cstdint>
#include <vector>

#include "data/game.h"
#include "script/instance.h"

namespace beyond {

class Layers;
class Party;

class Lists {
public:
    explicit Lists(const Game& game);

    // --- What happens to instances -----------------------------------------------------------------------------------
    void join(Instance& instance);  // a new one
    void put_to_sleep(Instance& instance);
    void wake(Instance& instance);
    void leave(Instance& instance);  // was destroyed
    void change_object(Instance& instance, int object);
    // instance_activate_all does this to those that it woke after they had only just gone to sleep: `with` then finds them in the
    // order of the room's list, no longer in that of their falling asleep.
    void order_slept();

    // Brings the lists in order, also those of the layers. After drawing the destroyed ones keep their place in the room's list
    // until the next time, because their pictures still go on once more. False if there was nothing to do.
    bool tidy(Layers& layers, bool after_drawing);
    // Takes out everything at once.
    void clear();

    // --- Questions ---------------------------------------------------------------------------------------------------
    // An object stands for itself and its children, kAll for every object.
    int count(int object) const { return party ? count_seen(object) : count_all(object); }
    int count_all(int object) const { return object == kAll ? awake_ : is_object(object) ? families_[static_cast<size_t>(object)].awake : 0; }
    int count_seen(int object) const;
    Party* party = nullptr;  // who asks, if there are several heroes
    bool sees(const Instance& instance) const;
    // For `object.variable`. One that has just been put to sleep still answers.
    Instance* first(int object) const;
    // The n-th one from the oldest on, nullptr if there are not so many.
    Instance* find(int object, int n) const;
    // Appends them in the order of `with`.
    void list(int object, std::vector<Instance*>& into) const;
    // Calls `visit` with each of them, from the oldest to the newest.
    template <typename Visit>
    void each(int object, Visit&& visit) const {
        each_awake(object, [&](Instance& instance) {
            if (!party || sees(instance)) visit(instance);
        });
    }
    // The same whoever asks: also with those in a room where only another hero is.
    template <typename Visit>
    void each_awake(int object, Visit&& visit) const {
        if (object == kAll) {
            for (size_t n = 0; n < room_.size(); n++) {
                if (room_[n]->active) visit(*room_[n]);
            }
        } else if (is_object(object)) {
            const std::vector<Entry>& entries = families_[static_cast<size_t>(object)].entries;
            for (size_t n = 0; n < entries.size(); n++) {
                if (entries[n].instance->active) visit(*entries[n].instance);
            }
        }
    }

    // The object itself, its parent, the parent's parent and so on.
    const std::vector<int>& kin(int object) const { return families_[static_cast<size_t>(object)].kin; }
    size_t objects() const { return families_.size(); }
    bool is_object(int object) const { return static_cast<size_t>(object) < families_.size(); }
    // Whether an object is another one or a descendant of it.
    bool is_a(int object, int other) const {
        const size_t place = static_cast<size_t>(object) * families_.size() + static_cast<size_t>(other);
        return kinship_[place / 64] >> (place % 64) & 1;
    }

    // Everything in the room from the oldest to the newest, also what left since the last `tidy`.
    const std::vector<Instance*>& room() const { return room_; }
    // Calls `visit` with everybody who sleeps, in the order in which they left the room's list. It may wake them.
    template <typename Visit>
    void each_asleep(Visit&& visit) const {
        for (const std::vector<Instance*>* list : {&asleep_, &slept_}) {
            for (size_t n = 0; n < list->size(); n++) {
                Instance& instance = *(*list)[n];
                if (!instance.active && !instance.destroyed) visit(instance);
            }
        }
    }
    // All of them, awake or asleep, but none that is destroyed.
    std::vector<Instance*> everybody() const;
    // For events: an object's own instances without those of its children. Those that woke since the last `tidy` are not in it.
    struct Entry {
        Instance* instance;
        uint32_t joined;    // the entries are sorted by it
    };
    const std::vector<Entry>& own(int object) const { return families_[static_cast<size_t>(object)].own; }

private:
    friend struct WholeState;
    // Bits of InstanceFields::places.
    enum : uint8_t {
        kInRoom = 1,   // in room_ and in the families. Without it: in asleep_
        kSlept = 2,    // in slept_
        kWoken = 4,    // in woken_, with a place at the end of its families for now
        kLeaving = 8,  // only inside of `tidy`
    };
    // The instances of an object and its children in the order in which they joined.
    struct Family {
        std::vector<Entry> entries;
        std::vector<Entry> own;
        std::vector<int> kin;   // the object itself, its parent, the parent's parent …
        int awake = 0;
        int leaving = 0;        // only inside of `tidy`
    };
    struct Change {
        Instance* instance;
        int object;             // that it had before
    };

    Family& family(int object) { return families_[static_cast<size_t>(object)]; }
    void count(const Instance& instance, int by);
    void enter_families(Instance& instance);
    void remove_leaving();
    static void remove(std::vector<Entry>& entries, const Instance& instance);
    static void remove_marked(std::vector<Entry>& entries);

    std::vector<Family> families_;    // by the number of the object
    std::vector<uint64_t> kinship_;   // one bit for each pair of objects
    std::vector<Instance*> room_;     // sorted by InstanceFields::joined
    std::vector<Instance*> asleep_;   // likewise
    int awake_ = 0;
    uint32_t joined_ = 0;             // the last number that was given

    // What happened since the last `tidy`.
    std::vector<Instance*> slept_;    // in the order in which they first went to sleep. They may be awake again
    std::vector<Instance*> woken_;    // from asleep_
    std::vector<Instance*> left_;     // destroyed
    std::vector<Instance*> late_;     // destroyed before, but still in the room's list
    std::vector<Change> changed_;

    std::vector<Instance*> leaving_;  // only inside of `tidy`
};

}  // namespace beyond
