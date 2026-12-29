// The places where a line can end without a space. Also read by tools/measure.py.
#pragma once

#include <functional>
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

// The preferred breaks sit inside the set above. Read by measure.py as well.
constexpr std::u32string_view kAfterPhrase = U"、。，．！？）」』】〉》";
constexpr std::u32string_view kHonorific = U"おご";
constexpr std::u32string_view kJoinKanji = U"いきぎしちびみりえけげせねべめれ";
constexpr std::u32string_view kKanji = U"㐀-鿿豈-﫿𠀀-𲎯";
constexpr std::u32string_view kKana = U"ぁ-ゖァ-ヺ";
constexpr std::u32string_view kHangul = U"가-힣";
constexpr std::u32string_view kHiragana = U"ぁ-ゖ";
constexpr std::u32string_view kNextPhrase = U"ァ-ヺＡ-Ｚａ-ｚ０-９A-Za-z0-9À-ɏ（「『【〈《{";

inline size_t line_space(std::string_view word) {
    if (word.substr(0, 3) == "　") return 3;
    return !word.empty() && word.front() == ' ' ? 1 : 0;
}

// Empty for text that only breaks at spaces. Otherwise each part starts at a possible line break and includes
// its leading space, if any. The parts refer to the caller's text. Pass a single paragraph.
std::vector<std::string_view> line_words(std::string_view text);

// End of the line, given the first break that fills half the line and the last that fits.
size_t line_end(const std::vector<std::string_view>& words, size_t first, size_t half, size_t past);
std::vector<std::string_view> wrap_words(const std::vector<std::string_view>& words, double most, const std::function<double(std::string_view)>& width);

}  // namespace beyond
