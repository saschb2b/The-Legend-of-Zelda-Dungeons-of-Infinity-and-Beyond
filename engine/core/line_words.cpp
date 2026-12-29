#include "core/line_words.h"

#include "core/text.h"

namespace beyond {

namespace {

const LineRule& rule(uint32_t sign) {
    for (const LineRule& row : kLineRules) {
        const auto signs = row.signs;
        for (size_t i = 0; i < signs.size(); i++) {
            if (i + 2 < signs.size() && signs[i + 1] == '-') {
                if (sign >= signs[i] && sign <= signs[i + 2]) return row;
                i += 2;
            } else if (sign == signs[i]) return row;
        }
    }
    return kLineRules[std::size(kLineRules) - 1];
}

}  // namespace

std::vector<std::string_view> line_words(std::string_view text) {
    // All the scripts with these breaks begin at U+3000. No allocation for the other languages.
    size_t at = 0;
    bool found = false;
    while (at < text.size()) {
        if (static_cast<unsigned char>(text[at]) < 0xe3) {
            at++;
            continue;
        }
        const char kind = rule(read_character(text, at)).kind;
        found = kind == 'i' || kind == 'o' || kind == 'c' || kind == 'p';
        if (found) break;
    }
    if (!found) return {};
    std::vector<std::string_view> words;
    size_t start = 0;
    std::string_view before;
    for (at = 0; at < text.size();) {
        const size_t here = at;
        const LineRule& row = rule(read_character(text, at));
        if (before.find(row.kind) != before.npos) {
            words.push_back(text.substr(start, here - start));
            start = here;
        }
        if (row.kind == 'm') {
            const size_t close = text.find('}', at);
            if (close != text.npos) at = close + 1;
        }
        before = row.before;
    }
    words.push_back(text.substr(start));
    return words;
}

}  // namespace beyond
