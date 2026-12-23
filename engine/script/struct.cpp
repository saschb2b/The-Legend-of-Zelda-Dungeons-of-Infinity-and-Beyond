#include "script/struct.h"

#include "script/scripts.h"

namespace beyond {

using native::now;

void Struct::add(Name name, Value value) {
    shape = &memory.shapes.add(*shape, name);
    shape_number = shape->number();
    if (values.size() == values.capacity()) values.reserve(shape->usual_size());
    values.push_back(std::move(value));
    if (keeps_places && now.scripts && this == &now.scripts->globals()) now.globals = values.data();
}

void Struct::set(Name name, Value value) {
    const int place = shape->find(name);
    if (place >= 0) values[static_cast<size_t>(place)] = std::move(value);
    else add(name, std::move(value));
}

bool Struct::remove(Name name) {
    Value* const found = find(name);
    if (!found) return false;
    const Value old = std::exchange(*found, Value::unset());
    if (keeps_places) return true;
    const ptrdiff_t place = found - values.data();
    shape = &memory.shapes.remove(*shape, static_cast<size_t>(place));
    shape_number = shape->number();
    values.erase(values.begin() + place);
    return true;
}

void Struct::clear() {
    // What the values refer to may refer to this struct, so it is empty before they go.
    const std::vector<Value> old = std::move(values);
    values.clear();
    if (keeps_places) {
        values.resize(old.size(), Value::unset());
        return;
    }
    Shape& old_shape = *shape;
    shape = &memory.shapes.empty(old_shape.origin());
    shape_number = shape->number();
    memory.shapes.leave(old_shape);
}

}  // namespace beyond
