#include "system/touch_letters.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <string>

#include "core/reading_order.h"
#include "core/text.h"

namespace beyond {

namespace {

constexpr float kApart = 0.06f, kSpace = 0.26f;  // between two letters, and between two words

std::string_view cut(std::string_view& rest, char end) {
    const std::string_view part = rest.substr(0, rest.find(end));
    rest.remove_prefix(std::min(part.size() + 1, rest.size()));
    return part;
}

int number(std::string_view text) {
    int value = 0;
    std::from_chars(text.data(), text.data() + text.size(), value);
    return value;
}

}  // namespace

// "A 690 T-70 V-40": the letter, its width, and the letters behind it that come closer.
void TouchLetters::read(std::string_view file) {
    letters_.clear();
    while (!file.empty()) {
        std::string_view line = cut(file, '\n');
        if (line.empty() || line[0] == '#') continue;
        size_t at = 0;
        Letter letter;
        letter.character = read_character(cut(line, ' '), at);
        letter.width = number(cut(line, ' '));
        while (!line.empty()) {
            const std::string_view pair = cut(line, ' ');
            size_t end = 0;
            const uint32_t next = read_character(pair, end);
            letter.more.emplace_back(next, number(pair.substr(end)));
        }
        letters_.push_back(std::move(letter));
    }
    letters_.resize(std::min(letters_.size(), kInRow * std::size(kRows)));
}

const TouchLetters::Letter* TouchLetters::find(uint32_t character) const {
    const auto found = std::find_if(letters_.begin(), letters_.end(), [&](const Letter& one) { return one.character == character; });
    return found == letters_.end() ? nullptr : &*found;
}

TouchWord TouchLetters::write(std::string_view text, bool turkish) const {
    std::string capitals = to_capitals(text, turkish);
    if (right_to_left(capitals)) capitals = visual_line(capitals);
    TouchWord word;
    const Letter* before = nullptr;
    for (size_t at = 0; at < capitals.size();) {
        const uint32_t character = read_character(capitals, at), plain = plain_letter(character);
        if (character == ' ' || character == kFirmSpace || character == kNarrowSpace) {
            word.width += kSpace;
            before = nullptr;
            continue;
        }
        if (character == kSoftHyphen) continue;
        const Letter* const letter = find(character);
        if (!letter) return {};
        if (before) {
            for (const auto& [next, more] : before->more) word.width += next == plain ? static_cast<float>(more) / 1000 : 0;
        }
        const float width = static_cast<float>(letter->width) / 1000;
        word.letters.push_back({static_cast<int>(letter - letters_.data()), word.width + width / 2});
        word.width += width + kApart;
        before = find(plain);  // an accent changes nothing about that
    }
    return word;
}

}  // namespace beyond
