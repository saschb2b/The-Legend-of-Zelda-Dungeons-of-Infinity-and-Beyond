// Functions as values, bound to a struct or an instance or not. Library functions run them with Call::run.
#pragma once

#include "script/memory.h"

namespace beyond {

struct Method : Container {
    Method(Memory& the_memory, const Value& the_self, int the_function)
        : Container(Kind::kMethod, the_memory), self(the_self), function(the_function) {}

    Value self;    // undefined: runs with the struct that it is called on
    int function;  // its number as in script/scripts.h
};

}  // namespace beyond
