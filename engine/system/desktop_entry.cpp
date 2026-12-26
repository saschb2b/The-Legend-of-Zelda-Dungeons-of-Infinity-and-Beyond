#include "system/desktop_entry.h"

#include <algorithm>

#include "core/text.h"

namespace beyond {

namespace {

// What stands for a letter that has no place in a line, behind a backslash.
constexpr std::string_view kMeant = " \n\t\r\\", kNames = "sntr\\";
// What needs a backslash between the quotes of a command.
constexpr std::string_view kInQuotes = "\"`$\\";

std::string_view without_spaces(std::string_view text) {
    const size_t begin = std::min(text.find_first_not_of(" \t\r"), text.size());
    return text.substr(begin, text.find_last_not_of(" \t\r") + 1 - begin);
}

std::string escaped(std::string_view text) {
    std::string result;
    for (size_t i = 0; i < text.size(); i++) {
        const size_t which = kMeant.find(text[i]);
        const bool can_stay = which == kMeant.npos || (text[i] == ' ' && i > 0 && i + 1 < text.size());  // nobody reads spaces around a value
        if (!can_stay) result += '\\';
        result += can_stay ? text[i] : kNames[which];
    }
    return result;
}

std::string meant_by(std::string_view text) {
    std::string result;
    for (size_t i = 0; i < text.size(); i++) {
        const size_t which = text[i] == '\\' && i + 1 < text.size() ? kNames.find(text[i + 1]) : kNames.npos;
        result += which == kNames.npos ? text[i] : kMeant[which];
        if (which != kNames.npos) i++;
    }
    return result;
}

bool is_text(std::string_view text) {
    std::string again;
    for (size_t at = 0; at < text.size();) append_character(again, read_character(text, at));
    return again == text;
}

}  // namespace

DesktopEntry::Place DesktopEntry::find(std::string_view key) const {
    const std::string_view text = text_;
    bool is_ours = false;
    size_t end = 0;
    for (size_t at = 0; at < text.size(); at = end + 1) {
        end = std::min(text.find('\n', at), text.size());
        const std::string_view line = text.substr(at, end - at);
        if (!line.empty() && line[0] == '[') {
            if (is_ours) return {at, at, false};
            is_ours = without_spaces(line) == "[Desktop Entry]";
        }
        const size_t equals = line.find('=');
        if (is_ours && equals != line.npos && without_spaces(line.substr(0, equals)) == key) return {at + equals + 1, end, true};
    }
    return {text.size(), text.size(), false};
}

std::string DesktopEntry::get(std::string_view key) const {
    const Place place = find(key);
    return place.found ? meant_by(without_spaces(std::string_view(text_).substr(place.begin, place.end - place.begin))) : std::string();
}

void DesktopEntry::set(std::string_view key, std::string_view value) {
    const Place place = find(key);
    std::string line = escaped(value);
    if (!place.found) {
        line = std::string(key) + "=" + line + "\n";
        if (place.begin > 0 && text_[place.begin - 1] != '\n') line = "\n" + line;
    }
    text_.replace(place.begin, place.end - place.begin, line);
}

std::vector<std::string> DesktopEntry::command() const {
    const std::string text = get("Exec");
    std::vector<std::string> words;
    bool in_word = false;
    char quote = 0;
    for (size_t i = 0; i < text.size(); i++) {
        const char letter = text[i], next = i + 1 < text.size() ? text[i + 1] : '\0';
        if (quote == 0 && (letter == ' ' || letter == '\t' || letter == '\n')) {
            in_word = false;
            continue;
        }
        if (!std::exchange(in_word, true)) words.emplace_back();
        const bool is_escape = letter == '\\' && next != 0 && (quote == 0 || (quote == '"' && kInQuotes.find(next) != kInQuotes.npos));
        if (is_escape || (letter == '%' && next == '%')) words.back() += text[++i];
        else if (letter == quote) quote = 0;
        else if (quote == 0 && (letter == '"' || letter == '\'')) quote = letter;
        else words.back() += letter;
    }
    return words;
}

void DesktopEntry::start(std::string_view program) {
    std::string word = "\"";
    for (const char letter : program) {
        if (kInQuotes.find(letter) != kInQuotes.npos) word += '\\';
        word += letter;
    }
    set("Exec", word + '"');
    set("TryExec", program);
}

// Neither GNOME nor KDE start a file with a "%" in its path, although there is a way to write it. "=" is forbidden there.
bool DesktopEntry::can_start(std::string_view program) {
    const auto is_wrong = [](char letter) { return static_cast<unsigned char>(letter) < ' ' || letter == '\x7f' || letter == '%' || letter == '='; };
    return !program.empty() && program[0] == '/' && std::none_of(program.begin(), program.end(), is_wrong) && is_text(program);
}

}  // namespace beyond
