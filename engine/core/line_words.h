// The places where a line can end without a space. Also read by tools/measure.py.
#pragma once

#include <string_view>
#include <vector>

namespace beyond {

// Each row gives a kind, the kinds that can begin a new line after it, and its signs or inclusive ranges.
// First match wins. A mark is a whole {word} or {@button}. A space goes with the next word, never alone.
struct LineRule {
    char kind;
    std::string_view before;
    std::u32string_view signs;
};

constexpr LineRule kLineRules[] = {
    {'o', "", U"（「『【〈《"},
    {'c', "iopmws", U"、。，．・：；？！ー）」』】〉》々ゝゞヽヾぁぃぅぇぉっゃゅょゎゕゖァィゥェォッャュョヮヵヶㇰ-ㇿ゙゚"},
    {'p', "iopmws", U"がをはにへとのもでやかねよぞさな"},
    {'s', "", U" 　"},
    {'i', "iopmws", U"　-ヿ㐀-鿿가-힣豈-﫿𠀀-𲎯"},  // punctuation, kana, Han and Hangul
    {'m', "iomws", U"{"},

    {'f', "", U"\u00a0\u202f"},
    {'w', "iops", U""},  // Latin letters and numbers, including full-width digits
};

inline size_t line_space(std::string_view word) {
    if (word.substr(0, 3) == "　") return 3;
    return !word.empty() && word.front() == ' ' ? 1 : 0;
}

// Empty for text that only breaks at spaces. Otherwise each part starts at a possible line break and includes
// its leading space, if any. The parts refer to the caller's text. Pass a single paragraph.
std::vector<std::string_view> line_words(std::string_view text);

}  // namespace beyond
