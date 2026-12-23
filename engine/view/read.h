// Looks into the variables that the game's scripts keep. What is not there, or something else than expected, is no error.
#pragma once

#include <string_view>

#include "data/game.h"
#include "script/array.h"
#include "script/convert.h"
#include "script/struct.h"

namespace beyond {

inline double read_number(const Value* value, double otherwise) {
    double number = otherwise;
    return value && to_real(*value, number) ? number : otherwise;
}
inline int read_whole(const Value* value, int otherwise) { return cut_to_int32(read_number(value, otherwise)); }

inline const Value* read_member(const Value* owner, Name name) {
    Struct* const structure = owner ? owner->structure() : nullptr;
    return structure ? structure->find(name) : nullptr;
}

inline int read_length(const Value* list) {
    const Array* const array = list ? list->array() : nullptr;
    return array ? static_cast<int>(array->values.size()) : 0;
}
inline const Value* read_item(const Value* list, int place) {
    return place >= 0 && place < read_length(list) ? &list->array()->values[static_cast<size_t>(place)] : nullptr;
}

// The number of an object, -1 if the game has none of this name.
inline int find_object(const Game& game, std::string_view name) {
    for (size_t object = 0; object < game.objects.size(); object++) {
        if (game.objects[object].name == name) return static_cast<int>(object);
    }
    return -1;
}

}  // namespace beyond
