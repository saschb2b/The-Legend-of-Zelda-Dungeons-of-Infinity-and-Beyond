// Arrays of the scripts. Everybody who holds an array sees the same one, writing to it never makes a copy.
//
//     Ref<Array> pair = memory.make_array();
//     pair->values.push_back(1);
//     return pair;
//
// `values` is a plain std::vector. Two things need care: do not hold on to a reference to an element while a script runs that
// could change the array, and make it longer with grow_to or `values.resize(size, Value(0))`, because GameMaker puts 0 into
// new places and a plain `resize` would put undefined there.
#pragma once

#include <vector>

#include "script/memory.h"

namespace beyond {

// More than anybody needs. A script that wants a longer array has made a mistake, and gets an error instead of all the memory.
constexpr int kLongestArray = 1 << 24;

struct Array : Container {
    explicit Array(Memory& the_memory) : Container(Kind::kArray, the_memory) {}

    std::vector<Value> values;

    // The element at a place. A place past the end makes the array longer, with 0 in the new places.
    Value& grow_to(size_t index) {
        if (index >= values.size()) values.resize(index + 1, Value(0));
        return values[index];
    }
};

}  // namespace beyond
