// The arrays, structs, methods and instances that exist.
//
// Each of them goes away with the last Value or Ref that refers to it. Only things that refer to each other in a circle stay
// behind, such as a struct and a method that is bound to it. `collect` finds and frees those. It belongs between two steps,
// when enough was made since the last time.
//
// `collect` needs no list of what is still in use: it compares how often a thing is referred to with how often that happens
// from inside of the things it looks at. Whatever is held from elsewhere, by a Value or Ref in any C++ structure, is therefore
// kept with all it refers to. The data structures of the library (ds_lists, maps …) need to do nothing for it.
//
// Most of what exists is the game's data and never changes. So what has outlived a collection counts as settled, and the next
// ones leave it alone until so much has settled that it is worth looking at everything again.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "script/names.h"
#include "script/shape.h"
#include "script/value.h"

namespace beyond {

struct Packed;  // script/packed.h

class Memory {
public:
    Memory();
    ~Memory();
    Memory(const Memory&) = delete;
    Memory& operator=(const Memory&) = delete;

    Names names;
    Shapes shapes;

    // `size` places that hold 0.
    Ref<Array> make_array(size_t size = 0);
    // Like array_create, with a possible delay until the first access on small systems.
    Value make_array(size_t size, const Value& initial);
    // A struct without variables, like `{}`.
    Ref<Struct> make_struct();
    Ref<Struct> make_struct(Shape& shape);  // for the interpreter: one of a constructor
    // A plain struct with the same variables and values.
    Ref<Struct> make_copy(const Struct& structure);
    // A function that always runs with `self`. Undefined for `self`: it runs with the struct that it is called on.
    // `function` is a number as in script/scripts.h.
    Ref<Method> make_method(const Value& self, int function);
    // An instance of an object with GameMaker's defaults. Its number, place and the rest are for the world to set.
    Ref<Instance> make_instance(int object);
    // An array or struct that gets its content when somebody asks for it: from `packed`, where it begins at `place`.
    Value make_packed(Kind kind, const std::shared_ptr<const Packed>& packed, size_t place);
    // If nobody has asked for the content of an array or struct yet: puts a copy of it, just as packed, in its place. Otherwise false.
    bool copy_packed(Value& value);
    // What the content of an array or struct will come from if nobody has asked for it yet, and if there is nothing else in there. Otherwise nullptr.
    std::shared_ptr<const Packed> find_packed(const Value& value) const;

    // Frees what is only held in circles, and says how many containers that were. After a lot of data was read it only settles.
    size_t collect();
    size_t collect_everything();
    // Counts all there is as settled without looking at it. For large data that stays, right after it was read.
    void settle();
    size_t count() const { return all_.size(); }
    size_t made_since_collection() const { return made_; }
    size_t unsettled() const { return all_.size() - settled_; }
    // Shows every value in an array or a struct, also those of instances and the global ones. It may be given another text. What is still
    // packed has none.
    void each_value(const std::function<void(Value&)>& visit);
    // How many references do not come from other containers. For tests: whoever lets go of all he took leaves it as it was.
    size_t held_from_outside() const;

private:
    friend struct WholeState;
    friend struct Container;
    friend void dispose(Kind kind, Counted* thing);
    friend void unpack(Container& container);
    struct PackedPlace {
        std::shared_ptr<const Packed> packed;
        size_t place;
    };
    void free(Container* container);
    void put(Container* container, size_t place);
    size_t collect_from(size_t first);
    template <typename Visit>
    static void visit(Container& container, Visit&& visit);

    std::vector<Container*> all_;     // first those that have settled
    size_t settled_ = 0;
    size_t looked_at_ = 0;            // how many had settled when it last looked at everything
    std::vector<std::unique_ptr<Origin>> objects_;  // one for the instances of each object
    std::unordered_map<const Container*, PackedPlace> packed_;  // for each container that is
#if defined(__3DS__)
    std::shared_ptr<const Packed> blank_rows_[8];  // up to eight 32-tile rooms across
#endif
    std::vector<Container*> to_free_;
    bool freeing_ = false;
    size_t made_ = 0;
};

}  // namespace beyond
