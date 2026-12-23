// Short ways to the busiest functions of the library, for the C++ code of the scripts. The compiler reads here which ways there are:
//
//     inline double ds_list_size(const Value& list) {  // can fail
//
// It takes the first one whose arguments fit: a `double` stands for something that is always a real, an `Asset` for one that the script
// names, a `bool` for anything that the function only asks for its truth, and `const Value&` for anything. `self` comes first if it is
// needed. What answers 1 or 0 can be a `bool`.
//
// A way does exactly what the function does. tests/native_direct.cpp calls both and compares. Whatever is unusual, like a wrong
// argument, goes to the function itself: `ask`.
#pragma once

#include <cmath>

#include "core/random.h"
#include "core/single.h"
#include "draw/tiles.h"
#include "library/data.h"
#include "script/native.h"
#include "world/lists.h"

namespace beyond {

// Tells them where the lists, the instances and the random numbers are. Scripts::load does it (NativeCode::start).
void start_direct(Engine& engine);

namespace native {

namespace inside {

[[gnu::cold]] Value ask(const char* function, Struct& self, std::initializer_list<Value> arguments);
[[gnu::cold]] Value ask(const char* function, std::initializer_list<Value> arguments);

// The list or grid with this number, nullptr if the function itself has to look for it.
template <typename Thing>
const Thing* find(const Numbered<Thing>& all, const Value& number) {
    return number.kind() == Kind::kReal && number.real() >= 0 && number.real() < kLongestArray ? all.find(static_cast<int>(number.real())) : nullptr;
}
// Whether something is a number from 0 on. Then a place that is too large for an int is only one behind the end.
inline bool is_place(const Value& place) { return place.kind() == Kind::kReal && place.real() >= 0; }

// Whether an instance with this number is awake, or any of an object with this number.
inline bool is_awake(int number) {
    if (number < kFirstInstance) return now.lists->count(number) > 0;
    const Instance* const found = now.instances->find(number);
    return found && found->active;
}

inline double set_bit(double tile, uint32_t bit, bool yes) {
    const uint32_t old = static_cast<uint32_t>(bits(tile));
    return yes ? old | bit : old & ~bit;
}

}  // namespace inside

// --- Numbers ---------------------------------------------------------------------------------------------------------

inline double abs(double number) { return std::fabs(number); }
inline double sign(double number) { return (number > 0) - (number < 0); }
inline double floor(double number) { return std::floor(number); }
inline double ceil(double number) { return std::ceil(number); }
inline double round(double number) { return std::nearbyint(number) + 0.0; }
inline double sqr(double number) { return number * number; }
inline double min(double a, double b) { return b < a ? b : a; }
inline double min(double a, double b, double c) { return min(min(a, b), c); }
inline double max(double a, double b) { return b > a ? b : a; }
inline double max(double a, double b, double c) { return max(max(a, b), c); }
inline double clamp(double number, double least, double most) { return std::min(std::max(number, least), most); }

inline double lengthdir_x(double length, double direction) { return single::lengthdir_x(static_cast<float>(length), static_cast<float>(direction)); }
inline double lengthdir_y(double length, double direction) { return single::lengthdir_y(static_cast<float>(length), static_cast<float>(direction)); }
inline double point_distance(double x1, double y1, double x2, double y2) {
    return single::length(static_cast<float>(x2) - static_cast<float>(x1), static_cast<float>(y2) - static_cast<float>(y1));
}
inline double point_direction(double x1, double y1, double x2, double y2) {
    return single::direction(static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(x2), static_cast<float>(y2));
}

inline double random(double most) { return failed() ? 0 : now.random->real() * most; }
inline double random_range(double a, double b) { return failed() ? 0 : std::min(a, b) + now.random->real() * std::fabs(b - a); }

inline double tile_set_mirror(double tile, bool yes) { return inside::set_bit(tile, kTileMirrored, yes); }
inline double tile_set_flip(double tile, bool yes) { return inside::set_bit(tile, kTileFlipped, yes); }
inline double tile_set_rotate(double tile, bool yes) { return inside::set_bit(tile, kTileTurned, yes); }

// --- Kinds and arrays ------------------------------------------------------------------------------------------------

inline bool is_array(const Value& value) { return value.kind() == Kind::kArray; }
inline bool is_string(const Value& value) { return value.kind() == Kind::kText; }
inline bool is_struct(const Value& value) { return value.kind() == Kind::kMethod || (value.kind() == Kind::kStruct && !value.slot().structure->is_instance); }
inline double array_length(const Value& value) {
    const Array* const array = value.array();
    return array ? static_cast<double>(array->values.size()) : 0;
}

// --- Lists and grids -------------------------------------------------------------------------------------------------

inline double ds_list_size(const Value& list) {  // can fail
    const List* const found = inside::find(now.data->lists, list);
    return BEYOND_LIKELY(found) ? static_cast<double>(found->values.size()) : number_in(inside::ask("ds_list_size", {list}));
}
inline Value ds_list_find_value(const Value& list, const Value& place) {  // can fail
    const List* const found = inside::find(now.data->lists, list);
    if (!BEYOND_LIKELY(found && inside::is_place(place))) return inside::ask("ds_list_find_value", {list, place});
    return place.real() < static_cast<double>(found->values.size()) ? found->values[static_cast<size_t>(place.real())] : Value();
}
inline Value ds_grid_get(const Value& grid, const Value& x, const Value& y) {  // can fail
    const Grid* const found = inside::find(now.data->grids, grid);
    if (!BEYOND_LIKELY(found && inside::is_place(x) && inside::is_place(y))) return inside::ask("ds_grid_get", {grid, x, y});
    if (!(x.real() < found->width && y.real() < found->height)) return {};
    return found->cells[static_cast<size_t>(y.real()) * static_cast<size_t>(found->width) + static_cast<size_t>(x.real())];
}

// --- Instances -------------------------------------------------------------------------------------------------------

inline bool instance_exists(Asset object) { return (object.thing == Thing::kObject || object.thing == Thing::kInstance) && inside::is_awake(object.number); }
inline bool instance_exists(Struct& self, const Value& whom) {
    if (whom.is_reference() && whom.reference().thing == Thing::kInstance && whom.reference().number >= 0) return inside::is_awake(whom.reference().number);
    if (whom.kind() == Kind::kReal && whom.real() == kNoone) return false;
    return yes(inside::ask("instance_exists", self, {whom}));
}

}  // namespace native
}  // namespace beyond
