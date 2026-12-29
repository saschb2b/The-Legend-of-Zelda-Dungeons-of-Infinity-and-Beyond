// Texts are UTF-8: a character takes one to four bytes, and plain letters take one.
// Damaged texts are no reason to stop: a byte that does not belong to a character counts as one of its own.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace beyond {

// Whether a byte continues the character before it.
inline bool continues_character(char byte) { return (static_cast<uint8_t>(byte) & 0xC0) == 0x80; }

size_t count_characters(std::string_view text);

// Where a character begins, counted from 0. The size of the text if it has fewer.
size_t find_character(std::string_view text, size_t index);

// The character that begins at a place, as its Unicode number, and moves the place behind it. 0 at the end.
uint32_t read_character(std::string_view text, size_t& at);

void append_character(std::string& text, uint32_t character);

// Spaces at which no line ends, as French wants them before ! and ?
constexpr uint32_t kFirmSpace = 0xA0, kNarrowSpace = 0x202F;

// Where a long word may break. Nobody sees it, and it takes no space.
constexpr uint32_t kSoftHyphen = 0xAD;

// What stands for a character where only those of ASCII can be shown: e for \u00e9, " for \u201c. The same if it is one of them, 0 if there is none.
uint32_t plain_letter(uint32_t character);

// The same in capitals, for all letters that our fonts have.
std::string to_capitals(std::string_view text, bool turkish = false);
// The letter printed on a key, typed without Shift.
std::string unshifted(std::string_view text, bool turkish);

}  // namespace beyond
