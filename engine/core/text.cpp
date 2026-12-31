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
        continued += static_cast<size_t>(((bytes >> 7 & ~(bytes >> 6) & kLowest) * kLowest) >> 56);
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

std::string to_capitals(std::string_view text, bool turkish) {
    std::string capitals;
    for (size_t at = 0; at < text.size();) {
        uint32_t letter = read_character(text, at);
        if (turkish && letter == 'i') {
            letter = 0x130;
        } else if (letter == 0x451) {
            letter = 0x401;  // ё
        } else if ((letter >= 0x430 && letter <= 0x44f) || (letter >= 'a' && letter <= 'z') || (letter >= 0xE0 && letter <= 0xFE && letter != 0xF7)) {
            letter -= 0x20;
        } else if (letter == 0xDF) {  // the German sharp s
            capitals += 'S', letter = 'S';
        } else if (letter == 0xFF) {
            letter = 0x178;
        } else if (letter == 0x131) {
            letter = 'I';
        } else if (letter == 0x17F) {
            letter = 'S';
        } else if ((letter >= 0x139 && letter <= 0x148) || (letter >= 0x179 && letter <= 0x17E)) {
            letter -= letter % 2 == 0;  // in pairs, the capital first: here that has an odd number
        } else if ((letter >= 0x100 && letter <= 0x177 && letter != 0x130 && letter != 0x138 && letter != 0x149) || (letter >= 0x218 && letter <= 0x21B)) {
            letter -= letter % 2;
        }
        append_character(capitals, letter);
    }
    return capitals;
}

std::string unshifted(std::string_view text, bool turkish) {
    std::string typed;
    for (size_t at = 0; at < text.size();) {
        uint32_t letter = read_character(text, at);
        if (turkish && letter == 'I') letter = 0x131;
        else if (letter == 0x130) letter = 'i';
        else if (letter == 0x401) letter = 0x451;
        else if (letter == 0x11e || letter == 0x15e) letter++;
        else if ((letter >= 'A' && letter <= 'Z') || (letter >= 0xc0 && letter <= 0xde && letter != 0xd7) ||
                 (letter >= 0x410 && letter <= 0x42f)) letter += 0x20;
        append_character(typed, letter);
    }
    return typed;
}

uint32_t plain_letter(uint32_t character) {
    // From U+00C0 on, one for each: Latin-1 and Latin Extended-A
    constexpr std::string_view kLetters =
        "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"
        "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
        "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";
    constexpr uint32_t kFirst = 0xC0;
    if (character < 0x80) return character;
    if (character >= kFirst && character < kFirst + kLetters.size()) return static_cast<uint8_t>(kLetters[character - kFirst]);
    switch (character) {
        case 0xA0: case 0x202F: return ' ';
        case 0xA1: return '!';
        case 0xBF: return '?';
        case 0xAB: case 0xBB: case 0x201C: case 0x201D: case 0x201E: return '"';
        case 0x2018: case 0x2019: case 0x201A: case 0x2039: case 0x203A: return '\'';
        case 0x2013: case 0x2014: return '-';
        case 0x2026: return '.';
        case 0x218: return 'S';
        case 0x219: return 's';
        case 0x21A: return 'T';
        case 0x21B: return 't';
        case 0x1E9E: return 'S';
        default: return 0;
    }
}

}  // namespace beyond
