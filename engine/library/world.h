// What the functions that ask or change the world have in common.
#pragma once

#include <vector>

#include "library/engine.h"

namespace beyond {

inline World& world(Call& call) { return call.engine().world; }

inline Value reference_to(const Instance* instance) { return instance ? Value::reference(Thing::kInstance, instance->id) : Value(kNoone); }

// The number that a script names its instances by: an object, kAll, or the number of one instance. `self` and `other` become
// their numbers. kNoone for everything that is no instance.
int target_of(Call& call, const Value& value);

// Calls `visit` with the number of each target that an argument names, which can also be an array of them. It says true to stop.
template <typename Visit>
void each_target(Call& call, int i, Visit&& visit) {
    const Array* const array = call[i].array();
    if (!array) {
        visit(target_of(call, call[i]));
        return;
    }
    for (const Value& value : array->values) {
        if (visit(target_of(call, value))) return;
    }
}

// The instances that an argument names and that are awake, from the oldest to the newest.
void collect_instances(Call& call, int i, std::vector<Instance*>& into);

// The layer that an argument names by its number or its name. nullptr if the room has none like it, which is no error: the functions
// for layers then do nothing.
Layer* find_layer(Call& call, int i);

}  // namespace beyond
