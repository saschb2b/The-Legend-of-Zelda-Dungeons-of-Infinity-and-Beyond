// Everything that a player reads, in the language that is chosen. The texts stand in game/text (docs/TEXT.md): the English ones become part of
// the program, those of other languages are files. Whatever a language lacks is English.
//
//     texts.say(text::system_update_ready, {{value::version, "3.0"}})
//
// Scripts say Say("system.update.ready", {version: "3.0"}). For both the build looks whether there is such a text and whether it has these values.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "language/plural.h"

namespace beyond {

// A text for the player that somebody says later, perhaps in another language than now: its number, and what comes into its gaps.
struct Sentence {
    struct Given {
        int name;  // value::…
        std::string text;
    };
    int text = -1;  // text::…, or nothing
    std::vector<Given> given = {};
    bool empty() const { return text < 0; }
};

class Texts {
public:
    // A text with gaps for its values. {word} in it stands out, and {@action} or {the @action} is the button of a verb (game/scripts/NovaWords.gml).
    struct Phrase {
        struct Gap {
            size_t at;  // in `text`
            int value;  // the number of its name
        };
        std::string text;
        std::vector<Gap> gaps;
    };
    struct Given {
        int name;  // value::…
        std::string_view text;
    };

    Texts();  // English

    // Makes the texts of a language's file the ones that are said, and gives what is wrong in it, a line for each text that stays English for that.
    std::vector<std::string> speak(std::string_view language, std::string_view file);
    void speak_english();
    // "en", "fr", "pt-BR"
    const std::string& language() const { return language_; }

    // The form for this number of things, if the text has more than one.
    const Phrase& find(int number, double count = 1) const;
    std::string say(int number, std::initializer_list<Given> given = {}) const;
    std::string say(int number, int count, std::initializer_list<Given> given = {}) const;  // {count} is this
    std::string say(const Sentence& sentence) const;

    // The numbers of the texts, from 0 on. Their keys are for the log and for tools.
    static int count();
    static std::string_view key(int number);
    static int find_key(std::string_view key);  // -1 if there is none
    static int find_value(std::string_view name);
    // Whatever the language is: for what the program writes down or sends.
    static Phrase english(int number, double count = 1);
    static std::string english(const Sentence& sentence);
    // The text that stands for a sentence in the author's data (game/text/authors.txt), -1 if none does.
    static int find_authors(std::string_view sentence);

private:
    struct Entry {
        std::vector<Phrase> forms;
        bool is_english = true;
    };
    std::vector<Entry> entries_;
    PluralRule rule_;
    std::string language_;
};

// What compiler/texts.py has made of game/text/en.
struct EnglishText {
    const char *key, *one, *many;  // many: nullptr if it is the same for every number of things
};
// Sentences that stand in the author's data and not in our scripts are known by a checksum of them, in its order.
struct AuthorsText {
    uint64_t checksum;
    int number;
};
struct EnglishTexts {
    const EnglishText* texts;
    int count;
    const char* const* values;  // the names of the values, a text's {count} is the first
    int value_count;
    const AuthorsText* authors;
    int author_count;
};
extern const EnglishTexts kEnglish;

}  // namespace beyond
