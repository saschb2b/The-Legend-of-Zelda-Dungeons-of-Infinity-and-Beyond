#include "core/line_words.h"

#include "core/text.h"

namespace beyond {

namespace {

bool includes(std::u32string_view signs, uint32_t sign) {
    for (size_t i = 0; i < signs.size(); i++) {
        if (i + 2 < signs.size() && signs[i + 1] == '-') {
            if (sign >= signs[i] && sign <= signs[i + 2]) return true;
            i += 2;
        } else if (sign == signs[i]) return true;
    }
    return false;
}

uint32_t last(std::string_view word) {
    size_t i = word.size() - 1;
    while (i && continues_character(word[i])) i--;
    return read_character(word, i);
}

bool phrase(const std::vector<std::string_view>& words, size_t end) {
    if (line_space(words[end])) return true;
    const auto left = last(words[end - 1]);
    if (includes(kAfterPhrase, left)) return true;
    if (!includes(kHiragana, left)) return false;
    size_t at = 0;
    const auto right = read_character(words[end], at);
    if (!includes(kKanji, right)) return includes(kNextPhrase, right);
    if (includes(kHonorific, left)) return false;
    return !(end > 1 && includes(kJoinKanji, left) && includes(kKanji, last(words[end - 2])));
}

const LineRule& rule(uint32_t sign) {
    for (const LineRule& row : kLineRules) {
        if (includes(row.signs, sign)) return row;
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

size_t line_end(const std::vector<std::string_view>& words, size_t first, size_t half, size_t past) {
    if (past == words.size()) return past;
    // The measuring tools also see unlabelled text. A paragraph with Han alone can break at any permitted place.
    bool kana = false;
    for (const auto word : words) {
        for (size_t i = 0; i < word.size();) {
            const auto c = read_character(word, i);
            if (includes(kKana, c)) kana = true;
            if (!includes(kHangul, c)) continue;
            // Keep a Korean word whole even when the previous space is before half the line.
            for (size_t end = past; end > first; end--) {
                if (line_space(words[end])) return end;
            }
            return past;  // the word itself is longer than the line
        }
        if (kana) break;
    }
    // Leave three signs for the last line when possible, counting neither spaces nor the braces of a gold word.
    const auto signs = [](std::string_view word) {
        word.remove_prefix(line_space(word));
        return count_characters(word) - (!word.empty() && word.front() == '{' && word.find('}') != word.npos ? 2 : 0);
    };
    size_t tail = 0;
    for (size_t i = past; i < words.size() && tail < 3; i++) tail += signs(words[i]);
    while (tail < 3 && past > first + 1) tail += signs(words[--past]);
    if (!kana) return past;
    for (size_t end = past; end > first && end >= half; end--) {
        if (phrase(words, end)) return end;
    }
    return past;
}

std::vector<std::string_view> wrap_words(const std::vector<std::string_view>& words, double most, const std::function<double(std::string_view)>& width) {
    std::vector<std::string_view> lines;
    for (size_t first = 0; first < words.size();) {
        size_t past = first, half = words.size();
        double used = 0;
        const size_t gap = first ? line_space(words[first]) : 0;
        while (past < words.size()) {
            used += width(words[past].substr(past == first ? gap : 0));
            if (past > first && used > most) break;
            past++;
            if (used * 2 >= most && half == words.size()) half = past;
        }
        past = line_end(words, first, half, past);
        const char* begin = words[first].data() + gap;
        const auto end = words[past - 1];
        lines.emplace_back(begin, static_cast<size_t>(end.data() + end.size() - begin));
        first = past;
    }
    return lines;
}

}  // namespace beyond
