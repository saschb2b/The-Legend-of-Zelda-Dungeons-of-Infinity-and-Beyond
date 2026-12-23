#include "core/text.h"

#include <cstring>

namespace beyond {

// Eight bytes at a time, because a text can be a whole file of the game. A byte that continues a character begins with 10.
size_t count_characters(std::string_view text) {
    constexpr uint64_t kLowest = 0x0101010101010101;  // bit of each byte
    size_t continued = 0, at = 0;
    for (; at + 8 <= text.size(); at += 8) {
        uint64_t bytes;
        memcpy(&bytes, text.data() + at, sizeof bytes);
        continued += ((bytes >> 7 & ~(bytes >> 6) & kLowest) * kLowest) >> 56;
    }
    for (; at < text.size(); at++) continued += continues_character(text[at]);
    return text.size() - continued;
}

size_t find_character(std::string_view text, size_t index) {
    size_t at = 0;
    while (at < text.size() && index > 0) {
        at++;
        while (at < text.size() && continues_character(text[at])) at++;
        index--;
    }
    return at;
}

uint32_t read_character(std::string_view text, size_t& at) {
    if (at >= text.size()) return 0;
    const uint32_t first = static_cast<uint8_t>(text[at++]);
    const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
    if (more == 0) return first;
    uint32_t character = first & (0x3Fu >> more);
    for (int i = 0; i < more && at < text.size() && continues_character(text[at]); i++) {
        character = character << 6 | (static_cast<uint8_t>(text[at++]) & 0x3Fu);
    }
    return character;
}

void append_character(std::string& text, uint32_t character) {
    const auto add = [&](uint32_t byte) { text += static_cast<char>(byte); };
    if (character < 0x80) {
        add(character);
    } else if (character < 0x800) {
        add(0xC0 | character >> 6);
        add(0x80 | (character & 0x3F));
    } else if (character < 0x10000) {
        add(0xE0 | character >> 12);
        add(0x80 | (character >> 6 & 0x3F));
        add(0x80 | (character & 0x3F));
    } else {
        add(0xF0 | (character >> 18 & 7));
        add(0x80 | (character >> 12 & 0x3F));
        add(0x80 | (character >> 6 & 0x3F));
        add(0x80 | (character & 0x3F));
    }
}

}  // namespace beyond
