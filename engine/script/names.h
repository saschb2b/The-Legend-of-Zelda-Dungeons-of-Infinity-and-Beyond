// The names of variables as numbers, because numbers are quick to compare and to find.
//
// Every name that the game file or a script uses gets a number the first time and keeps it. The variables that GameMaker
// itself gives to instances (script/variables.h) have the lowest numbers.
#pragma once

#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "script/text.h"

namespace beyond {

enum class Name : uint32_t {};
constexpr Name kNoName{0};

class Names {
public:
    Names();

    // The number of a name. A new name gets a new one.
    Name number(std::string_view text);
    Name number(const Text& text);  // quicker, because the text remembers it

    std::string_view text(Name name) const { return texts_[static_cast<uint32_t>(name)]->view(); }
    // The same as a text for scripts, made only once.
    const Ref<Text>& shared_text(Name name) const { return texts_[static_cast<uint32_t>(name)]; }

private:
    std::vector<Ref<Text>> texts_;
    std::unordered_map<std::string_view, Name> numbers_;  // the names lie in texts_
};

}  // namespace beyond
