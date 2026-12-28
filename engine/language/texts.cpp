#include "language/texts.h"

#include <algorithm>
#include <unordered_map>

#include "core/text.h"
#include "language/po_file.h"

namespace beyond {

namespace {

constexpr int kCount = 0;  // the name "count" is always the first

// Reads the marks of a text as translators write it: *word*, {value}, {@button} or {the @button}, \ before a sign that is only a sign, and \- where a long word may break.
// Gives what is wrong, or nothing.
std::string read_phrase(std::string_view from, Texts::Phrase& phrase) {
    bool stands_out = false;
    for (size_t at = 0; at < from.size(); at++) {
        const char sign = from[at];
        if (from.substr(at, 2) == "\\-") {
            append_character(phrase.text, kSoftHyphen);
            at++;
        } else if (sign == '\\' && at + 1 < from.size() && std::string_view("*{}\\").find(from[at + 1]) != std::string_view::npos) {
            phrase.text += from[++at];
        } else if (sign == '*') {
            phrase.text += stands_out ? '}' : '{';
            stands_out = !stands_out;
        } else if (sign == '{') {
            const size_t end = from.find('}', at);
            if (end == std::string_view::npos) return "a { without its }";
            const std::string_view name = from.substr(at + 1, end - at - 1);
            if (name.find('@') != std::string_view::npos) {
                phrase.text.append(from.substr(at, end + 1 - at));
            } else {
                const int value = Texts::find_value(name);
                if (value < 0) return "there is no value {" + std::string(name) + "}";
                phrase.gaps.push_back({phrase.text.size(), value});
            }
            at = end;
        } else {
            phrase.text += sign;
        }
    }
    return stands_out ? "a * without its counterpart" : "";
}

std::vector<Texts::Phrase> read_english(int number) {
    const EnglishText& text = kEnglish.texts[number];
    std::vector<Texts::Phrase> forms;
    for (const char* const form : {text.one, text.many}) {
        if (form) read_phrase(form, forms.emplace_back());
    }
    return forms;
}

// {count} picks the form, so a text with several of them may always say it.
bool has_value(const std::vector<Texts::Phrase>& forms, int value) {
    if (value == kCount && forms.size() > 1) return true;
    return std::any_of(forms.begin(), forms.end(), [value](const Texts::Phrase& form) {
        return std::any_of(form.gaps.begin(), form.gaps.end(), [value](const Texts::Phrase::Gap& gap) { return gap.value == value; });
    });
}

// `value` says what comes into a gap.
template <typename Value>
std::string fill(const Texts::Phrase& phrase, const Value& value) {
    std::string text;
    size_t at = 0;
    for (const Texts::Phrase::Gap& gap : phrase.gaps) {
        text.append(phrase.text, at, gap.at - at);
        text += value(gap.value);
        at = gap.at;
    }
    return text.append(phrase.text, at, std::string::npos);
}

template <typename Given>
auto one_of(const Given& given) {
    return [&given](int value) {
        for (const auto& one : given) {
            if (one.name == value) return std::string_view(one.text);
        }
        return std::string_view();
    };
}

}  // namespace

Texts::Texts() { speak_english(); }

void Texts::speak_english() {
    language_ = "en";
    rule_ = {};
    entries_.resize(static_cast<size_t>(kEnglish.count));
    for (int number = 0; number < kEnglish.count; number++) entries_[static_cast<size_t>(number)] = {read_english(number), true};
}

std::vector<std::string> Texts::speak(std::string_view language, std::string_view text) {
    std::vector<std::string> troubles;
    const PoFile file = PoFile::read(text, troubles);
    speak_english();
    language_ = language;
    const std::string_view plural = file.field("Plural-Forms");
    if (!plural.empty() && !rule_.read(plural)) troubles.push_back("Plural-Forms cannot be read: " + std::string(plural));
    std::unordered_map<std::string_view, int> numbers;
    for (int number = 0; number < kEnglish.count; number++) numbers.emplace(key(number), number);
    for (const PoFile::Entry& entry : file.entries) {
        const bool is_empty = std::all_of(entry.texts.begin(), entry.texts.end(), [](const std::string& form) { return form.empty(); });
        const auto place = numbers.find(entry.key);
        if (is_empty || place == numbers.end()) continue;  // not translated yet, or a text that the game does not have any more
        Entry& known = entries_[static_cast<size_t>(place->second)];
        std::vector<Phrase> forms;
        std::string wrong;
        for (const std::string& form : entry.texts) {
            if (wrong.empty()) wrong = form.empty() ? "a form is empty" : read_phrase(form, forms.emplace_back());
        }
        const size_t wanted = known.forms.size() > 1 ? static_cast<size_t>(rule_.forms()) : 1;
        if (wrong.empty() && forms.size() != wanted) wrong = "it needs " + std::to_string(wanted) + (wanted == 1 ? " form" : " forms");
        const std::vector<Phrase> english = read_english(place->second);
        for (int value = 0; value < kEnglish.value_count && wrong.empty(); value++) {
            if (has_value(forms, value) && !has_value(english, value)) wrong = "the English text has no {" + std::string(kEnglish.values[value]) + "}";
        }
        if (wrong.empty()) known = {std::move(forms), false};
        else troubles.push_back(std::to_string(entry.line) + ": " + entry.key + ": " + wrong);
    }
    return troubles;
}

const Texts::Phrase& Texts::find(int number, double count) const {
    const Entry& entry = entries_[static_cast<size_t>(number)];
    if (entry.forms.size() == 1) return entry.forms.front();
    const int form = (entry.is_english ? PluralRule() : rule_).form(count);
    return entry.forms[std::min(static_cast<size_t>(form), entry.forms.size() - 1)];
}

std::string Texts::say(int number, std::initializer_list<Given> given) const { return fill(find(number), one_of(given)); }

std::string Texts::say(int number, int count, std::initializer_list<Given> given) const {
    const std::string digits = std::to_string(count);
    return fill(find(number, count), [&](int value) { return value == kCount ? std::string_view(digits) : one_of(given)(value); });
}

std::string Texts::say(const Sentence& sentence) const { return sentence.empty() ? std::string() : fill(find(sentence.text), one_of(sentence.given)); }

int Texts::count() { return kEnglish.count; }
std::string_view Texts::key(int number) { return kEnglish.texts[number].key; }

int Texts::find_key(std::string_view key) {
    for (int number = 0; number < kEnglish.count; number++) {
        if (Texts::key(number) == key) return number;
    }
    return -1;
}

int Texts::find_value(std::string_view name) {
    const char* const* const end = kEnglish.values + kEnglish.value_count;
    const auto place = std::find(kEnglish.values, end, name);
    return place == end ? -1 : static_cast<int>(place - kEnglish.values);
}

Texts::Phrase Texts::english(int number, double count) {
    std::vector<Phrase> forms = read_english(number);
    return std::move(forms[std::min(static_cast<size_t>(PluralRule().form(count)), forms.size() - 1)]);
}

std::string Texts::english(const Sentence& sentence) { return sentence.empty() ? std::string() : fill(english(sentence.text), one_of(sentence.given)); }

int Texts::find_authors(std::string_view sentence) {
    uint64_t checksum = 0xCBF29CE484222325;  // FNV-1a
    for (const char sign : sentence) checksum = (checksum ^ static_cast<uint8_t>(sign)) * 0x100000001B3;
    const AuthorsText* const end = kEnglish.authors + kEnglish.author_count;
    const AuthorsText* const place = std::lower_bound(kEnglish.authors, end, checksum, [](const AuthorsText& one, uint64_t wanted) { return one.checksum < wanted; });
    return place != end && place->checksum == checksum ? place->number : -1;
}

}  // namespace beyond
