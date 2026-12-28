#include "core/line_words.h"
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
    return result();
}
