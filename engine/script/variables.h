// The variables that GameMaker itself gives to instances and scripts: `x`, `sprite_index`, `room_width` …
//
// One table has them all: the plain fields of InstanceFields, which scripts read and write without a call, and the variables
// that need a function, which the world and the library add (struct Variable in script/function.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "script/function.h"

namespace beyond {

// How a plain field looks to the scripts.
enum class Field : uint8_t {
    kNone,       // no plain field: only functions can read and write it
    kFloat,
    kWhole,      // an int
    kYesNo,      // a bool that reads as the number 1 or 0
    kColour,     // a uint32_t
    kReference,  // an int, the number of a reference
};

struct OwnVariable {
    std::string_view name;
    Field field = Field::kNone;
    bool can_write = false;       // scripts can write to the plain field directly
    uint8_t changed = 0;          // for Instances::note, when a script has written to it
    uint16_t offset = 0;          // of the field in InstanceFields
    uint16_t length = 0;          // for an array of ints like `alarm`, else 0
    Thing thing = Thing::kObject; // for a reference
    Value (*read)(Call&) = nullptr;
    void (*write)(Call&) = nullptr;
};

class OwnVariables {
public:
    explicit OwnVariables(Names& names);

    // Gives variables functions, or adds new ones that only have functions. Do it before the first script runs.
    void add(const Variable* table, size_t count);

    // nullptr if it is not one of GameMaker's own.
    const OwnVariable* find(Name name) const {
        const size_t number = static_cast<size_t>(name);
        return number < places_.size() && places_[number] != 0 ? &variables_[places_[number]] : nullptr;
    }

private:
    OwnVariable& make(std::string_view name);

    Names& names_;
    std::vector<OwnVariable> variables_;  // the first one is nobody
    std::vector<uint16_t> places_;        // by the number of the name, 0 for all others
};

// Reads and writes the plain field of an instance. Writing says so to the world.
Value read_field(const OwnVariable& variable, const InstanceFields& fields, int index = 0);
void write_field(const OwnVariable& variable, Instance& instance, Instances* instances, double number, int index = 0);

}  // namespace beyond
