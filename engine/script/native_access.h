// Belongs to script/native.h: variables, their owners, and arrays.
#pragma once

#include <initializer_list>

#include "script/array.h"
#include "script/instance.h"
#include "script/native_values.h"

namespace beyond::native {

// --- Variables of structs and instances ------------------------------------------------------------------------------
// The owner is a Struct or an Instance, or a Value that stands for one.

// Remembers where a variable lies in all structs of the same shape. The code has one for each variable that a function uses.
struct Place {
    uint32_t name;       // its number in the compiler's list of names
    uint32_t shape = 0;  // no shape has this number
    uint32_t place = 0;
};

// What fails if there is no such variable, looks for it by its name, and remembers its place.
const Value& find(Struct& owner, Place& at);
const Value& find(const Value& owner, Place& at);
const Value& find_or_undefined(Struct& owner, Place& at);
const Value& find_or_undefined(const Value& owner, Place& at);
Value& find_to_change(Struct& owner, Place& at);
Value& find_to_change(const Value& owner, Place& at);
Value& find_or_make(Struct& owner, Place& at);
Value& find_or_make(const Value& owner, Place& at);
void set_other(Struct& owner, Place& at, Value value);
void set_other(const Value& owner, Place& at, Value value);  // through an object: of all its instances

inline bool fits(const Struct& owner, const Place& at) { return BEYOND_LIKELY(owner.shape_number == at.shape); }
inline bool fits(const Value& owner, const Place& at) { return BEYOND_LIKELY(owner.kind() == Kind::kStruct) && fits(*owner.slot().structure, at); }
inline Value& value_at(const Struct& owner, const Place& at) { return const_cast<Value&>(owner.values.data()[at.place]); }
inline Value& value_at(const Value& owner, const Place& at) { return value_at(*owner.slot().structure, at); }

inline const Value& get(Struct& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find(owner, at); }
inline const Value& get(const Value& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find(owner, at); }
// The same for struct_get and the like, where nothing fails if it is missing.
inline const Value& get_or_undefined(Struct& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find_or_undefined(owner, at); }
inline const Value& get_or_undefined(const Value& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find_or_undefined(owner, at); }
// The variable itself, for `a += b`.
inline Value& change(Struct& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find_to_change(owner, at); }
inline Value& change(const Value& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find_to_change(owner, at); }
// The same, but it may be new: for writing into the array that it holds.
inline Value& make(Struct& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find_or_make(owner, at); }
inline Value& make(const Value& owner, Place& at) { return fits(owner, at) ? value_at(owner, at) : find_or_make(owner, at); }

// Whether something can come from a calculation that has failed. Then it must not be stored.
template <typename T>
constexpr bool kCanFail = !std::is_same_v<T, int> && !std::is_same_v<T, Constant> && !std::is_same_v<T, Asset>;

template <typename T>
void set(Struct& owner, Place& at, T&& value) {
    if (kCanFail<std::decay_t<T>> && failed()) return;
    if (fits(owner, at)) value_at(owner, at) = to_value(std::forward<T>(value));
    else set_other(owner, at, to_value(std::forward<T>(value)));
}
template <typename T>
void set(const Value& owner, Place& at, T&& value) {
    if (failed()) return;
    if (fits(owner, at)) value_at(owner, at) = to_value(std::forward<T>(value));
    else set_other(owner, at, to_value(std::forward<T>(value)));
}

// --- Other variables -------------------------------------------------------------------------------------------------

[[gnu::cold]] Value& missing_local(const char* name);
[[gnu::cold]] Value& missing_global(int place);

// A local variable that may not be set yet.
inline Value& check(Value& local, const char* name) { return BEYOND_LIKELY(local.kind() != Kind::kUnset) ? local : missing_local(name); }

// Global variables lie next to each other in the order that the compiler gave them.
struct Global {
    int place;
};
inline Value& make(Global global) { return now.globals[global.place]; }
inline Value& change(Global global) { return BEYOND_LIKELY(make(global).kind() != Kind::kUnset) ? make(global) : missing_global(global.place); }
inline const Value& get(Global global) { return change(global); }

// A static variable of a function of ours, by its place among them.
Value& static_variable(int function, int place);
// Whether the function still has to give them their first values. It says so once.
bool is_first_call(int function);

// A variable of any of these kinds.
template <typename T>
void set(Value& variable, T&& value) {
    if (kCanFail<std::decay_t<T>> && failed()) return;
    variable = to_value(std::forward<T>(value));
}
template <typename T>
void set(Global global, T&& value) { set(make(global), std::forward<T>(value)); }

// --- a += b ----------------------------------------------------------------------------------------------------------

void put(Value& variable, Value result);  // unless something has failed

#define BEYOND_CHANGE(name, function, sign)                                              \
    template <typename T>                                                                \
    void name(Value& variable, const T& amount) {                                        \
        if (failed()) return;                                                            \
        if (BEYOND_LIKELY(variable.kind() == Kind::kReal && inside::is_real(amount))) {  \
            const_cast<Slot&>(variable.slot()).real sign inside::number(amount);         \
        } else {                                                                         \
            put(variable, function(variable, amount));                                   \
        }                                                                                \
    }
BEYOND_CHANGE(add_to, add, +=)
BEYOND_CHANGE(subtract_from, subtract, -=)
BEYOND_CHANGE(multiply_by, multiply, *=)
BEYOND_CHANGE(divide_by, divide, /=)
#undef BEYOND_CHANGE

// ++ and -- inside of an expression: changes the variable and gives its value before or after that.
Value step(Value& variable, int by, bool gives_new);

// --- Owners ----------------------------------------------------------------------------------------------------------

// Each of these fails if there is nobody, and answers an instance that does not belong to the game.
Instance& other_first(int object);
Instance& other_instance(const Value& value);
Struct& other_owner(const Value& value);

// The first instance of an object, for oLink.x.
inline Instance& first(Asset object) {
    const FirstInstance& first = now.firsts[object.number];
    return BEYOND_LIKELY(first.version == now.instances->version && first.instance) ? *first.instance : other_first(object.number);
}
inline Struct& owner(const Value& value) {
    return BEYOND_LIKELY(value.kind() == Kind::kStruct && !value.slot().structure->is_packed) ? *value.slot().structure : other_owner(value);
}
inline Instance& instance(const Value& value) {
    if (value.is_reference() && value.reference().thing == Thing::kInstance) {
        if (Instance* const found = now.instances->find(value.reference().number)) return *found;
    }
    return other_instance(value);
}
inline Struct& global_struct() { return *now.global_struct; }

// Everybody that a `with` block goes through: for (Instance& link : Each<Instance>(oLink)). The list is made at the start.
class With {
public:
    explicit With(const Value& whom);
    explicit With(Struct& one);
    ~With() {
        if (last_ != first_) release();
    }
    With(const With&) = delete;
    With& operator=(const With&) = delete;

protected:
    static Struct& at(size_t place);
    void release();
    size_t first_, last_;  // places in Rules::present
    int hero_ = -1;        // whose moment it was, if there are several heroes
};
template <typename Whom>
class Each : public With {
public:
    using With::With;
    class Iterator {
    public:
        explicit Iterator(size_t place) : place_(place) {}
        Whom& operator*() const { return static_cast<Whom&>(at(place_)); }
        void operator++() { place_++; }
        bool operator!=(const Iterator& other) const { return place_ != other.place_; }

    private:
        size_t place_;
    };
    Iterator begin() const { return Iterator(first_); }
    Iterator end() const { return Iterator(last_); }
};

// --- GameMaker's own variables of an instance ------------------------------------------------------------------------

inline void note(Instance& who, uint8_t what) {
    if (what & ~who.changed) now.instances->note(who, what);
}
// The struct or instance itself if the owner is one, nullptr for numbers and objects.
inline Struct* struct_in(Struct& owner) { return &owner; }
inline Struct* struct_in(const Value& owner) { return owner.structure(); }

// get_x(who) and set_x(who, value). If the owner is not known to be an instance, it may be a struct with a variable of the same name:
// get_x(owner, at.x) and set_x(owner, at.x, value).
#define BEYOND_GET(name, type, value)                                                                       \
    inline type get_##name(const Instance& who) { return value; }                                           \
    inline Value get_##name(Struct& owner, Place& at) {                                                     \
        return owner.is_instance ? Value(get_##name(static_cast<const Instance&>(owner))) : get(owner, at); \
    }                                                                                                       \
    inline Value get_##name(const Value& whom, Place& at) { return get_##name(owner(whom), at); }
#define BEYOND_SET(name, change)                                                                                                        \
    inline void set_##name(Instance& who, double value) {                                                                               \
        if (failed()) return;                                                                                                           \
        change;                                                                                                                         \
    }                                                                                                                                   \
    template <typename Owner, typename T>                                                                                               \
    void set_##name(Owner&& owner, Place& at, T&& value) {                                                                              \
        Struct* const found = struct_in(owner);                                                                                         \
        if (found && found->is_instance) set_##name(static_cast<Instance&>(*found), real(value));                                       \
        else set(owner, at, std::forward<T>(value));                                                                                    \
    }

BEYOND_GET(x, double, who.x)
BEYOND_GET(y, double, who.y)
BEYOND_GET(xstart, double, who.xstart)
BEYOND_GET(ystart, double, who.ystart)
BEYOND_GET(xprevious, double, who.xprevious)
BEYOND_GET(yprevious, double, who.yprevious)
BEYOND_GET(hspeed, double, who.motion.hspeed)
BEYOND_GET(vspeed, double, who.motion.vspeed)
BEYOND_GET(speed, double, who.motion.speed)
BEYOND_GET(direction, double, who.motion.direction)
BEYOND_GET(friction, double, who.friction)
BEYOND_GET(gravity, double, who.gravity)
BEYOND_GET(gravity_direction, double, who.gravity_direction)
BEYOND_GET(image_index, double, who.image_index)
BEYOND_GET(image_speed, double, who.image_speed)
BEYOND_GET(image_xscale, double, who.image_xscale)
BEYOND_GET(image_yscale, double, who.image_yscale)
BEYOND_GET(image_angle, double, who.image_angle)
BEYOND_GET(image_alpha, double, who.image_alpha)
BEYOND_GET(image_blend, double, who.image_blend)
BEYOND_GET(depth, double, who.depth)
BEYOND_GET(visible, double, who.visible)
BEYOND_GET(solid, double, who.solid)
BEYOND_GET(persistent, double, who.persistent)
BEYOND_GET(sprite_index, Value, Value::reference(Thing::kSprite, who.sprite))
BEYOND_GET(mask_index, Value, Value::reference(Thing::kSprite, who.mask))
BEYOND_GET(layer, Value, Value::reference(Thing::kLayer, who.layer))
BEYOND_GET(object_index, Value, Value::reference(Thing::kObject, who.object))
BEYOND_GET(id, Value, Value::reference(Thing::kInstance, who.id))

BEYOND_SET(x, who.x = static_cast<float>(value); note(who, kMoved))
BEYOND_SET(y, who.y = static_cast<float>(value); note(who, kMoved))
BEYOND_SET(xstart, who.xstart = static_cast<float>(value))
BEYOND_SET(ystart, who.ystart = static_cast<float>(value))
BEYOND_SET(xprevious, who.xprevious = static_cast<float>(value))
BEYOND_SET(yprevious, who.yprevious = static_cast<float>(value))
BEYOND_SET(hspeed, who.motion.set_hspeed(static_cast<float>(value)))
BEYOND_SET(vspeed, who.motion.set_vspeed(static_cast<float>(value)))
BEYOND_SET(speed, who.motion.set_speed(static_cast<float>(value)))
BEYOND_SET(direction, who.motion.set_direction(static_cast<float>(value)))
BEYOND_SET(friction, who.friction = static_cast<float>(value))
BEYOND_SET(gravity, who.gravity = static_cast<float>(value))
BEYOND_SET(gravity_direction, who.gravity_direction = static_cast<float>(value))
BEYOND_SET(image_index, who.image_index = static_cast<float>(value); note(who, kReshaped))
BEYOND_SET(image_speed, who.image_speed = static_cast<float>(value))
BEYOND_SET(image_xscale, who.image_xscale = static_cast<float>(value); note(who, kReshaped))
BEYOND_SET(image_yscale, who.image_yscale = static_cast<float>(value); note(who, kReshaped))
BEYOND_SET(image_angle, who.image_angle = static_cast<float>(value); note(who, kReshaped))
BEYOND_SET(image_alpha, who.image_alpha = static_cast<float>(value))
BEYOND_SET(image_blend, who.image_blend = static_cast<uint32_t>(cut_to_int64(value)))
BEYOND_SET(visible, who.visible = cut_to_int32(value) != 0)
BEYOND_SET(solid, who.solid = cut_to_int32(value) != 0)
BEYOND_SET(persistent, who.persistent = cut_to_int32(value) != 0)
#undef BEYOND_GET
#undef BEYOND_SET

// All others need a function. `variable` is a number in the compiler's list of them.
Value read_own(int variable, Struct& owner);
Value read_own(int variable, Struct& owner, Place& at);  // the owner may be a struct with a variable of this name
Value read_own(int variable, const Value& owner, Place& at);
void write_own(int variable, Struct& owner, const Value& value);
void write_own(int variable, Struct& owner, Place& at, const Value& value);
void write_own(int variable, const Value& owner, Place& at, const Value& value);
void write_own(int variable, Asset object, const Value& value);  // of all its instances
// alarm[2], also of a struct that has an array of this name.
Value own_element(int variable, Struct& owner, const Value& index);
Value own_element(int variable, const Value& owner, const Value& index);
void set_own_element(int variable, Struct& owner, const Value& index, const Value& value);
void set_own_element(int variable, const Value& owner, const Value& index, const Value& value);
inline double get_alarm(const Instance& who, int number) { return who.alarm[number]; }
inline void set_alarm(Instance& who, int number, double value) {
    if (!failed()) who.alarm[number] = cut_to_int32(value);
}
// Those that belong to nobody, such as `room`.
Value engine_value(int variable);
Value engine_value(int variable, const Value& index);
void set_engine_value(int variable, const Value& value);
void set_engine_value(int variable, const Value& index, const Value& value);

// --- Arrays ----------------------------------------------------------------------------------------------------------

const Value& other_element(const Value& array, const Value& place);  // everything unusual, and errors
Array& other_array(Value& variable);
Value& other_element_to_set(Array& array, const Value& place);

namespace inside {
template <typename T>
size_t place_in(const T& place) { return is_real(place) ? static_cast<uint32_t>(whole(number(place))) : UINT32_MAX; }
}  // namespace inside

template <typename T>
const Value& element(const Value& array, const T& place) {
    if (BEYOND_LIKELY(array.kind() == Kind::kArray)) {
        const std::vector<Value>& values = array.slot().array->values;  // empty as long as it is packed
        const size_t at = inside::place_in(place);
        if (BEYOND_LIKELY(at < values.size())) return values.data()[at];
    }
    return other_element(array, to_value(place));
}
// An element that is there, for `a[i] += b`.
template <typename T>
Value& element_to_change(const Value& array, const T& place) { return const_cast<Value&>(element(array, place)); }

// The element of the array in a variable, which is about to be written into. If the variable holds no array, it gets a new one, and the
// array becomes longer if it has to.
template <typename T>
Value& inner(Value& variable, const T& place) {
    Array& array = BEYOND_LIKELY(variable.kind() == Kind::kArray && !variable.slot().array->is_packed) ? *variable.slot().array : other_array(variable);
    const size_t at = inside::place_in(place);
    return BEYOND_LIKELY(at < array.values.size()) ? array.values.data()[at] : other_element_to_set(array, to_value(place));
}
// The value comes as a copy, because making room can move what it is a part of.
template <typename P, typename T>
void set_element(Value& variable, const P& place, T value) {
    if (!failed()) set(inner(variable, place), std::move(value));
}

Value make_list();
Value make_list(std::initializer_list<Value> values);  // [1, "two", 3]
Value list_of_numbers(std::initializer_list<double> numbers);

}  // namespace beyond::native
