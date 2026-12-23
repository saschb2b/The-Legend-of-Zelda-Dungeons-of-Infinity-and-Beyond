// Texts of the scripts. A text never changes once it is made, so any number of values can share it.
//
//     Ref<Text> name = make_text("Link");
//     Value greeting = join("Hello ", *name);     a Text can stand wherever a std::string_view is expected
#pragma once

#include <cstdint>
#include <string_view>

#include "script/value.h"

namespace beyond {

struct Text : Counted {
    uint32_t size;             // bytes of UTF-8
    uint32_t character_count;  // the same as `size` in a text of plain letters, where the n-th character is the n-th byte
    mutable uint32_t name;     // its number as a name of a variable, 0 as long as nobody asked. For Names only

    int characters() const { return static_cast<int>(character_count); }
    bool is_plain() const { return size == character_count; }
    const char* data() const { return reinterpret_cast<const char*>(this + 1); }  // the bytes follow, with a 0 at the end
    std::string_view view() const { return {data(), size}; }
    operator std::string_view() const { return view(); }
};

Ref<Text> make_text(std::string_view text);
Ref<Text> join(std::string_view first, std::string_view second);

// An empty text that is always there.
const Text& empty_text();

}  // namespace beyond
