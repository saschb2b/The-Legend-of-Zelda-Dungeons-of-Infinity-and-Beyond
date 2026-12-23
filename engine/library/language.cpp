// Functions around the language itself: kinds of values, arrays, structs, methods, and variables by their name.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/format.h"
#include "library/library.h"
#include "script/convert.h"
#include "script/json.h"
#include "script/scripts.h"

namespace beyond {

namespace {

// --- Kinds of values -------------------------------------------------------------------------------------------------

Value typeof_value(Call& call) { return kind_name(call[0]); }

template <Kind kKind>
Value is_kind(Call& call) { return call[0].kind() == kKind; }

Value is_real(Call& call) { return call[0].kind() == Kind::kReal || call[0].kind() == Kind::kInt32; }
Value is_numeric(Call& call) { return call[0].is_number() || call[0].is_reference(); }
Value is_nan(Call& call) { return call[0].holds_real() && std::isnan(call[0].real()); }
Value is_infinity(Call& call) { return call[0].holds_real() && std::isinf(call[0].real()); }
// Measured: a method counts as a struct, an instance does not.
Value is_struct(Call& call) { return call[0].method() || (call[0].structure() && !call[0].instance()); }
Value is_callable(Call& call) { return call.scripts().function_of(call[0]) >= 0; }

Value instanceof(Call& call) {
    if (call[0].method()) return "function";
    if (call[0].instance()) return "instance";
    const Struct* structure = call[0].structure();
    if (!structure) return {};
    return structure->origin() ? structure->origin()->name : "struct";
}

Value is_instanceof(Call& call) {
    const Struct* structure = call[0].structure();
    const int constructor = call.scripts().function_of(call[1]);
    for (const Origin* origin = structure ? structure->origin() : nullptr; origin; origin = origin->parent) {
        if (origin->function == constructor) return true;
    }
    return false;
}

Value real(Call& call) {
    const Text* text = call[0].text();
    if (!text) return call.real(0);
    bool found;
    const double number = whole_text_number(*text, found);
    if (!found) return call.fail("\"%s\" is no number", text->data());
    return number;
}

Value int64(Call& call) {
    const Text* text = call[0].text();
    if (!text) return Value::int64(call.int64(0));
    bool found;
    const int64_t number = leading_whole_number(*text, found);
    if (!found) return call.fail("\"%s\" is no number", text->data());
    return Value::int64(number);
}

Value bool_of(Call& call) { return call.yes(0); }

Value ptr(Call& call) {
    if (call[0].kind() == Kind::kPointer) return call[0];
    return Value::pointer(call.int64(0));
}

// What string() makes of a value. A struct can have a function of its own for it.
std::string text_of(Call& call, const Value& value) {
    Struct* structure = value.structure();
    Value function;
    static constexpr std::string_view kFunction = "toString";
    if (structure && !structure->is_instance && call.scripts().read(*structure, call.memory().names.number(kFunction), function) &&
        call.scripts().function_of(function) >= 0) {
        return to_text(call.scripts().call(function, structure, call.self, {}));
    }
    return to_text(value);
}

// With more than one argument the first is a pattern in which {0}, {1} … stand for the others.
Value string(Call& call) {
    if (call.count() == 1) return call[0].text() ? call[0] : Value(text_of(call, call[0]));
    const std::string_view pattern = call.text(0);
    std::string text;
    for (size_t at = 0; at < pattern.size();) {
        size_t end = at + 1;
        int number = 0;
        while (end < pattern.size() && end < at + 4 && pattern[end] >= '0' && pattern[end] <= '9') number = number * 10 + pattern[end++] - '0';
        if (pattern[at] == '{' && end > at + 1 && end < pattern.size() && pattern[end] == '}' && number + 1 < call.count()) {
            text += text_of(call, call[number + 1]);
            at = end + 1;
        } else {
            text += pattern[at++];
        }
    }
    return text;
}

Value json_parse(Call& call) {
    Value value;
    std::string error;
    if (!read_json(call.memory(), call.text(0), value, error)) return call.fail("%s", error.c_str());
    return value;
}
Value json_stringify(Call& call) {
    std::string json;
    if (!write_json(call[0], call.yes(1, false), json)) return call.fail("too many arrays and structs inside of each other");
    return json;
}

Value math_get_epsilon(Call& call) { return call.scripts().epsilon; }
Value math_set_epsilon(Call& call) {
    call.scripts().epsilon = call.real(0);
    return {};
}

Value gc_collect(Call& call) {
    call.memory().collect();
    return {};
}

// --- Variables by their name -----------------------------------------------------------------------------------------

// The struct or instance that an argument means, or nullptr.
Struct* find_owner(Call& call, int i) { return call.scripts().find_owner(call[i], call.self, call.other); }
// The same, but it is an error if there is none.
Struct* owner(Call& call, int i) {
    Struct* found = find_owner(call, i);
    if (!found) call.fail("argument %d, %s, is no struct or instance", i, to_text(call[i]).c_str());
    return found;
}
// Numbers and other values stand for the name that string() makes of them.
Name name(Call& call, int i) {
    const Text* text = call[i].text();
    return text ? call.memory().names.number(*text) : call.memory().names.number(to_text(call[i]));
}

Value get_variable(Call& call, Struct* from, Name name) {
    Value value;
    if (from) call.scripts().read(*from, name, value);
    return value;
}
Value set_variable(Call& call, Struct* to, Name name) {
    if (to && !call.scripts().write(*to, name, call[2])) return call.fail("%s cannot be changed", to_text(call[1]).c_str());
    return {};
}

Value variable_struct_get(Call& call) { return get_variable(call, owner(call, 0), name(call, 1)); }
Value variable_struct_set(Call& call) { return set_variable(call, owner(call, 0), name(call, 1)); }
Value struct_get_from_hash(Call& call) { return get_variable(call, owner(call, 0), Name{static_cast<uint32_t>(call.whole(1))}); }
Value variable_struct_exists(Call& call) {
    Struct* structure = find_owner(call, 0);
    return structure && structure->find(name(call, 1));
}

// Measured: a number that belongs to nobody is no error here. The number of an instance that sleeps or was destroyed in this
// step still leads to its variables, but they do not exist.
Value variable_instance_get(Call& call) { return get_variable(call, find_owner(call, 0), name(call, 1)); }
Value variable_instance_set(Call& call) { return set_variable(call, find_owner(call, 0), name(call, 1)); }
Value variable_instance_exists(Call& call) {
    Struct* owner = find_owner(call, 0);
    if (!owner) return false;
    if (!owner->is_instance) return owner->find(name(call, 1)) != nullptr;
    if (!call[0].structure() && !static_cast<Instance*>(owner)->active) return false;
    return owner->find(name(call, 1)) || call.scripts().own_variables.find(name(call, 1));
}

Value variable_global_exists(Call& call) { return call.scripts().globals().find(name(call, 0)) != nullptr; }
Value variable_global_set(Call& call) {
    call.scripts().write(call.scripts().globals(), name(call, 0), call[1]);
    return {};
}

Value variable_get_names(Call& call) {
    const Struct* structure = owner(call, 0);
    if (!structure) return {};
    Ref<Array> names = call.memory().make_array();
    names->values.reserve(structure->size());
    for (size_t place = 0; place < structure->size(); place++) {
        if (structure->values[place].kind() != Kind::kUnset) names->values.push_back(call.memory().names.shared_text(structure->shape->name(place)));
    }
    return names;
}
Value variable_struct_names_count(Call& call) {
    const Struct* structure = owner(call, 0);
    if (!structure) return {};
    const auto is_set = [](const Value& value) { return value.kind() != Kind::kUnset; };
    return std::count_if(structure->values.begin(), structure->values.end(), is_set);
}
Value variable_struct_remove(Call& call) {
    if (Struct* structure = owner(call, 0)) structure->remove(name(call, 1));
    return {};
}

// Puts a copy in the place of a value, with copies of all that is in it. False if there is no end. Data that is still packed stays
// so, in the original too: the game copies the plan of each room that it picks, and would keep all of them unpacked after a while.
bool copy_deeply(Memory& memory, Value& value, int depth) {
    if (depth > 128) return false;
    if (memory.copy_packed(value)) return true;
    std::vector<Value>* inner = nullptr;
    if (const Array* array = value.array()) {
        const Ref<Array> copy = memory.make_array();
        copy->values = array->values;
        inner = &copy->values;
        value = copy;
    } else if (value.structure() && !value.instance()) {
        const Ref<Struct> copy = memory.make_copy(*value.structure());
        inner = &copy->values;
        value = copy;
    }
    if (!inner) return true;
    for (Value& each : *inner) {
        if (each.slot().is_counted() && !copy_deeply(memory, each, depth + 1)) return false;
    }
    return true;
}
// The game's own function of this name does the same. At the start it copies the plans of all dungeons in eight directions,
// two million values, which would take a handheld seconds.
Value StructCopy(Call& call) {
    Value copy = call[0];
    if (!copy_deeply(call.memory(), copy, 0)) return call.fail("a struct that holds itself cannot be copied");
    return copy;
}

// --- Functions -------------------------------------------------------------------------------------------------------

Value method(Call& call) {
    const int function = call.scripts().function_of(call[1]);
    if (function < 0) return call.fail("%s is no function", kind_name(call[1]));
    Value self;
    if (!call[0].is_undefined()) self = call.scripts().find_owner(call[0], call.self, call.other);
    return call.memory().make_method(self, function);
}

// Calls a function with the arguments that lie in an array, or in a part of it.
Value run_with_array(Call& call, const Value& function) {
    if (call.count() == 1) return call.run(function, {});
    const Array* array = call.array(1);
    if (!array) return {};
    const Stretch part = call.stretch(2, array->values.size());
    std::vector<Value> arguments;
    for (int n = 0; n < part.count; n++) arguments.push_back(array->values[part.place(n)]);
    return call.run(function, arguments.data(), part.count);
}
// The function of a method without its owner. The script_ functions run it for whoever calls them, only method_call for the owner.
Value without_owner(Call& call) { return call[0].method() ? Value(call.scripts().function_of(call[0])) : call[0]; }

Value method_call(Call& call) { return run_with_array(call, call[0]); }
Value script_execute_ext(Call& call) { return run_with_array(call, without_owner(call)); }
Value script_execute(Call& call) {
    std::vector<Value> arguments;
    for (int i = 1; i < call.count(); i++) arguments.push_back(call[i]);
    return call.run(without_owner(call), arguments.data(), call.count() - 1);
}

Value script_exists(Call& call) { return call.scripts().function_of(call[0]) >= kFirstScript ? 1 : 0; }
Value script_get_name(Call& call) {
    const std::string_view found = call.scripts().function_name(call.scripts().function_of(call[0]));
    return found.empty() ? "<undefined>" : found;
}

// --- Arrays ----------------------------------------------------------------------------------------------------------

// The place in an array that an index means, which can lie behind its end. A negative one counts from the end.
size_t place_in(Call& call, int i, const Array& array) {
    int index = call.whole(i);
    if (index < 0) index += static_cast<int>(array.values.size());
    if (index < 0 || index >= kLongestArray) call.fail("argument %d, %d, is no place in an array of %zu", i, call.whole(i), array.values.size());
    return call.failed() ? 0 : static_cast<size_t>(index);
}

// How long an array shall become. Below 0 counts as 0.
size_t wanted_length(Call& call, int i) {
    const int length = std::max(call.whole(i), 0);
    if (length > kLongestArray) call.fail("an array of %d is too long", length);
    return call.failed() ? 0 : static_cast<size_t>(length);
}

Value array_length(Call& call) {
    const Array* array = call[0].array();
    return array ? array->values.size() : 0;
}

Value array_create(Call& call) {
    Ref<Array> array = call.memory().make_array();
    array->values.assign(wanted_length(call, 0), call.count() > 1 ? call[1] : Value(0));
    return array;
}

Value array_get(Call& call) {
    const Array* array = call.array(0);
    const int index = call.whole(1);
    if (!array || index < 0 || static_cast<size_t>(index) >= array->values.size()) return call.fail("there is no element %d", index);
    return array->values[static_cast<size_t>(index)];
}

Value array_set(Call& call) {
    Array* array = call.array(0);
    if (!array) return {};
    const size_t place = place_in(call, 1, *array);
    if (!call.failed()) array->grow_to(place) = call[2];
    return {};
}

Value array_push(Call& call) {
    Array* array = call.array(0);
    if (!array) return {};
    for (int i = 1; i < call.count(); i++) array->values.push_back(call[i]);
    return {};
}

Value array_pop(Call& call) {
    Array* array = call.array(0);
    if (!array || array->values.empty()) return {};
    Value last = std::move(array->values.back());
    array->values.pop_back();
    return last;
}

Value array_shift(Call& call) {
    Array* array = call.array(0);
    if (!array || array->values.empty()) return {};
    Value first = std::move(array->values.front());
    array->values.erase(array->values.begin());
    return first;
}

Value array_first(Call& call) {
    const Array* array = call.array(0);
    return array && !array->values.empty() ? array->values.front() : Value();
}
Value array_last(Call& call) {
    const Array* array = call.array(0);
    return array && !array->values.empty() ? array->values.back() : Value();
}

Value array_insert(Call& call) {
    Array* array = call.array(0);
    if (!array) return {};
    const size_t place = place_in(call, 1, *array);
    if (call.failed()) return {};
    if (place > array->values.size()) array->values.resize(place, Value(0));
    std::vector<Value> added;
    for (int i = 2; i < call.count(); i++) added.push_back(call[i]);
    array->values.insert(array->values.begin() + static_cast<ptrdiff_t>(place), added.begin(), added.end());
    return {};
}

Value array_delete(Call& call) {
    Array* array = call.array(0);
    if (!array) return {};
    const Stretch part = call.stretch(1, array->values.size());
    const auto first = array->values.begin() + static_cast<ptrdiff_t>(part.lowest());
    // What goes may be the last to hold this very array, so it goes at the end.
    const std::vector<Value> old(first, first + part.count);
    array->values.erase(first, first + part.count);
    return {};
}

Value array_resize(Call& call) {
    Array* array = call.array(0);
    const size_t length = wanted_length(call, 1);
    if (!call.failed()) array->values.resize(length, Value(0));
    return {};
}

Value array_copy(Call& call) {
    Array* to = call.array(0);
    const Array* from = call.array(2);
    if (!to || !from) return {};
    const Stretch part = call.stretch(3, from->values.size());
    const size_t place = place_in(call, 1, *to);
    if (call.failed() || part.count == 0) return {};
    std::vector<Value> copied;
    for (int n = 0; n < part.count; n++) copied.push_back(from->values[part.place(n)]);
    to->grow_to(place + copied.size() - 1);
    std::move(copied.begin(), copied.end(), to->values.begin() + static_cast<ptrdiff_t>(place));
    return {};
}

Value array_concat(Call& call) {
    Ref<Array> all = call.memory().make_array();
    for (int i = 0; i < call.count(); i++) {
        if (const Array* array = call.array(i)) all->values.insert(all->values.end(), array->values.begin(), array->values.end());
    }
    return all;
}

Value array_reverse(Call& call) {
    const Array* array = call.array(0);
    if (!array) return {};
    const Stretch part = call.stretch(1, array->values.size());
    Ref<Array> reversed = call.memory().make_array();
    reversed->values = array->values;
    const auto first = reversed->values.begin() + static_cast<ptrdiff_t>(part.lowest());
    std::reverse(first, first + part.count);
    return reversed;
}

bool are_same(const Value& a, const Value& b, double epsilon, int depth) {
    const Array *first = a.array(), *second = b.array();
    if (!first || !second || first == second || depth > 100) return is_match(a, b, epsilon);
    if (first->values.size() != second->values.size()) return false;
    for (size_t place = 0; place < first->values.size(); place++) {
        if (!are_same(first->values[place], second->values[place], epsilon, depth + 1)) return false;
    }
    return true;
}
Value array_equals(Call& call) { return call[0].array() && call[1].array() && are_same(call[0], call[1], call.scripts().epsilon, 0); }

// The place of a value, -1 if it is not there.
int find_in(Call& call) {
    const Array* array = call.array(0);
    if (!array) return -1;
    const Stretch part = call.stretch(2, array->values.size());
    for (int n = 0; n < part.count; n++) {
        if (is_match(array->values[part.place(n)], call[1], call.scripts().epsilon)) return static_cast<int>(part.place(n));
    }
    return -1;
}
Value array_get_index(Call& call) { return find_in(call); }
Value array_contains(Call& call) { return find_in(call) >= 0; }

Value array_unique(Call& call) {
    const Array* array = call.array(0);
    if (!array) return {};
    const Stretch part = call.stretch(1, array->values.size());
    Ref<Array> unique = call.memory().make_array();
    for (int n = 0; n < part.count; n++) {
        const Value& value = array->values[part.place(n)];
        const auto is_same = [&](const Value& other) { return is_match(value, other, call.scripts().epsilon); };
        if (std::none_of(unique->values.begin(), unique->values.end(), is_same)) unique->values.push_back(value);
    }
    return unique;
}

// Calls a function with each element and its place, until `visit(element, answer)` is false. The function can change the array.
template <typename Visit>
void ask_for_each(Call& call, Visit&& visit) {
    const Ref<Array> array(call.array(0));
    if (!array) return;
    const Stretch part = call.stretch(2, array->values.size());
    for (int n = 0; n < part.count && part.place(n) < array->values.size(); n++) {
        const Value element = array->values[part.place(n)];
        const Value answer = call.run(call[1], {element, part.place(n)});
        if (call.failed() || !visit(element, answer, part.place(n))) return;
    }
}

Value array_map(Call& call) {
    Ref<Array> mapped = call.memory().make_array();
    ask_for_each(call, [&](const Value&, const Value& answer, size_t) { return mapped->values.push_back(answer), true; });
    return mapped;
}
Value array_filter(Call& call) {
    Ref<Array> filtered = call.memory().make_array();
    ask_for_each(call, [&](const Value& element, const Value& answer, size_t) {
        if (is_true(answer)) filtered->values.push_back(element);
        return true;
    });
    return filtered;
}
Value array_any(Call& call) {
    bool any = false;
    ask_for_each(call, [&](const Value&, const Value& answer, size_t) { return !(any = is_true(answer)); });
    return any;
}
Value array_all(Call& call) {
    bool all = true;
    ask_for_each(call, [&](const Value&, const Value& answer, size_t) { return all = is_true(answer); });
    return all;
}
Value array_find_index(Call& call) {
    int found = -1;
    ask_for_each(call, [&](const Value&, const Value& answer, size_t place) {
        if (is_true(answer)) found = static_cast<int>(place);
        return found < 0;
    });
    return found;
}

// array_reduce(array, function(previous, element, place), first, offset, length)
Value array_reduce(Call& call) {
    const Ref<Array> array(call.array(0));
    if (!array) return {};
    const Stretch part = call.stretch(3, array->values.size());
    int n = 0;
    Value result = call[2];
    if (call.count() < 3 && part.count > 0) result = array->values[part.place(n++)];
    for (; n < part.count && part.place(n) < array->values.size() && !call.failed(); n++) {
        const Value element = array->values[part.place(n)];
        result = call.run(call[1], {result, element, part.place(n)});
    }
    return result;
}

// Sorts values so that equal ones keep their order. `is_before(a, b)` may ask a script, which can answer anything.
template <typename IsBefore>
void sort_values(std::vector<Value>& values, IsBefore&& is_before) {
    std::vector<Value> merged(values.size());
    for (size_t length = 1; length < values.size(); length *= 2) {
        for (size_t start = 0; start < values.size(); start += 2 * length) {
            size_t left = start, right = std::min(start + length, values.size());
            const size_t left_end = right, right_end = std::min(right + length, values.size());
            for (size_t to = start; to < right_end; to++) {
                const bool takes_right = left == left_end || (right < right_end && is_before(values[right], values[left]));
                merged[to] = std::move(values[takes_right ? right++ : left++]);
            }
        }
        values.swap(merged);
    }
}

// Numbers stand before texts, and both before everything else.
int rank(const Value& value) {
    double number;
    return to_real(value, number) ? 0 : value.text() ? 1 : 2;
}

Value array_sort(Call& call) {
    const Ref<Array> array(call.array(0));
    if (!array) return {};
    std::vector<Value> values = array->values;  // the function that compares sees the old order
    if (call.scripts().function_of(call[1]) >= 0 && !call[1].is_number()) {
        sort_values(values, [&](const Value& a, const Value& b) {
            double answer = 0;
            return !call.failed() && to_real(call.run(call[1], {a, b}), answer) && answer < 0;
        });
        if (call.failed()) return {};
    } else {
        const bool ascending = call.yes(1);
        sort_values(values, [&](const Value& a, const Value& b) {
            const Value &low = ascending ? a : b, &high = ascending ? b : a;
            if (rank(low) != rank(high)) return rank(low) < rank(high);
            return compare(low, high, 0) == Order::kLess;
        });
    }
    array->values = std::move(values);
    return {};
}

const Function language_functions[] = {
    {"typeof", 1, 1, typeof_value},
    {"is_array", 1, 1, is_kind<Kind::kArray>},
    {"is_bool", 1, 1, is_kind<Kind::kBool>},
    {"is_callable", 1, 1, is_callable},
    {"is_infinity", 1, 1, is_infinity},
    {"is_instanceof", 2, 2, is_instanceof},
    {"is_int64", 1, 1, is_kind<Kind::kInt64>},
    {"is_method", 1, 1, is_kind<Kind::kMethod>},
    {"is_nan", 1, 1, is_nan},
    {"is_numeric", 1, 1, is_numeric},
    {"is_real", 1, 1, is_real},
    {"is_string", 1, 1, is_kind<Kind::kText>},
    {"is_struct", 1, 1, is_struct},
    {"is_undefined", 1, 1, is_kind<Kind::kUndefined>},
    {"instanceof", 1, 1, instanceof},
    {"real", 1, 1, real},
    {"int64", 1, 1, int64},
    {"bool", 1, 1, bool_of},
    {"ptr", 1, 1, ptr},
    {"string", 1, kAnyNumber, string},
    {"json_parse", 1, 1, json_parse},
    {"json_stringify", 1, 2, json_stringify},
    {"math_get_epsilon", 0, 0, math_get_epsilon},
    {"math_set_epsilon", 1, 1, math_set_epsilon},
    {"gc_collect", 0, 0, gc_collect},

    {"struct_exists", 2, 2, variable_struct_exists},
    {"struct_get_from_hash", 2, 2, struct_get_from_hash},
    {"variable_struct_exists", 2, 2, variable_struct_exists},
    {"variable_struct_get", 2, 2, variable_struct_get},
    {"variable_struct_get_names", 1, 1, variable_get_names},
    {"variable_struct_names_count", 1, 1, variable_struct_names_count},
    {"variable_struct_remove", 2, 2, variable_struct_remove},
    {"variable_struct_set", 3, 3, variable_struct_set},
    {"variable_instance_exists", 2, 2, variable_instance_exists},
    {"variable_instance_get", 2, 2, variable_instance_get},
    {"variable_instance_get_names", 1, 1, variable_get_names},
    {"variable_instance_set", 3, 3, variable_instance_set},
    {"variable_global_exists", 1, 1, variable_global_exists},
    {"variable_global_set", 2, 2, variable_global_set},
    {"StructCopy", 1, 1, StructCopy},

    {"method", 2, 2, method},
    {"method_call", 1, 4, method_call},
    {"script_execute", 1, kAnyNumber, script_execute},
    {"script_execute_ext", 1, 4, script_execute_ext},
    {"script_exists", 1, 1, script_exists},
    {"script_get_name", 1, 1, script_get_name},

    {"array_all", 2, 4, array_all},
    {"array_any", 2, 4, array_any},
    {"array_concat", 0, kAnyNumber, array_concat},
    {"array_contains", 2, 4, array_contains},
    {"array_copy", 5, 5, array_copy},
    {"array_create", 1, 2, array_create},
    {"array_delete", 3, 3, array_delete},
    {"array_equals", 2, 2, array_equals},
    {"array_filter", 2, 4, array_filter},
    {"array_find_index", 2, 4, array_find_index},
    {"array_first", 1, 1, array_first},
    {"array_get", 2, 2, array_get},
    {"array_get_index", 2, 4, array_get_index},
    {"array_insert", 2, kAnyNumber, array_insert},
    {"array_last", 1, 1, array_last},
    {"array_length", 1, 1, array_length},
    {"array_map", 2, 4, array_map},
    {"array_pop", 1, 1, array_pop},
    {"array_push", 1, kAnyNumber, array_push},
    {"array_reduce", 2, 5, array_reduce},
    {"array_resize", 2, 2, array_resize},
    {"array_reverse", 1, 3, array_reverse},
    {"array_set", 3, 3, array_set},
    {"array_shift", 1, 1, array_shift},
    {"array_sort", 2, 2, array_sort},
    {"array_unique", 1, 3, array_unique},
};

}  // namespace

void add_language_functions(Scripts& scripts) { scripts.add(language_functions); }

}  // namespace beyond
