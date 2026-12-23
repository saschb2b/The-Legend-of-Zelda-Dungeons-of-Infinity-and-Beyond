// The game's objects and rooms, events that scripts run by themselves, and the end of the game: object_*, room_*, event_*, game_*.
#include <algorithm>

#include "library/library.h"
#include "library/world.h"

namespace beyond {

namespace {

// --- Objects ---------------------------------------------------------------------------------------------------------

// What argument 0 names, nullptr if there is no such object.
const Game::Object* object(Call& call) {
    const int number = call.whole(0);
    return world(call).lists.is_object(number) ? &call.engine().game.objects[static_cast<size_t>(number)] : nullptr;
}

Value object_exists(Call& call) { return object(call) != nullptr; }
Value object_get_name(Call& call) { return object(call) ? Value(object(call)->name) : Value("<undefined>"); }
// Measured: these are plain numbers, but the parent is a reference, also when there is none.
Value object_get_sprite(Call& call) { return object(call) ? object(call)->sprite : -1; }
Value object_get_mask(Call& call) { return object(call) ? object(call)->mask : -1; }
Value object_get_parent(Call& call) { return Value::reference(Thing::kObject, object(call) ? object(call)->parent : -1); }
template <bool Game::Object::*kField>
Value object_get(Call& call) {
    return object(call) && object(call)->*kField ? 1 : 0;
}
Value object_is_ancestor(Call& call) {
    const int child = call.whole(0), ancestor = call.whole(1);
    const Lists& lists = world(call).lists;
    return child != ancestor && lists.is_object(child) && lists.is_object(ancestor) && lists.is_a(child, ancestor) ? 1 : 0;
}

// --- Rooms -----------------------------------------------------------------------------------------------------------

bool is_room(Call& call, int number) { return static_cast<size_t>(number) < call.engine().game.rooms.size(); }

Value go_to_room(Call& call, int number) {
    if (!is_room(call, number)) return call.fail("there is no room %d", number);
    world(call).go_to_room(number);
    return {};
}

// The room that lies `by` places further in the game's order.
int room_beside(Call& call, int by) {
    const std::vector<int32_t>& order = call.engine().game.general.room_order;
    const auto here = std::find(order.begin(), order.end(), world(call).room.number);
    if (here == order.end() || (by < 0 ? here - order.begin() : order.end() - here - 1) < std::abs(by)) return -1;
    return here[by];
}

Value room_goto(Call& call) { return go_to_room(call, call.whole(0)); }
Value room_goto_next(Call& call) { return go_to_room(call, room_beside(call, 1)); }
Value room_exists(Call& call) { return is_room(call, call.whole(0)) ? 1 : 0; }
Value room_get_name(Call& call) {
    const int number = call.whole(0);
    return is_room(call, number) ? Value(call.engine().game.rooms[static_cast<size_t>(number)].name) : Value("<undefined>");
}

Value read_room(Call& call) { return Value::reference(Thing::kRoom, world(call).room.number); }
void write_room(Call& call) { go_to_room(call, call.whole(0)); }

template <int Room::*kSide>
Value read_room_side(Call& call) {
    return world(call).room.*kSide;
}
template <int Room::*kSide>
void write_room_side(Call& call) {
    world(call).room.*kSide = call.whole(0);
}

// --- Events ----------------------------------------------------------------------------------------------------------

Value event_inherited(Call& call) {
    if (call.instance()) world(call).perform_inherited(*call.instance());
    return {};
}
Value event_perform(Call& call) {
    const int kind = call.whole(0), number = call.whole(1);
    Instance* const instance = call.instance();
    if (!instance || (kind == kDrawEvent && number == kDraw && call.engine().picture.take_inner(*instance))) return {};
    world(call).perform(*instance, kind, number);
    return {};
}
Value event_perform_object(Call& call) {
    const int object = call.whole(0), kind = call.whole(1), number = call.whole(2);
    if (call.instance()) world(call).perform_as(*call.instance(), object, kind, number);
    return {};
}

Value read_event_type(Call& call) { return world(call).event.kind; }
Value read_event_number(Call& call) { return world(call).event.number; }
Value read_event_object(Call& call) { return Value::reference(Thing::kObject, world(call).event.object); }

// --- The game --------------------------------------------------------------------------------------------------------

Value game_end(Call& call) {
    world(call).end(call.whole(0, 0));
    return {};
}

double steps_per_second(Call& call) { return world(call).steps_per_second; }

Value game_get_speed(Call& call) {
    constexpr int kStepsPerSecond = 0;  // gamespeed_fps, the other one is the length of a step
    return call.whole(0) == kStepsPerSecond ? steps_per_second(call) : 1e6 / steps_per_second(call);
}

Value read_speed(Call& call) { return steps_per_second(call); }

// --- Time sources ----------------------------------------------------------------------------------------------------

// The parent does not matter here: nobody pauses it.
Value time_source_create(Call& call) {
    TimeSource source;
    source.period = call.real(1);
    source.units = call.whole(2) == TimeSource::kSeconds ? TimeSource::kSeconds : TimeSource::kFrames;
    source.function = call[3];
    source.arguments = call[4];
    source.repetitions = call.whole(5, 1);
    if (call.failed()) return {};
    TimeSource& made = world(call).time_sources.make();
    source.id = made.id;
    made = source;
    return made.id;
}

Value time_source_start(Call& call) {
    TimeSource* const source = world(call).time_sources.find(call.whole(0));
    if (!source) return call.fail("there is no time source %d", call.whole(0));
    world(call).time_sources.start(*source);
    return {};
}

const Function object_functions[] = {
    {"object_exists", 1, 1, object_exists},
    {"object_get_name", 1, 1, object_get_name},
    {"object_get_sprite", 1, 1, object_get_sprite},
    {"object_get_mask", 1, 1, object_get_mask},
    {"object_get_parent", 1, 1, object_get_parent},
    {"object_get_visible", 1, 1, object_get<&Game::Object::visible>},
    {"object_get_solid", 1, 1, object_get<&Game::Object::solid>},
    {"object_get_persistent", 1, 1, object_get<&Game::Object::persistent>},
    {"object_is_ancestor", 2, 2, object_is_ancestor},
    {"room_goto", 1, 1, room_goto},
    {"room_goto_next", 0, 0, room_goto_next},
    {"room_exists", 1, 1, room_exists},
    {"room_get_name", 1, 1, room_get_name},
    {"event_inherited", 0, 0, event_inherited},
    {"event_perform", 2, 2, event_perform},
    {"event_perform_object", 3, 3, event_perform_object},
    {"game_end", 0, 1, game_end},
    {"game_get_speed", 1, 1, game_get_speed},
    {"time_source_create", 4, 7, time_source_create},
    {"time_source_start", 1, 1, time_source_start},
};

const Variable object_variables[] = {
    {"room", read_room, write_room},
    {"room_width", read_room_side<&Room::width>, write_room_side<&Room::width>},
    {"room_height", read_room_side<&Room::height>, write_room_side<&Room::height>},
    {"room_speed", read_speed, nullptr},
    {"fps", read_speed, nullptr},
    {"event_type", read_event_type, nullptr},
    {"event_number", read_event_number, nullptr},
    {"event_object", read_event_object, nullptr},
};

}  // namespace

void add_object_functions(Scripts& scripts) {
    scripts.add(object_functions);
    scripts.add(object_variables);
}

}  // namespace beyond
