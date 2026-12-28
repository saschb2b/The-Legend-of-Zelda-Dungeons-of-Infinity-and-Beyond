#include "script/text.h"

#include <cstdlib>
#include <cstring>
#include <new>

#include "core/text.h"

namespace beyond {

namespace {

char* bytes_of(Text& text) { return reinterpret_cast<char*>(&text + 1); }

Ref<Text> with_room(size_t size, size_t origin_size) {
    Text* text = new (malloc(sizeof(Text) + size + 1 + origin_size)) Text;
    text->size = static_cast<uint32_t>(size);
    text->name = 0;
    text->origin_size = static_cast<uint32_t>(origin_size);
    return Ref<Text>(text);
}

}  // namespace

Ref<Text> begin_text(size_t size, char*& bytes) {
    Ref<Text> text = with_room(size, 0);
    bytes = bytes_of(*text);
    return text;
}

void finish_text(Text& text) {
    bytes_of(text)[text.size] = 0;
    text.character_count = static_cast<uint32_t>(count_characters(text.view()));
}

Ref<Text> make_text(std::string_view text) { return join(text, {}); }

Ref<Text> make_text(std::string_view text, std::string_view origin) {
    Ref<Text> made = with_room(text.size(), origin.size());
    char* const bytes = bytes_of(*made);
    if (!text.empty()) memcpy(bytes, text.data(), text.size());
    if (!origin.empty()) memcpy(bytes + text.size() + 1, origin.data(), origin.size());
    finish_text(*made);
    return made;
}

Ref<Text> join(std::string_view first, std::string_view second) {
    char* bytes = nullptr;
    Ref<Text> text = begin_text(first.size() + second.size(), bytes);
    if (!first.empty()) memcpy(bytes, first.data(), first.size());
    if (!second.empty()) memcpy(bytes + first.size(), second.data(), second.size());
    finish_text(*text);
    return text;
}

const Text& empty_text() {
    static const Ref<Text> text = make_text({});
    return *text;
}

Value::Value(std::string_view text) : slot_(slot_of(make_text(text).let_go())) {}

}  // namespace beyond
