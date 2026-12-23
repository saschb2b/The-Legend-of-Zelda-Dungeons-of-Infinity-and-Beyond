#include "script/text.h"

#include <cstdlib>
#include <cstring>
#include <new>

#include "core/text.h"

namespace beyond {

namespace {

// An uncounted text with room for its bytes, which the caller fills.
Text* allocate(size_t size) {
    Text* text = new (malloc(sizeof(Text) + size + 1)) Text;
    text->size = static_cast<uint32_t>(size);
    text->name = 0;
    return text;
}

Ref<Text> finish(Text* text) {
    char* bytes = reinterpret_cast<char*>(text + 1);
    bytes[text->size] = 0;
    text->character_count = static_cast<uint32_t>(count_characters(text->view()));
    return Ref<Text>(text);
}

}  // namespace

Ref<Text> make_text(std::string_view text) { return join(text, {}); }

Ref<Text> join(std::string_view first, std::string_view second) {
    Text* text = allocate(first.size() + second.size());
    char* bytes = reinterpret_cast<char*>(text + 1);
    if (!first.empty()) memcpy(bytes, first.data(), first.size());
    if (!second.empty()) memcpy(bytes + first.size(), second.data(), second.size());
    return finish(text);
}

const Text& empty_text() {
    static const Ref<Text> text = make_text({});
    return *text;
}

Value::Value(std::string_view text) : slot_(slot_of(make_text(text).let_go())) {}

}  // namespace beyond
