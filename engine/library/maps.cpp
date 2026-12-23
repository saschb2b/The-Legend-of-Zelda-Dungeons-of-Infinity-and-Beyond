// ds_maps, ds_queues and ds_prioritys, and what belongs to all data structures.
#include <cmath>

#include "library/engine.h"
#include "library/library.h"
#include "script/convert.h"

namespace beyond {

namespace {

// --- Maps ------------------------------------------------------------------------------------------------------------

Value ds_map_create(Call& call) { return call.engine().data.maps.add(); }
Value ds_map_destroy(Call& call) {
    if (find_map(call, 0)) call.engine().data.maps.remove(call.whole(0));
    return {};
}
Value ds_map_clear(Call& call) {
    if (Map* const map = find_map(call, 0)) map->entries.clear();
    return {};
}
Value ds_map_size(Call& call) {
    const Map* const map = find_map(call, 0);
    return map ? map->entries.size() : 0;
}
Value ds_map_exists(Call& call) {
    Map* const map = find_map(call, 0);
    return map && map->find(call[1]) ? 1 : 0;
}
Value ds_map_find_value(Call& call) {
    Map* const map = find_map(call, 0);
    const Value* const value = map ? map->find(call[1]) : nullptr;
    return value ? *value : Value();
}
// The order of the keys in GameMaker is not known, only that the first of "a" and "b" is "b". Here the newest comes first.
Value ds_map_find_first(Call& call) {
    const Map* const map = find_map(call, 0);
    return map && !map->entries.empty() ? map->entries.back().first : Value();
}
Value ds_map_set(Call& call) {
    if (Map* const map = find_map(call, 0)) map->set(call[1], call[2]);
    return {};
}
// Changes nothing if the key is there. The answer says whether it was added.
Value ds_map_add(Call& call) {
    Map* const map = find_map(call, 0);
    if (!map || map->find(call[1])) return 0;
    map->set(call[1], call[2]);
    return 1;
}

// --- Queues ----------------------------------------------------------------------------------------------------------

Value ds_queue_create(Call& call) { return call.engine().data.queues.add(); }
Value ds_queue_destroy(Call& call) {
    if (find_queue(call, 0)) call.engine().data.queues.remove(call.whole(0));
    return {};
}
Value ds_queue_size(Call& call) {
    const Queue* const queue = find_queue(call, 0);
    return queue ? queue->values.size() : 0;
}
Value ds_queue_empty(Call& call) {
    const Queue* const queue = find_queue(call, 0);
    return !queue || queue->values.empty() ? 1 : 0;
}
Value ds_queue_enqueue(Call& call) {
    Queue* const queue = find_queue(call, 0);
    for (int i = 1; queue && i < call.count(); i++) queue->values.push_back(call[i]);
    return {};
}
Value ds_queue_head(Call& call) {
    const Queue* const queue = find_queue(call, 0);
    return queue && !queue->values.empty() ? queue->values.front() : Value();
}
Value ds_queue_dequeue(Call& call) {
    Queue* const queue = find_queue(call, 0);
    if (!queue || queue->values.empty()) return {};
    Value first = std::move(queue->values.front());
    queue->values.pop_front();
    return first;
}

// --- Queues with priorities ------------------------------------------------------------------------------------------

Value ds_priority_create(Call& call) { return call.engine().data.priorities.add(); }
Value ds_priority_destroy(Call& call) {
    if (find_priority(call, 0)) call.engine().data.priorities.remove(call.whole(0));
    return {};
}
Value ds_priority_add(Call& call) {
    if (Priority* const queue = find_priority(call, 0)) queue->entries.push_back({call[1], call[2]});
    return {};
}

// The value with the lowest or highest priority, the first of equal ones.
template <Order kWanted, bool kTakes>
Value find_extreme(Call& call) {
    Priority* const queue = find_priority(call, 0);
    if (!queue || queue->entries.empty()) return {};
    std::vector<Priority::Entry>& entries = queue->entries;
    size_t best = 0;
    for (size_t n = 1; n < entries.size(); n++) {
        if (compare(entries[n].priority, entries[best].priority, 0) == kWanted) best = n;
    }
    Value value = entries[best].value;
    if (kTakes) {
        // Measured: the last one takes the place of the one that goes, which decides who is first among equals later.
        std::swap(entries[best], entries.back());
        entries.pop_back();
    }
    return value;
}

// --- All of them -----------------------------------------------------------------------------------------------------

Value ds_exists(Call& call) {
    const Data& data = call.engine().data;
    const int number = call.whole(0);
    switch (call.whole(1)) {  // the constants ds_type_map, ds_type_list …
        case 1: return data.maps.find(number) != nullptr;
        case 2: return data.lists.find(number) != nullptr;
        case 4: return data.queues.find(number) != nullptr;
        case 5: return data.grids.find(number) != nullptr;
        case 6: return data.priorities.find(number) != nullptr;
        default: return false;
    }
}
Value ds_set_precision(Call& call) {
    call.engine().data.precision = std::fabs(call.real(0));
    return {};
}

const Function map_functions[] = {
    {"ds_map_create", 0, 0, ds_map_create},
    {"ds_map_destroy", 1, 1, ds_map_destroy},
    {"ds_map_clear", 1, 1, ds_map_clear},
    {"ds_map_size", 1, 1, ds_map_size},
    {"ds_map_exists", 2, 2, ds_map_exists},
    {"ds_map_find_value", 2, 2, ds_map_find_value},
    {"ds_map_find_first", 1, 1, ds_map_find_first},
    {"ds_map_set", 3, 3, ds_map_set},
    {"ds_map_add", 3, 3, ds_map_add},

    {"ds_queue_create", 0, 0, ds_queue_create},
    {"ds_queue_destroy", 1, 1, ds_queue_destroy},
    {"ds_queue_size", 1, 1, ds_queue_size},
    {"ds_queue_empty", 1, 1, ds_queue_empty},
    {"ds_queue_enqueue", 2, kAnyNumber, ds_queue_enqueue},
    {"ds_queue_head", 1, 1, ds_queue_head},
    {"ds_queue_dequeue", 1, 1, ds_queue_dequeue},

    {"ds_priority_create", 0, 0, ds_priority_create},
    {"ds_priority_destroy", 1, 1, ds_priority_destroy},
    {"ds_priority_add", 3, 3, ds_priority_add},
    {"ds_priority_find_min", 1, 1, find_extreme<Order::kLess, false>},
    {"ds_priority_delete_min", 1, 1, find_extreme<Order::kLess, true>},
    {"ds_priority_delete_max", 1, 1, find_extreme<Order::kGreater, true>},

    {"ds_exists", 2, 2, ds_exists},
    {"ds_set_precision", 1, 1, ds_set_precision},
};

}  // namespace

void add_map_functions(Scripts& scripts) { scripts.add(map_functions); }

}  // namespace beyond
