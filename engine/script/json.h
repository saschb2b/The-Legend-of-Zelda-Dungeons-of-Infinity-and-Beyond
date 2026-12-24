// JSON the way json_parse reads it and json_stringify writes it. docs/LIBRARY.md has the rules.
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "script/memory.h"
#include "script/text.h"

namespace beyond {

// Makes structs, arrays, texts, reals and bools of a text, and undefined of null. False if it is no JSON, then `error` says
// what is wrong. The arrays and structs of a long text stay packed until somebody looks into them (script/packed.h).
// If a name comes twice in the same struct, the first one counts.
bool read_json(Memory& memory, const Text& text, Value& value, std::string& error);

// The same for a text that takes too long to be read at once. The text has to stay where it is, with a 0 behind it.
class JsonReader {
public:
    JsonReader(Memory& memory, std::string_view text);
    ~JsonReader();

    // Reads so many characters more, and those of a value that they end in. False if there is nothing left to read.
    bool read(size_t characters);
    // To be asked when that is so. False with the reason if the text is no JSON.
    bool finish(Value& value, std::string& error);

private:
    class Work;
    std::unique_ptr<Work> work_;
};

// `pretty` puts every value on a line of its own. False if there are too many arrays and structs inside of each other, above all
// when one of them holds itself.
bool write_json(const Value& value, bool pretty, std::string& json);

}  // namespace beyond
