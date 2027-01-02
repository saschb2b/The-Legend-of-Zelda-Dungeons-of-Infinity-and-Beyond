#include "script/memory.h"

#include <cmath>
#include <cstdlib>

#include "script/array.h"
#include "script/instance.h"
#include "script/method.h"
#include "script/packed.h"
#include "script/struct.h"
#include "script/text.h"

namespace beyond {

Container::Container(Kind the_kind, Memory& the_memory) : kind(the_kind), memory(the_memory), place_(static_cast<uint32_t>(the_memory.all_.size())) {
    memory.all_.push_back(this);
    memory.made_++;
}

void dispose(Kind kind, Counted* thing) {
    if (kind == Kind::kText) {
        free(static_cast<Text*>(thing));
    } else {
        Container* const container = static_cast<Container*>(thing);
        container->memory.free(container);
    }
}

Memory::Memory() = default;

Memory::~Memory() {
    // Whoever still refers to something here is about to go as well. Only the circles are left to be found.
    collect_everything();
}

Ref<Array> Memory::make_array(size_t size) {
    Ref<Array> array(new Array(*this));
    if (size > 0) array->values.assign(size, Value(0));
    return array;
}

Value Memory::make_array(size_t size, const Value& initial) {
#if defined(__3DS__)
    // Every room starts with fifteen empty tile grids. Give each row its own
    // identity, but share the packed zeros until someone looks inside that row.
    constexpr size_t kRoom = 32;
    if (size && size % kRoom == 0 && size / kRoom <= std::size(blank_rows_) &&
        initial.kind() == Kind::kReal && initial.real() == 0 && !std::signbit(initial.real())) {
        auto& row = blank_rows_[size / kRoom - 1];
        if (!row) {
            Packer packer(*this, size + 8);
            const size_t start = packer.begin();
            for (size_t i = 0; i < size; ++i) packer.add_number(0);
            packer.end_array(start, static_cast<uint32_t>(size));
            row = packer.finish();
        }
        return make_packed(Kind::kArray, row, 0);
    }
#endif
    auto array = make_array();
    array->values.assign(size, initial);
    return array;
}

Ref<Struct> Memory::make_struct() { return make_struct(shapes.empty()); }
Ref<Struct> Memory::make_struct(Shape& shape) { return Ref<Struct>(new Struct(*this, shape)); }

Ref<Struct> Memory::make_copy(const Struct& from) {
    if (Shape* const shape = shapes.plain(*from.shape)) {
        Ref<Struct> made = make_struct(*shape);
        made->values = from.values;
        return made;
    }
    Ref<Struct> made = make_struct();
    made->values.reserve(from.size());
    for (size_t place = 0; place < from.size(); place++) {
        if (from.values[place].kind() != Kind::kUnset) made->add(from.shape->name(place), from.values[place]);
    }
    return made;
}

Ref<Method> Memory::make_method(const Value& self, int function) { return Ref<Method>(new Method(*this, self, function)); }

Ref<Instance> Memory::make_instance(int object) {
    const size_t place = static_cast<size_t>(object + 1);
    while (objects_.size() <= place) objects_.push_back(std::make_unique<Origin>());
    return Ref<Instance>(new Instance(*this, shapes.empty(objects_[place].get()), object));
}

Value Memory::make_packed(Kind kind, const std::shared_ptr<const Packed>& packed, size_t place) {
    Container* container;
    if (kind == Kind::kArray) {
        container = new Array(*this);
    } else {
        Struct* const structure = new Struct(*this, shapes.empty());
        structure->shape_number = kNoShape;
        container = structure;
    }
    container->is_packed = true;
    packed_.emplace(container, PackedPlace{packed, place});
    Slot made = slot_of(kind);
    made.counted = container;
    return Value::share(made);
}

bool Memory::copy_packed(Value& value) {
    const Slot& slot = value.slot();
    if (slot.kind < Kind::kArray || !static_cast<const Container*>(slot.counted)->is_packed) return false;
    const PackedPlace from = packed_.find(static_cast<const Container*>(slot.counted))->second;  // the list moves when it grows
    value = make_packed(slot.kind, from.packed, from.place);
    return true;
}

std::shared_ptr<const Packed> Memory::find_packed(const Value& value) const {
    const Slot& slot = value.slot();
    if (slot.kind < Kind::kArray || !static_cast<const Container*>(slot.counted)->is_packed) return nullptr;
    const PackedPlace& from = packed_.find(static_cast<const Container*>(slot.counted))->second;
    return from.place == 0 ? from.packed : nullptr;
}

void unpack(Container& container) {
    std::unordered_map<const Container*, Memory::PackedPlace>& all = container.memory.packed_;
    const auto found = all.find(&container);
    const Memory::PackedPlace from = std::move(found->second);
    all.erase(found);
    container.is_packed = false;
    fill(container, from.packed, from.place);
}

void Memory::put(Container* container, size_t place) {
    all_[place] = container;
    container->place_ = static_cast<uint32_t>(place);
}

// Things can form chains of any length, so one that goes only puts those behind it on a list.
void Memory::free(Container* container) {
    to_free_.push_back(container);
    if (freeing_) return;
    freeing_ = true;
    while (!to_free_.empty()) {
        Container* next = to_free_.back();
        to_free_.pop_back();
        size_t gap = next->place_;
        if (gap < settled_) {
            put(all_[--settled_], gap);
            gap = settled_;
        }
        if (gap + 1 < all_.size()) put(all_.back(), gap);
        all_.pop_back();
        if (next->is_packed) packed_.erase(next);
        switch (next->kind) {
            case Kind::kArray: delete static_cast<Array*>(next); break;
            case Kind::kMethod: delete static_cast<Method*>(next); break;
            default:
                if (static_cast<Struct*>(next)->is_instance) delete static_cast<Instance*>(static_cast<Struct*>(next));
                else delete static_cast<Struct*>(next);
        }
    }
    freeing_ = false;
}

// Shows every container that a container refers to. One that is packed refers to none.
template <typename Visit>
void Memory::visit(Container& container, Visit&& visit) {
    const auto look = [&](const Value& value) {
        if (value.kind() >= Kind::kArray) visit(*static_cast<Container*>(value.slot().counted));
    };
    switch (container.kind) {
        case Kind::kArray:
            for (const Value& value : static_cast<Array&>(container).values) look(value);
            break;
        case Kind::kStruct:
            for (const Value& value : static_cast<Struct&>(container).values) look(value);
            break;
        default: look(static_cast<Method&>(container).self);
    }
}

size_t Memory::held_from_outside() const {
    size_t held = 0;
    for (Container* const container : all_) {
        held += container->references;
        visit(*container, [&held](Container&) { held--; });
    }
    return held;
}

void Memory::each_value(const std::function<void(Value&)>& visit) {
    for (Container* const container : all_) {
        if (container->kind == Kind::kMethod) continue;
        for (Value& value : container->kind == Kind::kArray ? static_cast<Array*>(container)->values : static_cast<Struct*>(container)->values) visit(value);
    }
}

// So many new ones at once are data that the game has just read. That stays, and looking at it takes a handheld half a second.
size_t Memory::collect() {
    constexpr size_t kData = 200000;
    if (all_.size() - settled_ > kData) {
        settle();
        return 0;
    }
    const bool enough = settled_ > looked_at_ + looked_at_ / 2 + 100000;
    return enough ? collect_everything() : collect_from(settled_);
}

size_t Memory::collect_everything() {
    const size_t found = collect_from(0);
    looked_at_ = settled_;
    return found;
}

void Memory::settle() {
    settled_ = looked_at_ = all_.size();
    made_ = 0;
}

// Looks at the containers from a place on. Those before it are taken to be in use.
size_t Memory::collect_from(size_t first) {
    constexpr uint32_t kReached = UINT32_MAX;
    for (size_t n = first; n < all_.size(); n++) {
        visit(*all_[n], [first](Container& inner) {
            if (inner.place_ >= first) inner.inside_++;
        });
    }

    // Whatever has more references than those from inside is in use, and so is everything that it leads to.
    std::vector<Container*> open;
    const auto reach = [&](Container& container) {
        if (container.place_ < first || container.inside_ == kReached) return;
        container.inside_ = kReached;
        open.push_back(&container);
    };
    for (size_t n = first; n < all_.size(); n++) {
        if (all_[n]->inside_ != kReached && all_[n]->references > all_[n]->inside_) reach(*all_[n]);
        while (!open.empty()) {
            Container* next = open.back();
            open.pop_back();
            visit(*next, reach);
        }
    }

    std::vector<Value> lost;  // keeps each of them until all are empty
    for (size_t n = first; n < all_.size(); n++) {
        Container* const container = all_[n];
        const bool reached = container->inside_ == kReached;
        container->inside_ = 0;
        if (reached) continue;
        Slot slot = slot_of(container->kind);
        slot.counted = container;
        lost.push_back(Value::share(slot));
    }
    for (const Value& value : lost) {
        const Slot& slot = value.slot();
        if (slot.kind == Kind::kArray) slot.array->values.clear();
        else if (slot.kind == Kind::kStruct) slot.structure->clear();
        else slot.method->self = Value();
    }
    const size_t found = lost.size();
    lost.clear();
    settled_ = all_.size();
    made_ = 0;
    return found;
}

}  // namespace beyond
