// JSON the way json_parse reads it and json_stringify writes it. docs/LIBRARY.md has the rules.
#pragma once

#include <string>

#include "script/memory.h"
#include "script/text.h"

namespace beyond {

// Makes structs, arrays, texts, reals and bools of a text, and undefined of null. False if it is no JSON, then `error` says
// what is wrong. The arrays and structs of a long text stay packed until somebody looks into them (script/packed.h).
// If a name comes twice in the same struct, the first one counts.
bool read_json(Memory& memory, const Text& text, Value& value, std::string& error);

// `pretty` puts every value on a line of its own. False if there are too many arrays and structs inside of each other, above all
// when one of them holds itself.
bool write_json(const Value& value, bool pretty, std::string& json);

}  // namespace beyond
