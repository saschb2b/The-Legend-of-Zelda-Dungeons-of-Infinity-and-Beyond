#include "app/plain_text.h"

#include <algorithm>
#include <cstdint>

#include "core/text.h"

namespace beyond {

namespace {

constexpr size_t kNowhere = std::string_view::npos;

bool is_letter_or_digit(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || static_cast<uint8_t>(c) >= 128; }
bool begins(std::string_view text, std::string_view with) { return text.substr(0, with.size()) == with; }

std::string_view trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) text.remove_suffix(1);
    return text;
}

// A character in the letters that are there. Many have no counterpart, and then there is nothing.
void add_character(std::string& to, uint32_t character) {
    // From U+00C0 on, a letter for each.
    constexpr std::string_view kAccents = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    struct Other {
        uint32_t first, last;
        const char* text;
    };
    constexpr Other kOthers[] = {
        {0x09, 0x09, " "},      {0xA0, 0xA0, " "},      {0xAB, 0xAB, "\""},     {0xB7, 0xB7, "-"},      {0xBB, 0xBB, "\""},
        {0x2000, 0x200A, " "},  {0x2010, 0x2015, "-"},  {0x2018, 0x201B, "'"},  {0x201C, 0x201F, "\""}, {0x2022, 0x2022, "-"},
        {0x2026, 0x2026, "..."}, {0x202F, 0x202F, " "}, {0x2032, 0x2032, "'"},  {0x2033, 0x2033, "\""}, {0x2039, 0x203A, "'"},
        {0x2190, 0x2190, "<-"}, {0x2192, 0x2192, "->"}, {0x2212, 0x2212, "-"},
    };
    if (character >= ' ' && character <= '~') to += static_cast<char>(character);
    else if (character >= 0xC0 && character < 0xC0 + kAccents.size()) to += kAccents[character - 0xC0];
    for (const Other& other : kOthers) {
        if (character >= other.first && character <= other.last) to += other.text;
    }
}

void add_letters(std::string& to, std::string_view text) {
    for (size_t at = 0; at < text.size();) add_character(to, read_character(text, at));
}

// Where the bracket that begins `text` is closed, with those inside of it left out.
size_t find_end(std::string_view text, char open, char close) {
    int depth = 0;
    for (size_t at = 0; at < text.size(); at++) {
        if (text[at] == '\\') at++;
        else if (text[at] == open) depth++;
        else if (text[at] == close && --depth == 0) return at;
    }
    return kNowhere;
}

// The part of a line between signs that make it bold, slanted or crossed out: where they come again, or kNowhere if they are only letters.
size_t find_closing(std::string_view line, size_t begin, std::string_view signs) {
    const char sign = signs.front();
    const size_t inside = begin + signs.size();
    if (sign == '~' && signs.size() != 2) return kNowhere;
    if (inside >= line.size() || line[inside] == ' ' || (sign == '_' && begin > 0 && is_letter_or_digit(line[begin - 1]))) return kNowhere;
    for (size_t at = line.find(signs, inside + 1); at != kNowhere; at = line.find(signs, at + 1)) {
        const size_t after = at + signs.size();
        const bool longer = after < line.size() && line[after] == sign;
        const bool in_word = sign == '_' && after < line.size() && is_letter_or_digit(line[after]);
        if (line[at - 1] != ' ' && line[at - 1] != '\\' && !longer && !in_word) return at;
    }
    return kNowhere;
}

void add_line(std::string& to, std::string_view line);

// [text](address), [text][name] and the same with ! before it for a picture. Gives how much of the line that was, 0 if it is something else.
size_t add_link(std::string& to, std::string_view line) {
    const size_t mark = line.front() == '!' ? 1 : 0;
    if (line.size() <= mark || line[mark] != '[') return 0;
    const size_t text_end = find_end(line.substr(mark), '[', ']');
    if (text_end == kNowhere) return 0;
    const std::string_view rest = line.substr(mark + text_end + 1);
    const char open = rest.empty() ? 0 : rest.front();
    const size_t end = open == '(' ? find_end(rest, '(', ')') : open == '[' ? find_end(rest, '[', ']') : kNowhere;
    if (end == kNowhere) return 0;
    if (mark == 0) add_line(to, line.substr(1, text_end - 1));
    return mark + text_end + 1 + end + 1;
}

// <br>, <img …>, </a>, <https://…>. Gives how much of the line that was, 0 if it is only a sign.
size_t add_tag(std::string& to, std::string_view line) {
    const size_t end = line.find('>');
    if (end == kNowhere || line.size() < 3 || !(line[1] == '/' || line[1] == '!' || is_letter_or_digit(line[1]))) return 0;
    const std::string_view inside = line.substr(1, end - 1);
    if (begins(inside, "http://") || begins(inside, "https://")) add_letters(to, inside);
    else if (begins(inside, "br") || begins(inside, "/p") || begins(inside, "/t")) to += '\n';
    return end + 1;
}

// &amp; and the few others that people write. Gives how much of the line that was.
size_t add_entity(std::string& to, std::string_view line) {
    constexpr std::string_view kNames[][2] = {{"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&#39;", "'"}, {"&nbsp;", " "}};
    for (const auto& [name, letter] : kNames) {
        if (!begins(line, name)) continue;
        to += letter;
        return name.size();
    }
    return 0;
}

void add_line(std::string& to, std::string_view line) {
    constexpr std::string_view kEscaped = "\\`*_{}[]()#+-.!|~<>&\"'";
    constexpr size_t kLongest = 2000;  // nobody writes such lines, and looking for ends of brackets in them would take too long
    if (line.size() > kLongest) return add_letters(to, line);
    for (size_t at = 0; at < line.size();) {
        const std::string_view rest = line.substr(at);
        const char c = rest.front();
        size_t used = 0;
        if (c == '\\' && rest.size() > 1 && kEscaped.find(rest[1]) != kNowhere) {
            to += rest[1];
            used = 2;
        } else if (c == '[' || c == '!') {
            used = add_link(to, rest);
        } else if (c == '<') {
            used = add_tag(to, rest);
        } else if (c == '&') {
            used = add_entity(to, rest);
        } else if (c == '`' || c == '*' || c == '_' || c == '~') {
            const std::string_view signs = rest.substr(0, std::min(rest.find_first_not_of(c), rest.size()));
            const size_t end = c == '`' ? line.find(signs, at + signs.size()) : find_closing(line, at, signs);
            if (end != kNowhere) {
                const std::string_view inside = line.substr(at + signs.size(), end - at - signs.size());
                if (c == '`') add_letters(to, inside);
                else add_line(to, inside);
                used = end + signs.size() - at;
            } else {
                to += signs;
                used = signs.size();
            }
        }
        if (used == 0) add_character(to, read_character(rest, used));
        at += used;
    }
}

// ---, ===, | --- | --- |: lines that only draw something.
bool only_draws(std::string_view line) { return line.size() > 2 && line.find_first_not_of("-=_*|: ") == kNowhere; }

std::string_view sign_of_heading(bool small) { return small ? "### " : "## "; }

// <h2 align="center"> and <summary> begin a heading, too. Everything else of a tag goes away later.
std::string_view sign_of_tag(std::string_view line) {
    if (begins(line, "<summary")) return sign_of_heading(true);
    if (begins(line, "<h") && line.size() > 2 && line[2] >= '1' && line[2] <= '6') return sign_of_heading(line[2] > '2');
    return {};
}

// Takes the signs off that make a line a heading, a quote or a part of a list. `sign` becomes the one that stays, or nothing.
std::string_view without_signs(std::string_view line, std::string_view& sign) {
    sign = sign_of_tag(line);
    for (;;) {
        const size_t before = line.size(), hashes = std::min(line.find_first_not_of('#'), line.size());
        const size_t digits = std::min(line.find_first_not_of("0123456789"), line.size());
        if (begins(line, ">")) {
            line.remove_prefix(1);
        } else if (hashes > 0 && hashes <= 6 && (hashes == line.size() || line[hashes] == ' ')) {
            line.remove_prefix(hashes);
            while (!line.empty() && line.back() == '#') line.remove_suffix(1);
            sign = sign_of_heading(hashes > 2);
        } else if (begins(line, "- ") || begins(line, "* ") || begins(line, "+ ") || begins(line, "\u2022 ")) {
            line.remove_prefix(line.find(' '));
            sign = "- ";
        } else if (digits > 0 && digits < 4 && (begins(line.substr(digits), ". ") || begins(line.substr(digits), ") "))) {
            line.remove_prefix(digits + 1);
            sign = "- ";
        } else if (begins(line, "[ ] ") || begins(line, "[x] ") || begins(line, "[X] ")) {
            line.remove_prefix(3);
        }
        line = trim(line);
        if (line.size() == before) return line;
    }
}

std::string without_comments(std::string_view text) {
    std::string result;
    for (;;) {
        const size_t begin = text.find("<!--");
        result += text.substr(0, begin);
        if (begin == kNowhere) return result;
        const size_t end = text.find("-->", begin);
        if (end == kNowhere) return result;
        text.remove_prefix(end + 3);
    }
}

// Puts lines behind the text, without spaces that nobody sees.
void add_tidy(std::string& to, std::string_view lines) {
    while (!lines.empty()) {
        const std::string_view line = lines.substr(0, lines.find('\n'));
        lines.remove_prefix(std::min(line.size() + 1, lines.size()));
        const size_t begin = to.size();
        for (const char c : line) {
            if (c != ' ' || (to.size() > begin && to.back() != ' ')) to += c;
        }
        if (to.size() > begin && to.back() == ' ') to.pop_back();
        if (to.size() > begin) to += '\n';
    }
}

}  // namespace

std::string plain_text(std::string_view markdown) {
    const std::string text = without_comments(markdown);
    std::string result, plain;
    bool in_code = false, gap = false;
    for (std::string_view rest = text; !rest.empty();) {
        const std::string_view whole = rest.substr(0, rest.find('\n')), line = trim(whole);
        rest.remove_prefix(std::min(whole.size() + 1, rest.size()));
        if (begins(line, "```") || begins(line, "~~~")) {
            in_code = !in_code;
            continue;
        }
        gap = gap || line.empty();
        if (only_draws(line) && !in_code) continue;
        plain.clear();
        std::string_view sign;
        if (in_code) add_letters(plain, line);
        else add_line(plain, without_signs(line, sign));
        const size_t before = result.size();
        add_tidy(result, plain);
        if (result.size() == before) continue;
        result.insert(before, sign);
        if (gap && before > 0) result.insert(before, 1, '\n');
        gap = false;
    }
    if (!result.empty()) result.pop_back();
    return result;
}

}  // namespace beyond
