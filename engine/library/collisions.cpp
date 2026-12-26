// What touches what: place_*, position_*, collision_*, distance_to_* and instance_place and instance_position.
// How exactly two things touch is in world/shapes.h, which instances come into question in world/bodies.h.
#include <algorithm>
#include <cmath>
#include <vector>

#include "library/library.h"
#include "library/world.h"

namespace beyond {

namespace {

// What a question gives: whether anything touches, the first one that does, or all of them in a ds_list with their number.
enum class Wanted { kAny, kFirst, kAll };
// Which of them is the first: circles go from the oldest to the newest, everything else asks in the order of the search tree.
// Measured (docs/WORLD.md, "Which one is hit first").
enum class Order { kTree, kAge };

// Everything that touches. It stays there until the next question.
template <Order kOrder, typename Touches>
std::vector<Instance*>& find_all(Call& call, const Box& area, int target, const Instance* except, Touches&& touches) {
    std::vector<Instance*>& found = world(call).bodies.hits;
    found.clear();
    each_target(call, target, [&](int number) {
        const auto before = static_cast<ptrdiff_t>(found.size());
        world(call).bodies.all(area, number, except, found, touches);
        if (kOrder == Order::kAge) std::sort(found.begin() + before, found.end(), [](const Instance* a, const Instance* b) { return a->joined < b->joined; });
        return false;
    });
    return found;
}

// Before a question: whoever of the asked ones has moved goes into the tree, of all of them before the first is looked for.
void settle(Call& call, int target) {
    each_target(call, target, [&](int number) {
        world(call).bodies.settle(number);
        return false;
    });
}

// Puts the answer together for all kinds of questions. `target` is the argument with the object, `list` the one with the ds_list
// and behind it whether that is to be sorted by the distance from x, y.
template <Wanted kWanted, Order kOrder = Order::kTree, typename Touches>
Value answer(Call& call, const Box& area, int target, const Instance* except, Touches&& touches, int list = 0, double x = 0, double y = 0) {
    settle(call, target);
    if constexpr (kWanted == Wanted::kAll) {
        List* const into = find_list(call, list);
        if (!into) return {};
        std::vector<Instance*>& found = find_all<kOrder>(call, area, target, except, touches);
        if (call.yes(list + 1)) {
            const auto distance = [&](const Instance* instance) {  // no std::hypot, which rounds in another way on every system
                return std::sqrt((instance->x - x) * (instance->x - x) + (instance->y - y) * (instance->y - y));
            };
            std::stable_sort(found.begin(), found.end(), [&](const Instance* a, const Instance* b) { return distance(a) < distance(b); });
        }
        for (const Instance* const instance : found) into->values.push_back(reference_to(instance));
        return static_cast<int>(found.size());
    }
    const Instance* first = nullptr;
    if constexpr (kOrder == Order::kAge) {
        const std::vector<Instance*>& found = find_all<kOrder>(call, area, target, except, touches);
        if (!found.empty()) first = found.front();
    } else {
        each_target(call, target, [&](int number) {
            first = world(call).bodies.first(area, number, except, touches);
            return first != nullptr;
        });
    }
    if constexpr (kWanted == Wanted::kAny) return first ? 1 : 0;
    return reference_to(first);
}

// Nothing was found, as every kind of answer says it. Measured: whether anything touches is a plain 1 or 0, no bool.
template <Wanted kWanted>
Value nothing() {
    return kWanted == Wanted::kFirst ? kNoone : 0;
}

// --- The caller at another place -------------------------------------------------------------------------------------

// Whoever was asked about at another place than its own goes into the tree anew, as if it had been there and had come back.
void has_asked(Bodies& bodies, Instance& self, float x, float y) {
    if (x != self.x || y != self.y) bodies.wait(self);
}

template <Wanted kWanted>
Value ask_place(Call& call) {
    const Stopwatch::Lap lap(world(call).collision_time);
    Bodies& bodies = world(call).bodies;
    Instance* const self = call.instance();
    if (!self || self->body < 0) return nothing<kWanted>();
    const float x = call.single(0), y = call.single(1);
    const Body body = bodies.body_at(*self, x, y);
    if (!body.shape) return nothing<kWanted>();
    const Value answered = answer<kWanted>(call, body.box, 2, self, [&](const Body& other) { return meet(body, other); }, 3, x, y);
    has_asked(bodies, *self, x, y);
    return answered;
}

Value place_free(Call& call) {
    const Stopwatch::Lap lap(world(call).collision_time);
    Bodies& bodies = world(call).bodies;
    Instance* const self = call.instance();
    if (!self || self->body < 0) return 1;
    const float x = call.single(0), y = call.single(1);
    const Body body = bodies.body_at(*self, x, y);
    if (!body.shape) return 1;
    bodies.settle(kAll);
    bodies.hits.clear();
    bodies.all(body.box, kAll, self, bodies.hits, [&](const Body& other) { return meet(body, other); });
    has_asked(bodies, *self, x, y);
    return std::any_of(bodies.hits.begin(), bodies.hits.end(), [](const Instance* instance) { return instance->solid; }) ? 0 : 1;
}

// --- A point ---------------------------------------------------------------------------------------------------------

template <Wanted kWanted>
Value ask_position(Call& call) {
    const Stopwatch::Lap lap(world(call).collision_time);
    const float x = call.single(0), y = call.single(1);
    return answer<kWanted>(call, {x, y, x, y}, 2, nullptr, [&](const Body& body) { return holds_point(body, x, y, true); }, 3, x, y);
}

// The arguments behind the object: whether masks count, and whether the caller is left out.
const Instance* left_out(Call& call, int i) { return call.yes(i) ? call.instance() : nullptr; }

Value collision_point(Call& call) {
    const Stopwatch::Lap lap(world(call).collision_time);
    const float x = call.single(0), y = call.single(1);
    const bool precise = call.yes(3);
    return answer<Wanted::kFirst>(call, {x, y, x, y}, 2, left_out(call, 4), [&](const Body& body) { return holds_point(body, x, y, precise); });
}

// --- Areas -----------------------------------------------------------------------------------------------------------

using Holds = bool (*)(const Body& body, float x1, float y1, float x2, float y2, bool precise);

template <Wanted kWanted, Holds kHolds, Order kOrder = Order::kTree>
Value ask_area(Call& call, float x1, float y1, float x2, float y2, int target) {
    const Stopwatch::Lap lap(world(call).collision_time);
    const Box area = {std::min(x1, x2), std::min(y1, y2), std::max(x1, x2), std::max(y1, y2)};
    const bool precise = call.yes(target + 1);
    const auto touches = [&](const Body& body) { return kHolds(body, x1, y1, x2, y2, precise); };
    return answer<kWanted, kOrder>(call, area, target, left_out(call, target + 2), touches, target + 3, (x1 + x2) / 2, (y1 + y2) / 2);
}

template <Wanted kWanted, Holds kHolds>
Value ask_corners(Call& call) {
    return ask_area<kWanted, kHolds>(call, call.single(0), call.single(1), call.single(2), call.single(3), 4);
}

template <Wanted kWanted>
Value ask_circle(Call& call) {
    const float x = call.single(0), y = call.single(1), radius = call.single(2);
    return ask_area<kWanted, holds_ellipse, Order::kAge>(call, x - radius, y - radius, x + radius, y + radius, 3);
}

// --- Distances -------------------------------------------------------------------------------------------------------

Value distance_to_point(Call& call) {
    const Stopwatch::Lap lap(world(call).collision_time);
    Instance* const self = call.instance();
    if (!self || self->body < 0) return 0;
    return distance(world(call).bodies.box(*self), call.real(0), call.real(1));
}

Value distance_to_object(Call& call) {
    const Stopwatch::Lap lap(world(call).collision_time);
    constexpr float kNobody = 1e10f;
    Instance* const self = call.instance();
    if (!self || self->body < 0) return 0;
    World& world = beyond::world(call);
    // Measured: the caller goes in with those that it asks for, and nevertheless once more the next time.
    each_target(call, 0, [&](int target) {
        world.bodies.settle(target, self);
        return false;
    });
    world.bodies.wait(*self);
    const Box box = world.bodies.box(*self);
    float nearest = kNobody;
    each_target(call, 0, [&](int target) {
        const auto look = [&](Instance& instance) { nearest = std::min(nearest, distance(box, world.bodies.box(instance))); };
        if (target < kFirstInstance) world.lists.each(target, look);
        else if (Instance* const instance = world.find(target); instance && instance->active) look(*instance);
        return false;
    });
    return nearest;
}

const Function collision_functions[] = {
    {"place_meeting", 3, 3, ask_place<Wanted::kAny>},
    {"place_free", 2, 2, place_free},
    {"instance_place", 3, 3, ask_place<Wanted::kFirst>},
    {"instance_place_list", 5, 5, ask_place<Wanted::kAll>},
    {"position_meeting", 3, 3, ask_position<Wanted::kAny>},
    {"instance_position", 3, 3, ask_position<Wanted::kFirst>},
    {"instance_position_list", 5, 5, ask_position<Wanted::kAll>},
    {"collision_point", 5, 5, collision_point},
    {"collision_rectangle", 7, 7, ask_corners<Wanted::kFirst, holds_rectangle>},
    {"collision_rectangle_list", 9, 9, ask_corners<Wanted::kAll, holds_rectangle>},
    {"collision_ellipse", 7, 7, ask_corners<Wanted::kFirst, holds_ellipse>},
    {"collision_line", 7, 7, ask_corners<Wanted::kFirst, holds_line>},
    {"collision_circle", 6, 6, ask_circle<Wanted::kFirst>},
    {"collision_circle_list", 8, 8, ask_circle<Wanted::kAll>},
    {"distance_to_point", 2, 2, distance_to_point},
    {"distance_to_object", 1, 1, distance_to_object},
};

}  // namespace

void add_collision_functions(Scripts& scripts) { scripts.add(collision_functions); }

}  // namespace beyond
