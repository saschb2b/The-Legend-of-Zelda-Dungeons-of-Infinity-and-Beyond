// Making, finding and changing instances: instance_*. What they touch is in collisions.cpp.
#include <cmath>
#include <vector>

#include "library/library.h"
#include "library/world.h"
#include "script/convert.h"

namespace beyond {

// --- For all files that work with the world --------------------------------------------------------------------------

int target_of(Call& call, const Value& value) {
    int number = kNoone;
    if (value.is_reference()) {
        const Reference reference = value.reference();
        if (reference.thing != Thing::kInstance && reference.thing != Thing::kObject) return kNoone;
        number = reference.number;
    } else if (value.is_number()) {
        double real = 0;
        to_real(value, real);
        number = cut_to_int32(real);
    } else if (const Instance* const instance = value.instance()) {
        number = instance->id;
    }
    if (number != kSelf && number != kOther) return number;
    const Struct* const meant = number == kSelf ? call.self : call.other;
    return meant->is_instance ? static_cast<const Instance*>(meant)->id : kNoone;
}

void collect_instances(Call& call, int i, std::vector<Instance*>& into) {
    World& world = beyond::world(call);
    each_target(call, i, [&](int target) {
        if (target < kFirstInstance) {
            world.lists.each(target, [&](Instance& instance) { into.push_back(&instance); });
        } else if (Instance* const instance = world.find(target); instance && instance->active) {
            into.push_back(instance);
        }
        return false;
    });
}

namespace {

// --- Making and destroying -------------------------------------------------------------------------------------------

// Argument 3 is the object, 4 may be a struct with variables. -1 after an error.
int object_to_make(Call& call) {
    const int object = call.whole(3);
    if (call.failed()) return -1;
    if (world(call).lists.is_object(object)) return object;
    call.fail("there is no object %d", object);
    return -1;
}
Struct* variables_for(Call& call) { return call.is_given(4) ? call.structure(4) : nullptr; }

Value instance_create_layer(Call& call) {
    const float x = call.single(0), y = call.single(1);
    Layer* const layer = find_layer(call, 2);
    const int object = object_to_make(call);
    Struct* const variables = variables_for(call);
    if (object < 0 || call.failed()) return {};
    if (!layer) return call.fail("there is no layer %s", to_text(call[2]).c_str());
    world(call).maker = call.self;
    return reference_to(&world(call).create(object, x, y, *layer, variables));
}

Value instance_create_depth(Call& call) {
    const float x = call.single(0), y = call.single(1), depth = call.single(2);
    const int object = object_to_make(call);
    Struct* const variables = variables_for(call);
    if (object < 0 || call.failed()) return {};
    world(call).maker = call.self;
    return reference_to(&world(call).create(object, x, y, depth, variables));
}

// Measured: somebody else who sleeps is left alone, also when named by the number.
Value instance_destroy(Call& call) {
    const bool with_event = call.yes(1, true);
    if (!call.is_given(0)) {
        if (call.instance()) world(call).destroy(*call.instance(), with_event);
        return {};
    }
    std::vector<Instance*> found;
    collect_instances(call, 0, found);
    for (Instance* const instance : found) world(call).destroy(*instance, with_event);
    return {};
}

Value instance_change(Call& call) {
    const int object = call.whole(0);
    if (!world(call).lists.is_object(object)) return call.fail("there is no object %d", object);
    if (call.instance()) world(call).change_object(*call.instance(), object, call.yes(1));
    return {};
}

// --- Finding ---------------------------------------------------------------------------------------------------------

Value instance_exists(Call& call) {
    World& world = beyond::world(call);
    bool exists = false;
    each_target(call, 0, [&](int target) {
        if (target >= kFirstInstance) {
            const Instance* const instance = world.find(target);
            exists = instance && instance->active;
        } else {
            exists = world.lists.count(target) > 0;
        }
        return exists;
    });
    return exists ? 1 : 0;
}

Value instance_number(Call& call) { return world(call).lists.count(target_of(call, call[0])); }

Value instance_find(Call& call) { return reference_to(world(call).lists.find(target_of(call, call[0]), call.whole(1))); }

Value instance_id_get(Call& call) { return reference_to(world(call).lists.find(kAll, call.whole(0))); }

Value find_by_distance(Call& call, bool nearest) {
    const double x = call.single(0), y = call.single(1);
    std::vector<Instance*> found;
    collect_instances(call, 2, found);
    const Instance* best = nullptr;
    double best_distance = 0;
    for (const Instance* const instance : found) {
        const double across = instance->x - x, down = instance->y - y;
        const double distance = across * across + down * down;
        if (best && !(nearest ? distance < best_distance : distance > best_distance)) continue;
        best = instance;
        best_distance = distance;
    }
    return reference_to(best);
}
Value instance_nearest(Call& call) { return find_by_distance(call, true); }
Value instance_furthest(Call& call) { return find_by_distance(call, false); }

// --- Sleeping and waking ---------------------------------------------------------------------------------------------

Value instance_deactivate_object(Call& call) {
    std::vector<Instance*> found;
    collect_instances(call, 0, found);
    for (Instance* const instance : found) world(call).put_to_sleep(*instance);
    return {};
}

Value instance_deactivate_all(Call& call) {
    const Instance* const except = call.yes(0) ? call.instance() : nullptr;
    world(call).lists.each(kAll, [&](Instance& instance) {
        if (&instance != except) world(call).put_to_sleep(instance);
    });
    return {};
}

Value instance_activate_object(Call& call) {
    World& world = beyond::world(call);
    each_target(call, 0, [&](int target) {
        if (target >= kFirstInstance) {
            if (Instance* const instance = world.find(target)) world.wake(*instance);
        } else {
            world.lists.each_asleep([&](Instance& instance) {
                if (target == kAll || (world.lists.is_object(target) && world.lists.is_a(instance.object, target))) world.wake(instance);
            });
        }
        return false;
    });
    return {};
}

Value instance_activate_all(Call& call) {
    World& world = beyond::world(call);
    world.lists.each_asleep([&](Instance& instance) { world.wake(instance); });
    world.lists.order_slept();
    return {};
}

// A part of the room given by arguments 0 to 3: left, top, width and height. Argument 4 says whether it is about those that
// reach into it or about all others.
struct Region {
    explicit Region(Call& call)
        : left(call.single(0)), top(call.single(1)), right(left + call.single(2)), bottom(top + call.single(3)), inside(call.yes(4)) {}
    bool means(const Box& box) const {
        return (box.right >= left && box.left <= right && box.bottom >= top && box.top <= bottom) == inside;
    }
    float left, top, right, bottom;
    bool inside;
};

Value instance_deactivate_region(Call& call) {
    World& world = beyond::world(call);
    const Region region(call);
    const Instance* const except = call.yes(5) ? call.instance() : nullptr;
    world.lists.each(kAll, [&](Instance& instance) {
        world.bodies.settle(instance);
        if (&instance != except && region.means(world.bodies.box(instance))) world.put_to_sleep(instance);
    });
    return {};
}

Value instance_activate_region(Call& call) {
    World& world = beyond::world(call);
    const Region region(call);
    world.lists.each_asleep([&](Instance& instance) {
        world.bodies.settle(instance);
        if (region.means(world.bodies.box(instance))) world.wake(instance);
    });
    return {};
}

const Function instance_functions[] = {
    {"instance_create_layer", 4, 5, instance_create_layer},
    {"instance_create_depth", 4, 5, instance_create_depth},
    {"instance_destroy", 0, 2, instance_destroy},
    {"instance_change", 2, 2, instance_change},
    {"instance_exists", 1, 1, instance_exists},
    {"instance_number", 1, 1, instance_number},
    {"instance_find", 2, 2, instance_find},
    {"instance_id_get", 1, 1, instance_id_get},
    {"instance_nearest", 3, 3, instance_nearest},
    {"instance_furthest", 3, 3, instance_furthest},
    {"instance_deactivate_object", 1, 1, instance_deactivate_object},
    {"instance_deactivate_all", 1, 1, instance_deactivate_all},
    {"instance_deactivate_region", 6, 6, instance_deactivate_region},
    {"instance_activate_object", 1, 1, instance_activate_object},
    {"instance_activate_all", 0, 0, instance_activate_all},
    {"instance_activate_region", 5, 5, instance_activate_region},
};

}  // namespace

void add_instance_functions(Scripts& scripts) { scripts.add(instance_functions); }

}  // namespace beyond
