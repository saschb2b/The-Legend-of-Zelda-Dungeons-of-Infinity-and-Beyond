#include "core/line_words.h"

#include <string>

#include "core/text.h"
#include "tests/system_checks.h"

using namespace beyond;

int main() {
    using Parts = std::vector<std::string_view>;
    check(line_words("Été à Noël…").empty(), "a space is enough for Latin");
    check(line_words("行く。「行こう！」") == Parts{"行", "く。", "「行", "こ", "う！」"}, "punctuation and quotes");
    check(line_words("キーをギュッと") == Parts{"キー", "を", "ギュッ", "と"}, "long vowels and small kana");
    check(line_words("A12村１２３階") == Parts{"A12", "村", "１２３", "階"}, "Latin and numbers");
    check(line_words("赤い{石}を取る") == Parts{"赤", "い", "{石}を", "取", "る"}, "a particle belongs to its marked word");
    check(line_words("村の{the @action}で 開く") == Parts{"村", "の", "{the @action}で", " 開", "く"}, "a button and a real space");
    check(line_words("A村") == Parts{"A", "村"}, "only the last sign");
    check(line_words("門앞𠀀") == Parts{"門", "앞", "𠀀"}, "Hangul and supplementary Han");
    check(line_words("何？　村だ！") == Parts{"何？", "　村", "だ！"}, "a Japanese space travels with the following sign");
    check(line_space("　村") == 3 && line_space(" 村") == 1 && line_space("村") == 0, "bytes dropped at a break");
    const auto pixel = [](std::string_view word) {
        size_t at = 0;
        int width = 0;
        while (at < word.size()) width += read_character(word, at) == 0x3000 ? 6 : 12;
        return width;
    };
    check(wrap_words(line_words("道具を拾ったときにメッセージを表示します。"), 127, pixel) ==
              Parts{"道具を拾ったときに", "メッセージを", "表示します。"}, "help on an upright phone");
    check(wrap_words(line_words("反乱軍の村へようこそ！　悪さをしたら、サルラックの穴行きだぞ！"), 185, [](std::string_view word) {
              return 14 * static_cast<int>(count_characters(word)) - (line_space(word) ? 8 : 0);
          }) == Parts{"反乱軍の村へようこそ！", "悪さをしたら、サルラックの", "穴行きだぞ！"}, "the three lines of the guard");
    check(wrap_words(line_words("入手メッセージの表示を切り替える。"), 127, pixel) ==
              Parts{"入手メッセージの", "表示を切り替える。"}, "the kanji and katakana stay together");
    check(wrap_words(line_words("あいうえおかきくけこ"), 96, pixel) == Parts{"あいうえおかき", "くけこ"}, "leave at least three signs");
    for (const auto word : {"お守り", "ご用", "切り替え", "引き返す", "思い出", "持ち主"}) {
        const std::string text = std::string("話、") + word + "あいうえお";
        const auto rows = wrap_words(line_words(text), 48, pixel);
        check(rows.front() == "話、", word);
    }
    return result();
}
