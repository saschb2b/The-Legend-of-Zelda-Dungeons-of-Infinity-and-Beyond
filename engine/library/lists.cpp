// ds_lists. ds_list_shuffle is in random.cpp.
#include <algorithm>

#include "library/engine.h"
#include "library/library.h"
#include "library/sort.h"
#include "script/convert.h"
#include "script/json.h"

namespace beyond {

namespace {

// The list that the first argument names.
inline List* list_of(Call& call) {
    List* const list = call.scripts().engine.data.lists.find(place(call, 0));
    return list ? list : find_list(call, 0);
}
// Whether there is something at a place of a list.
inline bool has(const List* list, int place) { return list && static_cast<size_t>(place) < list->values.size(); }

// Whether a list can have this place. If it lies too far behind the end the script has made a mistake.
bool can_have(Call& call, const List* list, int place) {
    if (place >= kLongestArray) call.fail("a list of %d is too long", place);
    return list && place >= 0 && place < kLongestArray;
}

Value ds_list_create(Call& call) { return call.engine().data.lists.add(); }
Value ds_list_destroy(Call& call) {
    if (find_list(call, 0)) call.engine().data.lists.remove(call.whole(0));
    return {};
}

Value ds_list_size(Call& call) {
    const List* const list = list_of(call);
    return list ? list->values.size() : 0;
}
Value ds_list_empty(Call& call) {
    const List* const list = list_of(call);
    return !list || list->values.empty() ? 1 : 0;
}
Value ds_list_find_value(Call& call) {
    const List* const list = list_of(call);
    const int at = place(call, 1);
    return has(list, at) ? list->values[static_cast<size_t>(at)] : Value();
}
Value ds_list_find_index(Call& call) {
    const List* const list = list_of(call);
    if (!list) return -1;
    const double precision = call.engine().data.precision;
    const auto found = std::find_if(list->values.begin(), list->values.end(), [&](const Value& value) { return is_match(value, call[1], precision); });
    return found == list->values.end() ? -1 : found - list->values.begin();
}

Value ds_list_add(Call& call) {
    List* const list = list_of(call);
    if (!list) return {};
    for (int i = 1; i < call.count(); i++) list->values.push_back(call[i]);
    return {};
}
// A place behind the end makes the list longer, with 0 in between.
Value ds_list_set(Call& call) {
    List* const list = list_of(call);
    const int at = place(call, 1);
    if (!can_have(call, list, at)) return {};
    if (!has(list, at)) list->values.resize(static_cast<size_t>(at) + 1, Value(0));
    list->values[static_cast<size_t>(at)] = call[2];
    return {};
}
Value ds_list_insert(Call& call) {
    List* const list = list_of(call);
    const int at = place(call, 1);
    if (!can_have(call, list, at)) return {};
    if (static_cast<size_t>(at) > list->values.size()) list->values.resize(static_cast<size_t>(at), Value(0));
    list->values.insert(list->values.begin() + at, call[2]);
    return {};
}
Value ds_list_replace(Call& call) {
    List* const list = list_of(call);
    const int at = place(call, 1);
    if (has(list, at)) list->values[static_cast<size_t>(at)] = call[2];
    return {};
}
Value ds_list_delete(Call& call) {
    List* const list = list_of(call);
    const int at = place(call, 1);
    if (has(list, at)) list->values.erase(list->values.begin() + at);
    return {};
}
Value ds_list_clear(Call& call) {
    if (List* const list = list_of(call)) list->values.clear();
    return {};
}
Value ds_list_copy(Call& call) {
    List* const to = find_list(call, 0);
    const List* const from = find_list(call, 1);
    if (to && from) to->values = from->values;
    return {};
}

Value ds_list_sort(Call& call) {
    List* const list = list_of(call);
    if (list) sort_by_value(list->values, call.yes(1), [](const Value& value) -> const Value& { return value; });
    return {};
}

// A list as a text and back. Only ds_list_read understands it, GameMaker's own texts look different.
Value ds_list_write(Call& call) {
    const List* const list = list_of(call);
    if (!list) return {};
    const Ref<Array> array = call.memory().make_array();
    array->values = list->values;
    std::string json;
    if (!write_json(array, false, json)) return call.fail("too many arrays and structs inside of each other");
    return json;
}
Value ds_list_read(Call& call) {
    List* const list = list_of(call);
    Value value;
    std::string error;
    if (!list || !read_json(call.memory(), call.text(1), value, error) || !value.array()) return {};
    list->values = value.array()->values;
    return {};
}

const Function list_functions[] = {
    {"ds_list_create", 0, 0, ds_list_create},
    {"ds_list_destroy", 1, 1, ds_list_destroy},
    {"ds_list_size", 1, 1, ds_list_size},
    {"ds_list_empty", 1, 1, ds_list_empty},
    {"ds_list_find_value", 2, 2, ds_list_find_value},
    {"ds_list_find_index", 2, 2, ds_list_find_index},
    {"ds_list_add", 1, kAnyNumber, ds_list_add},
    {"ds_list_set", 3, 3, ds_list_set},
    {"ds_list_insert", 3, 3, ds_list_insert},
    {"ds_list_replace", 3, 3, ds_list_replace},
    {"ds_list_delete", 2, 2, ds_list_delete},
    {"ds_list_clear", 1, 1, ds_list_clear},
    {"ds_list_copy", 2, 2, ds_list_copy},
    {"ds_list_sort", 2, 2, ds_list_sort},
    {"ds_list_write", 1, 1, ds_list_write},
    {"ds_list_read", 2, 2, ds_list_read},
};

}  // namespace

void add_list_functions(Scripts& scripts) { scripts.add(list_functions); }

}  // namespace beyond
