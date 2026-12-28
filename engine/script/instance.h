// Instances of the game's objects, as the scripts see them, and what the scripts need to ask the world.
//
// An instance is a struct (its own variables, script/struct.h) with GameMaker's fields beside them. The world makes instances
// with Memory::make_instance, keeps a Ref to each of them, puts them into lists and lets go of them.
#pragma once

#include <vector>

#include "core/single.h"
#include "script/struct.h"

namespace beyond {

// Numbers that scripts use in place of an object or an instance.
constexpr int kSelf = -1, kOther = -2, kAll = -3, kNoone = -4, kGlobal = -5;
// Numbers of instances begin here, everything below is an object.
constexpr int kFirstInstance = 100000;

// What the world has to know about changes of an instance: both concern its box, which the world keeps ready.
enum Changed : uint8_t {
    kMoved = 1,     // only x or y
    kReshaped = 2,  // the sprite, mask, picture, scale or angle
    kWaiting = 4,   // for the world alone: it has looked at the changes, but the instance is still in Instances::changed
};

// GameMaker's own variables of an instance. Scripts read and write these places directly, see script/variables.h.
// Whoever changes one of those marked with * from C++ says so with Instances::note.
struct InstanceFields {
    int id = 0;
    int object = -1;               // object_index
    float x = 0, y = 0;            // *
    float xstart = 0, ystart = 0;
    float xprevious = 0, yprevious = 0;
    single::Motion motion;         // hspeed, vspeed, speed, direction. Use its functions to change them
    float friction = 0;
    float gravity = 0;
    float gravity_direction = 270;
    int sprite = -1;               // * sprite_index
    int mask = -1;                 // * mask_index, -1: the sprite is the mask too
    float image_index = 0;         // *
    float image_speed = 1;
    float image_xscale = 1, image_yscale = 1;  // *
    float image_angle = 0;         // *
    float image_alpha = 1;
    uint32_t image_blend = 0xFFFFFF;
    float depth = 0;
    int layer = -1;
    bool visible = true, solid = false, persistent = false;
    int alarm[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

    // Only for the world, no script sees these.
    bool active = true;            // false: asleep or destroyed
    bool listed = false;           // from Instances::add to Instances::remove, which take care of it
    uint8_t changed = kMoved | kReshaped;  // what changed since the world last looked. All of it in a new instance
    bool destroyed = false;        // for good. It stays in some lists until the present kind of event is over
    uint8_t places = 0;            // which lists it is in, see world/lists.h
    uint32_t joined = 0;           // goes up in the order in which instances joined the room's list, or that of the sleeping ones
    int lies_on = -1;              // the number of the layer that has it among its elements, -1 for none
    uint32_t element = 0;          // its place there
    int body = -1;                 // its place in world/bodies.h
    int8_t bearer = -1;            // whose it is if there are several heroes, world/party.h
};

struct Instance : Struct, InstanceFields {
    Instance(Memory& the_memory, Shape& the_shape, int the_object) : Struct(the_memory, the_shape) {
        is_instance = true;
        object = the_object;
    }

    // Gives up all variables of the scripts, for an instance that has left the lists for good. Methods that are bound to it
    // would hold it, and it would hold them, until the next Memory::collect.
    using Struct::clear;
};

inline Slot slot_of(Instance* instance) { return slot_of(static_cast<Struct*>(instance)); }
inline Instance* Value::instance() const {
    Struct* found = structure();
    return found && found->is_instance ? static_cast<Instance*>(found) : nullptr;
}

// Whose moment it is, if there are several heroes: the scripts know one, and all that is his is that of the hero of this moment. The world derives from this
// class (world/party.h).
class Moments {
public:
    int now() const { return now_; }
    virtual void turn_to(int hero) = 0;
    void enter(const Struct& one) {            // a `with` block goes on with this one
        if (one.is_instance && static_cast<const Instance&>(one).bearer >= 0) turn_to(static_cast<const Instance&>(one).bearer);
    }

protected:
    ~Moments() = default;
    int now_ = 0;
};

// All instances, for finding them. The world derives from this class, keeps it up to date and answers the questions.
class Instances {
public:
    // --- By their number ---------------------------------------------------------------------------------------------
    // Finds everything that was added and not yet removed, also sleeping instances and those destroyed in this step.
    // nullptr if there is none.
    Instance* find(int id) const {
        for (size_t at = home(id);; at = (at + 1) & (table_.size() - 1)) {
            if (table_[at].id == id) return table_[at].instance;
            if (table_[at].id == 0) return nullptr;
        }
    }
    void add(Instance& instance);
    void remove(Instance& instance);

    // --- By their object ---------------------------------------------------------------------------------------------
    // The first instance of an object or its children in the order that `object.variable` uses, or nullptr. Scripts ask this
    // so often that they remember the answer for as long as `version` stays the same: raise it whenever an instance is made,
    // destroyed, put to sleep, woken or changes its object.
    virtual Instance* first(int object) = 0;
    uint32_t version = 1;

    // Appends all active instances of an object and its children, or all there are for kAll, in the order of `with`.
    virtual void list(int object, std::vector<Instance*>& into) = 0;

    // --- Changes that matter to the world ----------------------------------------------------------------------------
    // All instances with a `changed` that is not 0, each of them once, new ones too. The world empties the list and sets
    // `changed` back to 0. An instance that was removed is never in it, although a script may keep it and go on changing it.
    std::vector<Instance*> changed;
    void note(Instance& instance, uint8_t what) {
        if (instance.changed == 0 && instance.listed) changed.push_back(&instance);
        instance.changed |= what;
    }

protected:
    Instances() : table_(256) {}
    ~Instances() = default;

private:
    struct Entry {
        int id = 0;  // 0: free
        Instance* instance = nullptr;
    };
    size_t home(int id) const { return static_cast<uint32_t>(id) & (table_.size() - 1); }
    void put(Instance& instance);

    std::vector<Entry> table_;  // the size is a power of two
    size_t used_ = 0;
};

}  // namespace beyond
