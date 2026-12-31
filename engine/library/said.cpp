#include "library/said.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>

#include "core/line_words.h"
#include "core/reading_order.h"
#include "core/text.h"
#include "language/keys.h"
#include "library/engine.h"
#include "library/library.h"
#include "script/convert.h"

namespace beyond {

namespace {

// --- Where a text comes from: its number, and its values with their names ---------------------------------------------------

enum class Held : uint8_t { kNumber, kText, kSaid };

void put(std::string& to, const void* bytes, size_t size) { to.append(static_cast<const char*>(bytes), size); }

void put_text(std::string& to, std::string_view text) {
    const uint32_t size = static_cast<uint32_t>(text.size());
    put(to, &size, sizeof size);
    to += text;
}

std::string origin_of(int number, const std::vector<SaidValue>& given) {
    std::string origin;
    put(origin, &number, sizeof number);
    for (const SaidValue& one : given) {
        const Text* const text = one.value.text();
        double real = 0;
        const bool is_number = !text && to_real(one.value, real);
        origin += static_cast<char>(one.name);
        origin += static_cast<char>(is_number ? Held::kNumber : text && !text->origin().empty() ? Held::kSaid : Held::kText);
        if (is_number) put(origin, &real, sizeof real);
        else if (!text) put_text(origin, to_text(one.value));
        else put_text(origin, text->origin().empty() ? text->view() : text->origin());
    }
    return origin;
}

template <typename Number>
Number take(std::string_view& from) {
    Number number{};
    memcpy(&number, from.data(), sizeof number);
    from.remove_prefix(sizeof number);
    return number;
}

struct Origin {
    int number = -1;
    std::vector<SaidValue> given;
};

// `nested` makes a value of the origin of another text that is one of the values.
Origin read_origin(std::string_view from, const std::function<Value(std::string_view)>& nested) {
    Origin origin;
    if (from.size() < sizeof(int)) return origin;
    origin.number = take<int>(from);
    if (origin.number < 0 || origin.number >= Texts::count()) return {};
    while (!from.empty()) {
        if (from.size() < 2) return {};
        SaidValue one{static_cast<uint8_t>(take<char>(from)), {}};
        if (one.name >= kEnglish.value_count) return {};
        const Held held = static_cast<Held>(take<char>(from));
        if (held == Held::kNumber) {
            if (from.size() < sizeof(double)) return {};
            one.value = take<double>(from);
        } else {
            if ((held != Held::kSaid && held != Held::kText) || from.size() < sizeof(uint32_t)) return {};
            const size_t size = take<uint32_t>(from);
            if (size > from.size()) return {};
            const std::string_view text = from.substr(0, size);
            one.value = held == Held::kSaid ? nested(text) : Value(text);
            from.remove_prefix(size);
        }
        origin.given.push_back(std::move(one));
    }
    return origin;
}

double count_of(const std::vector<SaidValue>& given) {
    double count = 1;
    for (const SaidValue& one : given) {
        if (one.name == value::count) to_real(one.value, count);
    }
    return count;
}

// 2.5 is 2,5 in most languages
std::string number_of(const Value& value, std::string_view decimal_sign) {
    std::string number = to_text(value);
    const size_t point = value.is_number() ? number.find('.') : number.npos;
    return point == number.npos ? number : number.replace(point, 1, decimal_sign);
}

std::string fill(const Texts::Phrase& phrase, const std::vector<SaidValue>& given, std::string_view decimal_sign) {
    std::string text;
    size_t at = 0;
    for (const Texts::Phrase::Gap& gap : phrase.gaps) {
        text.append(phrase.text, at, gap.at - at);
        at = gap.at;
        for (const SaidValue& one : given) {
            if (one.name != gap.value) continue;
            if (const Text* const part = one.value.text()) text += part->view();
            else text += number_of(one.value, decimal_sign);
        }
    }
    return text.append(phrase.text, at, std::string::npos);
}

// A copy from another program can nest texts, and one gap can appear several times.
Value read_copy(Engine& engine, std::string_view from, int depth) {
    constexpr size_t kMost = 65536;
    if (depth >= 8 || from.size() > kMost) return {};
    const Origin origin = read_origin(from, [&](std::string_view nested) { return read_copy(engine, nested, depth + 1); });
    if (origin.number < 0) return {};
    for (const auto& one : origin.given) {
        if (one.value.is_undefined() || (one.value.is_number() && !std::isfinite(one.value.real()))) return {};
    }
    const auto& phrase = engine.texts.find(origin.number, count_of(origin.given));
    size_t size = phrase.text.size();
    for (const auto& gap : phrase.gaps) {
        for (const auto& one : origin.given) {
            if (gap.value == one.name) size += one.value.text() ? one.value.text()->size : 32;
        }
        if (size > kMost) return {};
    }
    return say(engine, origin.number, origin.given);
}

Value said_anew(Engine& engine, std::string_view from) {
    const Origin origin = read_origin(from, [&engine](std::string_view nested) { return said_anew(engine, nested); });
    return say(engine, origin.number, origin.given);
}

Value said_in_english(std::string_view from) {
    const Origin origin = read_origin(from, said_in_english);
    return fill(Texts::english(origin.number, count_of(origin.given)), origin.given, ".");
}

// --- For scripts --------------------------------------------------------------------------------------------------------------

// The compiler makes numbers of the names: Say(number, name, value, name, value …)
std::vector<SaidValue> read_values(Call& call, int first) {
    std::vector<SaidValue> given;
    for (int i = first; i + 1 < call.count(); i += 2) given.push_back({call.whole(i), call[i + 1]});
    return given;
}

bool is_there(int number) { return number >= 0 && number < Texts::count(); }

Value say_one(Call& call) {
    const int number = call.whole(0);
    return is_there(number) ? say(call.engine(), number, read_values(call, 1)) : call.fail("no text has the number %d", number);
}

// SayAll("village.gambler") is a list of village.gambler.1, village.gambler.2 …: SayAll(how many, number, number …, name, value …)
Value say_all(Call& call) {
    const int count = call.whole(0);
    const std::vector<SaidValue> given = read_values(call, 1 + count);
    const Ref<Array> all = call.memory().make_array();
    for (int i = 1; i <= count; i++) {
        const int number = call.whole(i);
        if (!is_there(number)) return call.fail("no text has the number %d", number);
        all->values.push_back(say(call.engine(), number, given));
    }
    return all;
}

// Say(["items.orb.fire", "items.orb.ice"][index]): the compiler makes this of the list. It gives the number that stands at a place
Value beyond_pick(Call& call) {
    const int place = call.whole(0);
    return place >= 0 && place + 1 < call.count() ? call[place + 1] : call.fail("there are %d texts, and none at place %d", call.count() - 1, place);
}

// The text for a sentence of the author's data, or the sentence if it is not known. It has the sentence as {text}: what he quotes from others is
// in his data only, and game/text has {text} for it
Value beyond_authors(Call& call) {
    const Text* const sentence = call[0].text();
    const int number = sentence && sentence->origin().empty() ? Texts::find_authors(sentence->view()) : -1;
    return number < 0 ? call[0] : say(call.engine(), number, {{value::text, call[0]}});
}

// "village.guard.1", or "" for a text that does not come from Say
Value beyond_key(Call& call) {
    const int number = text_number(call[0]);
    return number < 0 ? std::string_view() : Texts::key(number);
}

// What a text was said with: beyond_value(offer, "count"). Undefined if it has nothing of that name
Value beyond_value(Call& call) {
    const Text* const text = call[0].text();
    if (!text || text->origin().empty()) return Value();
    Engine& engine = call.engine();
    const Origin origin = read_origin(text->origin(), [&engine](std::string_view nested) { return said_anew(engine, nested); });
    const int name = Texts::find_value(call.text(1));
    for (const SaidValue& one : origin.given) {
        if (one.name == name) return one.value;
    }
    return Value();
}

// The same text in English and without the marks of what stands out in it: for the log, the saves, and all else that is not for the eyes of the player
Value beyond_in_english(Call& call) { return english_of(call[0]); }

// --- Which language --------------------------------------------------------------------------------------------------------------

Value beyond_language(Call& call) { return call.engine().texts.language(); }

// All that are there, each as {code: "fr", name: "Français", by: "who has translated it", ours: true}, and `ours` is false for one that somebody has put
// into the folder `texts`
Value beyond_languages(Call& call) {
    Memory& memory = call.memory();
    const Ref<Array> all = memory.make_array();
    for (const Languages::Language& one : call.engine().languages.all()) {
        const Ref<Struct> language = memory.make_struct();
        language->set("code", one.code);
        language->set("name", one.name);
        language->set("by", one.by);
        language->set("ours", one.ours);
        all->values.push_back(language);
    }
    return all;
}

// beyond_speak("fr"): from now on. Every text that a script keeps is in this language, too. False if there is no such language.
Value beyond_speak(Call& call) {
    Engine& engine = call.engine();
    if (!engine.languages.speak(std::string(call.text(0)))) return false;
    engine.drawing.use_letters(engine.files.pack(), engine.texts.language());
    say_again(engine);
    return true;
}

// Like string_upper, but for all letters, which that one leaves alone in the original.
Value beyond_capitals(Call& call) { return to_capitals(call.text(0), call.engine().texts.language() == "tr"); }
Value beyond_unshifted(Call& call) { return unshifted(call.text(0), call.engine().texts.language() == "tr"); }

// The letters without what stands above and below them, as many as before: E for É. Signs that are nothing without that stay.
Value beyond_plain(Call& call) {
    const std::string_view text = call.text(0);
    std::string plain;
    for (size_t at = 0; at < text.size();) {
        const uint32_t letter = read_character(text, at), other = plain_letter(letter);
        append_character(plain, other > 0 ? other : letter);
    }
    return plain;
}

Value beyond_right_to_left(Call& call) { return right_to_left(call.text(0)); }

// The scripts split this into runs only after the marks have travelled with their words.
Value beyond_visual_line(Call& call) {
    const std::string_view text = call.text(0);
    if (!right_to_left(text)) return call[0];
    return visual_line(text, true);
}

// Undefined where the ordinary split at spaces suffices.
Value beyond_line_words(Call& call) {
    const auto words = line_words(call.text(0));
    if (words.empty()) return {};
    const Ref<Array> parts = call.memory().make_array();
    for (const auto word : words) parts->values.push_back(word);
    return parts;
}

// The scripts have measured a line with their own buttons and emphasis. All screens use the same choice of break.
Value beyond_line_end(Call& call) {
    const auto* parts = call.array(0);
    if (!parts) return {};
    std::vector<std::string_view> words;
    words.reserve(parts->values.size());
    for (const auto& value : parts->values) {
        const auto* word = value.text();
        if (!word || word->view().empty()) return call.fail("a line needs whole words");
        words.push_back(*word);
    }
    const int first = call.whole(1), half = call.whole(2), past = call.whole(3);
    if (first < 0 || half <= first || past <= first || static_cast<size_t>(past) > words.size()) return call.fail("the line is outside the words");
    return static_cast<int>(line_end(words, static_cast<size_t>(first), static_cast<size_t>(half), static_cast<size_t>(past)));
}

const Function said_functions[] = {
    {"beyond_right_to_left", 1, 1, beyond_right_to_left},
    {"beyond_visual_line", 1, 1, beyond_visual_line},
    {"beyond_line_end", 4, 4, beyond_line_end},
    {"beyond_line_words", 1, 1, beyond_line_words},
    {"Say", 1, kAnyNumber, say_one},
    {"SayAll", 1, kAnyNumber, say_all},
    {"beyond_pick", 2, kAnyNumber, beyond_pick},
    {"beyond_authors", 1, 1, beyond_authors},
    {"beyond_key", 1, 1, beyond_key},
    {"beyond_value", 2, 2, beyond_value},
    {"beyond_in_english", 1, 1, beyond_in_english},
    {"beyond_language", 0, 0, beyond_language},
    {"beyond_languages", 0, 0, beyond_languages},
    {"beyond_speak", 1, 1, beyond_speak},
    {"beyond_unshifted", 1, 1, beyond_unshifted},
    {"beyond_capitals", 1, 1, beyond_capitals},
    {"beyond_plain", 1, 1, beyond_plain},
};

}  // namespace

Value say_from_copy(Engine& engine, std::string_view from) { return read_copy(engine, from, 0); }

Value say(Engine& engine, int number, const std::vector<SaidValue>& given) {
    const Texts::Phrase& phrase = engine.texts.find(number, count_of(given));
    // Most texts have no values. These are made once, and all who say them share them
    const bool is_shared = given.empty();
    if (engine.said.size() < static_cast<size_t>(Texts::count())) engine.said.resize(static_cast<size_t>(Texts::count()));
    Value& shared = engine.said[static_cast<size_t>(number)];
    if (is_shared && !shared.is_undefined()) return shared;
    const Value made = make_text(fill(phrase, given, engine.texts.say(text::system_decimal_sign)), origin_of(number, given));
    if (is_shared) shared = made;
    return made;
}

Value say(Engine& engine, const Sentence& sentence) {
    if (sentence.empty()) return std::string();
    std::vector<SaidValue> given;
    for (const Sentence::Given& one : sentence.given) given.push_back({one.name, one.text});
    return say(engine, sentence.text, given);
}

int text_number(const Value& value) {
    const Text* const text = value.text();
    return text ? read_origin(text->origin(), [](std::string_view) { return Value(); }).number : -1;
}

std::string english_of(const Value& value) {
    const Text* const text = value.text();
    if (!text || text->origin().empty()) return to_text(value);
    std::string english = to_text(said_in_english(text->origin()));
    english.erase(std::remove_if(english.begin(), english.end(), [](char letter) { return letter == '{' || letter == '}'; }), english.end());
    return english;
}

void say_again(Engine& engine) {
    engine.said.clear();
    const auto renew = [&engine](Value& value) {
        const Text* const text = value.text();
        if (text && !text->origin().empty()) value = said_anew(engine, std::string(text->origin()));
    };
    engine.memory.each_value(renew);
    engine.data.each_value(renew);
    engine.world.party.each_kept(renew);
}

void add_said_functions(Scripts& scripts) { scripts.add(said_functions); }

}  // namespace beyond
