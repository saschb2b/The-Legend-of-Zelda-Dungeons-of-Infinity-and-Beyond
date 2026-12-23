// Structs of the scripts, and the part of an instance that holds its variables.
//
//     Ref<Struct> point = memory.make_struct();
//     point->set("left", 5);
//     if (const Value* left = point->find("left")) …
//
// The names keep the order in which they were set. For the variables that GameMaker itself gives to an instance (`x`, `alarm` …)
// and for reading or writing any variable by the rules of the scripts, see Scripts::read and Scripts::write.
#pragma once

#include <string_view>
#include <vector>

#include "script/memory.h"

namespace beyond {

constexpr uint32_t kNoShape = UINT32_MAX;

struct Struct : Container {
    Struct(Memory& the_memory, Shape& the_shape) : Container(Kind::kStruct, the_memory), shape_number(the_shape.number()), shape(&the_shape) {}
    ~Struct() { memory.shapes.leave(*shape); }

    bool is_instance = false;   // then it is an Instance
    bool keeps_places = false;  // set where instructions know the places: the global and the static variables. Removing leaves a gap
    uint32_t shape_number;      // always shape->number(), ready for the interpreter. kNoShape as long as it is packed
    Shape* shape;               // the name of each value. Only changes through the functions below
    std::vector<Value> values;  // one for each name

    size_t size() const { return values.size(); }
    std::string_view name(size_t place) const { return memory.names.text(shape->name(place)); }

    // A variable of the struct itself, or nullptr if it has none with this name. The pointer is good until a variable is added.
    Value* find(Name name) {
        const int place = shape->find(name);
        return place >= 0 && values[static_cast<size_t>(place)].kind() != Kind::kUnset ? &values[static_cast<size_t>(place)] : nullptr;
    }
    Value* find(std::string_view name) { return find(memory.names.number(name)); }
    // Undefined if it has no variable with this name.
    Value get(std::string_view name) {
        const Value* value = find(name);
        return value ? *value : Value();
    }

    // Changes a variable or adds it at the end.
    void set(Name name, Value value);
    void set(std::string_view name, Value value) { set(memory.names.number(name), std::move(value)); }
    void add(Name name, Value value);  // for a name that the shape does not have
    // False if there was none.
    bool remove(Name name);
    void clear();  // removes all

    // The constructor that made it. nullptr for a plain struct.
    const Origin* origin() const { return shape->origin(); }
};

}  // namespace beyond
