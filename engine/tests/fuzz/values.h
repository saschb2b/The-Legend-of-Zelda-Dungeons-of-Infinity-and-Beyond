// Looks into values of the scripts, also into those that are still packed.
#pragma once

#include "script/array.h"
#include "script/memory.h"
#include "script/struct.h"
#include "script/text.h"
#include "script/value.h"
#include "tests/fuzz/input.h"

namespace beyond {

// So many of them at `most`. The sum only keeps the compiler from leaving all of it out.
inline size_t look_at(const Value& value, size_t& most) {
    if (most == 0) return 0;
    most--;
    size_t sum = static_cast<size_t>(value.kind());
    if (const Text* const text = value.text()) {
        for (const char letter : text->view()) sum += static_cast<uint8_t>(letter);
    } else if (const Array* const array = value.array()) {
        for (const Value& one : array->values) sum += look_at(one, most);
    } else if (const Struct* const structure = value.structure()) {
        for (size_t place = 0; place < structure->size(); place++) sum += structure->name(place).size() + look_at(structure->values[place], most);
    }
    return sum;
}

}  // namespace beyond
