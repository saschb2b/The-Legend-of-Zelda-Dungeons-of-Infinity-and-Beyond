#include "core/reading_order.h"

#include <algorithm>
#include <vector>

#include "core/text.h"

namespace beyond {

bool right_to_left(std::string_view text) {
    // All 27 letters have the same first byte. Skip most lines without decoding them.
    for (size_t i = text.find('\xd7'); i != text.npos && i + 1 < text.size(); i = text.find('\xd7', i + 1)) {
        const auto second = static_cast<unsigned char>(text[i + 1]);
        if (second >= 0x90 && second <= 0xaa) return true;
    }
    return false;
}

namespace {

enum class Way { kRight, kLeft, kBetween };

struct Sign {
    uint32_t letter;
    Way way;
    bool gold;
    std::string_view button;
};

bool digit(uint32_t c) { return c >= '0' && c <= '9'; }

Way direction(uint32_t c) {
    if (c >= 0x5d0 && c <= 0x5ea) return Way::kRight;
    if (digit(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xc0 && c <= 0x17f && c != 0xd7 && c != 0xf7) ||
        (c >= 0x400 && c <= 0x4ff) || c >= 0x3000) return Way::kLeft;
    return Way::kBetween;
}

uint32_t mirror(uint32_t c) {
    constexpr std::string_view pairs = "()[]{}<>";
    const auto at = c < 128 ? pairs.find(static_cast<char>(c)) : pairs.npos;
    return at == pairs.npos ? c : static_cast<uint32_t>(pairs[at ^ 1]);
}

// Read the marks before finding the runs. In particular the @ and the name of a button are never a Latin word.
std::vector<Sign> signs(std::string_view line, bool marked) {
    std::vector<Sign> result;
    bool gold = false;
    for (size_t at = 0; at < line.size();) {
        const auto start = at;
        const uint32_t c = read_character(line, at);
        if (marked && c == '{') {
            const size_t end = line.find('}', at);
            if (end != line.npos) {
                if (line.substr(at, end - at).find('@') != line.npos) {
                    result.push_back({0, Way::kRight, false, line.substr(start, end - start + 1)});
                    at = end + 1;
                } else {
                    gold = true;
                }
                continue;
            }
        }
        if (marked && c == '}' && gold) {
            gold = false;
            continue;
        }
        result.push_back({c, direction(c), gold, {}});
    }
    return result;
}

// Keep Latin phrases, paths, key lists and measurements together. A leading sign belongs to a number,
// except for the hyphen that joins a Hebrew prefix to it. Parentheses around a Hebrew phrase turn too.
void directions(std::vector<Sign>& line) {
    std::vector<size_t> open;
    size_t last_hebrew = 0;
    for (size_t i = 0; i < line.size(); i++) {
        const auto c = line[i].letter;
        const auto before = i ? line[i - 1].letter : ' ';
        if (line[i].way == Way::kRight) last_hebrew = i + 1;
        if ((c == '+' || c == '-') && i + 1 < line.size() && digit(line[i + 1].letter) && direction(before) != Way::kRight)
            line[i].way = Way::kLeft;
        if ((c == '%' && digit(before)) || (c == '+' && (before == 'C' || before == '+'))) line[i].way = Way::kLeft;
        if (c == '(' || c == '[') open.push_back(i);
        if ((c == ')' || c == ']') && !open.empty() && line[open.back()].letter == mirror(c)) {
            line[open.back()].way = line[i].way = last_hebrew > open.back() ? Way::kRight : Way::kLeft;
            open.pop_back();
        }
    }

    // Neutral signs follow their neighbours when those agree, otherwise the paragraph.
    for (size_t i = 0; i < line.size();) {
        if (line[i].way != Way::kBetween) {
            i++;
            continue;
        }
        const size_t first = i;
        while (i < line.size() && line[i].way == Way::kBetween) i++;
        const bool left = first && i < line.size() && line[first - 1].way == Way::kLeft && line[i].way == Way::kLeft;
        for (size_t j = first; j < i; j++) line[j].way = left ? Way::kLeft : Way::kRight;
    }
}

void write(std::string& result, std::string_view text, bool marked) {
    if (!right_to_left(text)) {
        result += text;
        return;
    }
    auto line = signs(text, marked);
    directions(line);
    std::reverse(line.begin(), line.end());
    for (auto at = line.begin(); at != line.end();) {
        if (at->way == Way::kLeft) {
            const auto first = at;
            while (at != line.end() && at->way == Way::kLeft) ++at;
            std::reverse(first, at);
        } else {
            at->letter = mirror(at->letter);
            ++at;
        }
    }
    bool gold = false;
    for (const Sign& sign : line) {
        if (gold != sign.gold) result += sign.gold ? '{' : '}';
        gold = sign.gold;
        if (!sign.button.empty()) result += sign.button;
        else append_character(result, sign.letter);
    }
    if (gold) result += '}';
}

}  // namespace

std::string visual_line(std::string_view text, bool marked) {
    std::string result;
    result.reserve(text.size());
    while (!text.empty()) {
        const size_t end = text.find_first_of("\r\n");
        write(result, text.substr(0, end), marked);
        if (end == text.npos) break;
        result += text[end];
        text.remove_prefix(end + 1);
    }
    return result;
}

}  // namespace beyond
