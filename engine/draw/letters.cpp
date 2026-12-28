#include "draw/letters.h"

#include <algorithm>
#include <charconv>

#include "core/text.h"

namespace beyond {

namespace {

std::string_view next_word(std::string_view& line) {
    line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
    const std::string_view word = line.substr(0, line.find(' '));
    line.remove_prefix(word.size());
    return word;
}

int next_number(std::string_view& line) {
    const std::string_view word = next_word(line);
    int number = 0;
    std::from_chars(word.data(), word.data() + word.size(), number);
    return number;
}

uint32_t next_letter(std::string_view& line) {
    size_t at = 0;
    return read_character(next_word(line), at);
}

// "sheet sFont_Blue sFont_Green": whether the lines from here on tell of this sprite
bool names(std::string_view line, std::string_view sprite) {
    for (std::string_view name = next_word(line); !name.empty(); name = next_word(line)) {
        if (name == sprite) return true;
    }
    return false;
}

}  // namespace

LetterSheet LetterSheet::read(std::string_view file, std::string_view sprite) {
    LetterSheet sheet;
    bool is_meant = false;
    while (!file.empty()) {
        std::string_view line = file.substr(0, file.find('\n'));
        file.remove_prefix(std::min(line.size() + 1, file.size()));
        const std::string_view kind = next_word(line);
        if (kind == "sheet") is_meant = names(line, sprite);
        if (!is_meant) continue;
        if (kind == "signs") {  // everything behind one space
            for (size_t at = 1; at < line.size();) sheet.letters.push_back(read_character(line, at));
        } else if (kind == "from") {
            constexpr int kLast = 0x10ffff;  // of all signs that there are
            const int first = std::max(next_number(line), 0), last = std::min(next_number(line), kLast);
            for (int letter = first; letter <= last; letter++) sheet.letters.push_back(static_cast<uint32_t>(letter));
        } else if (kind == "codes") {
            while (!line.empty()) sheet.letters.push_back(static_cast<uint32_t>(next_number(line)));
        } else if (kind == "marked") {
            Marked one;
            one.letter = next_letter(line);
            one.base = next_letter(line);
            one.mark = static_cast<uint32_t>(next_number(line));
            one.x = next_number(line);
            one.y = next_number(line);
            sheet.marked.push_back(one);
        }
    }
    return sheet;
}

}  // namespace beyond
