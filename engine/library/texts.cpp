// Texts. Characters count from 1, and only plain letters from A to Z have a large and a small form.
#include <algorithm>
#include <string>

#include "core/base64.h"
#include "core/format.h"
#include "core/text.h"
#include "library/engine.h"
#include "library/hash.h"
#include "library/library.h"
#include "script/convert.h"
#include "system/platform.h"

namespace beyond {

namespace {

// Where a character begins, counted from 0. The end of the text if it has fewer.
size_t place_of(const Text& text, int character) {
    const size_t index = static_cast<size_t>(std::max(character, 0));
    return text.is_plain() ? std::min(index, size_t{text.size}) : find_character(text, index);
}
// The other way round: the number of the character at a place, counted from 1. 0 if nothing was found.
int number_of(const Text& text, size_t place) {
    if (place == std::string_view::npos) return 0;
    return static_cast<int>(text.is_plain() ? place : count_characters(text.view().substr(0, place))) + 1;
}

void append(std::string& text, const Value& value) {
    if (const Text* part = value.text()) text += part->view();
    else text += to_text(value);
}

Value string_length(Call& call) { return call.text(0).characters(); }
Value string_byte_length(Call& call) { return call.text(0).size; }

// --- Single characters -----------------------------------------------------------------------------------------------

// A place before the first character counts as the first.
Value string_char_at(Call& call) {
    const Text& text = call.text(0);
    const int number = std::max(call.whole(1), 1);
    const size_t begin = place_of(text, number - 1);
    size_t end = begin;
    read_character(text, end);
    return text.view().substr(begin, end - begin);
}
Value string_ord_at(Call& call) {
    const Text& text = call.text(0);
    size_t place = place_of(text, std::max(call.whole(1), 1) - 1);
    return read_character(text, place);
}
Value string_byte_at(Call& call) {
    const Text& text = call.text(0);
    const size_t place = static_cast<size_t>(std::max(call.whole(1), 1) - 1);
    return place < text.size ? static_cast<uint8_t>(text.data()[place]) : 0;
}
Value ord(Call& call) {
    size_t place = 0;
    return read_character(call.text(0), place);
}
Value chr(Call& call) {
    std::string text;
    if (const int character = call.whole(0); character > 0) append_character(text, static_cast<uint32_t>(character));
    return text;
}

// --- Parts -----------------------------------------------------------------------------------------------------------

Value string_copy(Call& call) {
    const Text& text = call.text(0);
    const int first = std::max(call.whole(1), 1) - 1, count = std::max(call.whole(2), 0);
    const size_t begin = place_of(text, first), end = place_of(text, static_cast<int>(std::min<int64_t>(int64_t{first} + count, INT32_MAX)));
    return text.view().substr(begin, end - begin);
}

// Here a place below 0 counts from the end, and a count below 0 goes backwards from the place.
Value string_delete(Call& call) {
    const Text& text = call.text(0);
    int64_t first = call.whole(1), count = call.whole(2);
    if (first < 0) first += text.characters() + 1;
    first = std::max<int64_t>(first, 1) - 1;
    if (count < 0) first += count + 1, count = -count;
    if (first < 0) count += first, first = 0;
    const int64_t last = std::min<int64_t>(first + std::max<int64_t>(count, 0), text.characters());
    std::string rest(text.view().substr(0, place_of(text, static_cast<int>(std::min<int64_t>(first, INT32_MAX)))));
    return rest.append(text.view().substr(place_of(text, static_cast<int>(std::max(first, last)))));
}

Value string_insert(Call& call) {
    const Text& text = call.text(1);
    std::string longer(text.view());
    return longer.insert(place_of(text, std::max(call.whole(2), 1) - 1), call.text(0).view());
}

Value string_repeat(Call& call) {
    const Text& text = call.text(0);
    const int count = std::max(call.whole(1), 0);
    if (int64_t{count} * text.size > INT32_MAX) return call.fail("%d times is too long", count);
    std::string repeated;
    repeated.reserve(static_cast<size_t>(count) * text.size);
    for (int i = 0; i < count; i++) repeated += text.view();
    return repeated;
}

Value string_trim(Call& call) {
    constexpr const char* kSpaces = " \t\n\v\f\r";
    const std::string_view text = call.text(0);
    const size_t first = text.find_first_not_of(kSpaces);
    return first == text.npos ? "" : text.substr(first, text.find_last_not_of(kSpaces) + 1 - first);
}

bool is_digit(char letter) { return letter >= '0' && letter <= '9'; }
bool is_letter(char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z'); }
bool is_either(char letter) { return is_digit(letter) || is_letter(letter); }

template <bool (*kKeeps)(char)>
Value string_only(Call& call) {
    std::string kept;
    for (const char letter : call.text(0).view()) {
        if (kKeeps(letter)) kept += letter;
    }
    return kept;
}

// The letters from kFirst on change to the other case.
template <char kFirst>
Value string_change_case(Call& call) {
    std::string changed(call.text(0).view());
    for (char& letter : changed) {
        if (letter >= kFirst && letter < kFirst + 26) letter = static_cast<char>(letter ^ ('a' ^ 'A'));
    }
    return changed;
}

// --- Searching -------------------------------------------------------------------------------------------------------

Value string_pos(Call& call) { return number_of(call.text(1), call.text(1).view().find(call.text(0))); }
Value string_pos_ext(Call& call) { return number_of(call.text(1), call.text(1).view().find(call.text(0), place_of(call.text(1), call.whole(2) - 1))); }
Value string_last_pos(Call& call) { return number_of(call.text(1), call.text(1).view().rfind(call.text(0))); }

// Calls `visit` with each place where a part begins. It says whether to go on.
template <typename Visit>
void find_each(std::string_view part, std::string_view text, Visit&& visit) {
    if (part.empty()) return;
    for (size_t place = text.find(part); place != text.npos && visit(place); place = text.find(part, place + part.size())) {}
}

Value string_count(Call& call) {
    if (call.text(0).size == 0) return call.text(1).characters();
    int count = 0;
    find_each(call.text(0), call.text(1), [&count](size_t) { return ++count > 0; });
    return count;
}

template <bool kAll>
Value string_replace(Call& call) {
    const std::string_view text = call.text(0), old = call.text(1), new_part = call.text(2);
    std::string changed;
    size_t done = 0;
    find_each(old, text, [&](size_t place) {
        changed += text.substr(done, place - done), changed += new_part;
        done = place + old.size();
        return kAll;
    });
    if (done == 0) return call[0];
    return changed.append(text.substr(done));
}

Value string_starts_with(Call& call) { return call.text(0).view().substr(0, call.text(1).size) == call.text(1).view(); }
Value string_ends_with(Call& call) {
    const std::string_view text = call.text(0), end = call.text(1);
    return text.size() >= end.size() && text.substr(text.size() - end.size()) == end;
}

// --- Taking apart and joining ----------------------------------------------------------------------------------------

// string_split(text, delimiter, remove_empty, max_splits). An empty part that is removed does not count as a split.
Value split(Call& call, const std::vector<std::string_view>& delimiters) {
    std::string_view text = call.text(0);
    const bool removes_empty = call.yes(2, false);
    int left = call.whole(3, INT32_MAX);
    Ref<Array> parts = call.memory().make_array();
    const auto add = [&](std::string_view part) {
        if (part.empty() && removes_empty) return;
        parts->values.push_back(part);
        left--;
    };
    while (left > 0) {
        size_t place = text.npos, size = 0;  // of the first delimiter in the rest
        for (const std::string_view delimiter : delimiters) {
            const size_t found = delimiter.empty() ? text.npos : text.find(delimiter);
            if (found < place) place = found, size = delimiter.size();
        }
        if (place == text.npos) break;
        add(text.substr(0, place));
        text.remove_prefix(place + size);
    }
    add(text);
    return parts;
}
Value string_split(Call& call) { return split(call, {call.text(1)}); }
Value string_split_ext(Call& call) {
    const Array* array = call.array(1);
    if (!array) return {};
    std::vector<std::string_view> delimiters;
    for (const Value& value : array->values) {
        if (const Text* text = value.text()) delimiters.push_back(*text);
    }
    return split(call, delimiters);
}

Value string_concat(Call& call) {
    std::string joined;
    for (int i = 0; i < call.count(); i++) append(joined, call[i]);
    return joined;
}
Value string_join(Call& call) {
    std::string joined;
    for (int i = 1; i < call.count(); i++) {
        if (i > 1) joined += call.text(0).view();
        append(joined, call[i]);
    }
    return joined;
}
Value string_join_ext(Call& call) {
    const Array* array = call.array(1);
    if (!array) return {};
    const Stretch part = call.stretch(2, array->values.size());
    std::string joined;
    for (int n = 0; n < part.count; n++) {
        if (n > 0) joined += call.text(0).view();
        append(joined, array->values[part.place(n)]);
    }
    return joined;
}

// --- Other forms -----------------------------------------------------------------------------------------------------

Value string_format(Call& call) { return fixed_text(call.real(0), call.whole(1), call.whole(2)); }

Bytes bytes_of(const Text& text) { return {reinterpret_cast<const uint8_t*>(text.data()), text.size}; }
Value base64_encode(Call& call) { return to_base64(bytes_of(call.text(0))); }
Value md5_string_utf8(Call& call) { return md5(bytes_of(call.text(0))); }
Value sha1_string_utf8(Call& call) { return sha1(bytes_of(call.text(0))); }

Value show_debug_message(Call& call) {
    std::string line;
    append(line, call[0]);
    if (!call.engine().options.benchmark) print_line(line);  // there the standard output is only for its result
    return {};
}

const Function text_functions[] = {
    {"string_length", 1, 1, string_length},
    {"string_byte_length", 1, 1, string_byte_length},
    {"string_char_at", 2, 2, string_char_at},
    {"string_ord_at", 2, 2, string_ord_at},
    {"string_byte_at", 2, 2, string_byte_at},
    {"ord", 1, 1, ord},
    {"chr", 1, 1, chr},
    {"string_copy", 3, 3, string_copy},
    {"string_delete", 3, 3, string_delete},
    {"string_insert", 3, 3, string_insert},
    {"string_repeat", 2, 2, string_repeat},
    {"string_trim", 1, 1, string_trim},
    {"string_digits", 1, 1, string_only<is_digit>},
    {"string_letters", 1, 1, string_only<is_letter>},
    {"string_lettersdigits", 1, 1, string_only<is_either>},
    {"string_lower", 1, 1, string_change_case<'A'>},
    {"string_upper", 1, 1, string_change_case<'a'>},
    {"string_pos", 2, 2, string_pos},
    {"string_pos_ext", 3, 3, string_pos_ext},
    {"string_last_pos", 2, 2, string_last_pos},
    {"string_count", 2, 2, string_count},
    {"string_replace", 3, 3, string_replace<false>},
    {"string_replace_all", 3, 3, string_replace<true>},
    {"string_starts_with", 2, 2, string_starts_with},
    {"string_ends_with", 2, 2, string_ends_with},
    {"string_split", 2, 4, string_split},
    {"string_split_ext", 2, 4, string_split_ext},
    {"string_concat", 0, kAnyNumber, string_concat},
    {"string_join", 1, kAnyNumber, string_join},
    {"string_join_ext", 2, 4, string_join_ext},
    {"string_format", 3, 3, string_format},
    {"base64_encode", 1, 1, base64_encode},
    {"md5_string_utf8", 1, 1, md5_string_utf8},
    {"sha1_string_utf8", 1, 1, sha1_string_utf8},
    {"show_debug_message", 1, 1, show_debug_message},
};

}  // namespace

void add_text_functions(Scripts& scripts) { scripts.add(text_functions); }

}  // namespace beyond
