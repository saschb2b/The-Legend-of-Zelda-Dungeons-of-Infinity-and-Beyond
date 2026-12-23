// Which variables a struct or an instance has, and at which place of its `values` each one lies.
//
// Structs that got the same variables in the same order share one Shape. An instruction that has once found `hp` at place 3
// of a shape only needs to compare the shape's number the next time. Library functions have little to do with shapes: they use
// `find`, `get` and `set` of Struct.
#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "script/names.h"

namespace beyond {

// What the structs of one constructor have in common.
struct Origin {
    std::string_view name;             // of the constructor, empty for a plain struct
    int function = -1;                 // its number as in script/scripts.h
    Ref<Struct> statics;               // its static variables, which every struct of it can read. Empty if it has none
    const Origin* parent = nullptr;    // the constructor that it inherits from
};

class Shape {
public:
    // Never the same for two shapes, also not for one that is gone.
    uint32_t number() const { return number_; }
    size_t size() const { return size_; }
    Name name(size_t place) const { return names_->list[place]; }
    // The place of a variable, or -1.
    int find(Name name) const {
        const int place = names_->find(name);
        return place < static_cast<int>(size_) ? place : -1;
    }
    const Origin* origin() const { return origin_; }
    // The shape that others like this one got with their next variable, nullptr if there was none.
    Shape* longer() const { return longer_; }
    // Whether it belongs to one struct alone and changes with it.
    bool is_single() const { return single_; }
    // How many variables others of the same origin have got that began like this one. 0 if that says nothing.
    size_t usual_size() const { return origin_ ? names_->list.size() : 0; }

private:
    friend class Shapes;

    // Shapes that grow out of each other share one list. Each of them only knows its first `size_` names.
    struct NameList {
        std::vector<Name> list;
        std::vector<uint32_t> table;  // place + 1 for the hash of a name, 0 for nothing. Empty while the list is short
        int find(Name name) const;
        void add(Name name);
        void index();
    };

    std::shared_ptr<NameList> names_;
    const Origin* origin_ = nullptr;
    Shape* longer_ = nullptr;  // with one more name of the same list
    uint32_t size_ = 0;
    uint32_t number_ = 0;
    bool single_ = false;
};

class Shapes {
public:
    Shapes();
    ~Shapes();

    // The shape of a new struct. Give every constructor and object an Origin of its own, that lives as long as the shapes.
    Shape& empty(const Origin* origin = nullptr);

    // What a struct's shape becomes when the struct gets one more variable at its end, or loses one.
    Shape& add(Shape& shape, Name name);
    Shape& remove(Shape& shape, size_t place);
    // A struct that had this shape is gone.
    void leave(Shape& shape) {
        if (shape.single_) free_single(shape);
    }
    // A shape for one struct alone.
    Shape& separate(const Shape& shape);
    // The same shape if a plain struct can have it, otherwise nullptr.
    static Shape* plain(Shape& shape) { return !shape.origin_ && !shape.single_ ? &shape : nullptr; }

private:
    Shape& make(const Origin* origin);
    void free_single(Shape& shape);

    std::vector<std::unique_ptr<Shape>> shared_;
    std::unordered_map<const Origin*, Shape*> empty_;
    std::unordered_map<uint64_t, Shape*> branches_;  // by the number of the shorter shape and the added name
    uint32_t last_number_ = 0;
};

}  // namespace beyond
