// Reads files of translators, right and wrong ones, and asks for texts in every form.
#include <limits>

#include "language/choice.h"
#include "language/plural.h"
#include "language/po_file.h"
#include "language/texts.h"
#include "tests/system_checks.h"

namespace beyond {

// This table takes the place of the game's own one, so nobody has to change the test because a text of the game is another one.
namespace {
const EnglishText kTexts[] = {
    {"shop.price", "It costs {count} rupee.", "It costs {count} rupees."},
    {"shop.welcome", "Welcome, {name}!", nullptr},
    {"village.sign", "Press {the @action} at a *sign*.\n\nIt has \\*two\\* pages and {@Action}.", nullptr},
};
const char* const kValues[] = {"count", "name"};
enum { kPrice, kWelcome, kSign };
enum { kCount, kName };
}  // namespace
const EnglishTexts kEnglish = {kTexts, 3, kValues, 2, nullptr, 0};

}  // namespace beyond

using namespace beyond;

namespace {

std::string head(const std::string& more) { return "msgid \"\"\nmsgstr \"\"\n\"Language: xx\\n\"\n" + more + "\n"; }
std::string entry(const std::string& key, const std::string& text) { return "msgctxt \"" + key + "\"\nmsgid \"old\"\nmsgstr \"" + text + "\"\n\n"; }

void check_english() {
    Texts texts;
    check_same(texts.language(), "en", "the first language");
    check_same(texts.say(kPrice, 1), "It costs 1 rupee.", "one");
    check_same(texts.say(kPrice, 0), "It costs 0 rupees.", "none");
    check_same(texts.say(kPrice, 5), "It costs 5 rupees.", "several");
    check_same(texts.say(kWelcome, {{kName, "Link"}}), "Welcome, Link!", "a value");
    check_same(texts.say(kSign), "Press {the @action} at a {sign}.\n\nIt has *two* pages and {@Action}.", "marks");
    check(Texts::find_key("shop.welcome") == kWelcome && Texts::find_key("shop") == -1, "keys");
}

void check_translation() {
    Texts texts;
    const std::string price = "msgctxt \"shop.price\"\nmsgid \"\"\nmsgid_plural \"\"\nmsgstr[0] \"{count} rubis\"\nmsgstr[1] \"{count} rubis en tout\"\n\n";
    std::vector<std::string> troubles = texts.speak("fr", head("\"Plural-Forms: nplurals=2; plural=(n > 1);\\n\"") + price + entry("shop.welcome", "") + entry("shop.gone", "?"));
    check(troubles.empty(), "nothing is wrong" + (troubles.empty() ? "" : ": " + troubles.front()));
    check_same(texts.language(), "fr", "the language");
    check_same(texts.say(kPrice, 0), "0 rubis", "none is like one in French");
    check_same(texts.say(kPrice, 2), "2 rubis en tout", "two");
    check_same(texts.say(kWelcome, {{kName, "Link"}}), "Welcome, Link!", "what is not translated is English");

    troubles = texts.speak("fr", head("") + entry("shop.welcome", "Salut, {nom} !") + entry("village.sign", "Un *panneau") + entry("shop.price", "Un prix"));
    check_same(static_cast<int>(troubles.size()), 3, "mistakes");
    if (troubles.size() == 3) {
        check_same(troubles[0], "5: shop.welcome: there is no value {nom}", "a value that is not there");
        check_same(troubles[1], "9: village.sign: a * without its counterpart", "a mark");
        check_same(troubles[2], "13: shop.price: it needs 2 forms", "forms");
    }
    check_same(texts.say(kWelcome, {{kName, "Link"}}), "Welcome, Link!", "a text with a mistake stays English");

    troubles = texts.speak("fr", head("") + entry("shop.welcome", "{count} fois"));
    check(troubles.size() == 1 && troubles[0].find("the English text has no {count}") != std::string::npos, "a value that this text does not have");
    texts.speak("fr", head("") + entry("shop.welcome", "Salut !"));
    check_same(texts.say(kWelcome, {{kName, "Link"}}), "Salut !", "a value may be left out");
    for (const char* const mark : {"\\\\-", "\\-", "\u00ad"}) {  // as an editor for translators writes it, as somebody types it, and the sign itself
        texts.speak("de", head("") + entry("shop.welcome", std::string("Schloss") + mark + "keller"));
        check_same(texts.say(kWelcome), "Schloss\u00adkeller", "where a long word may break");
    }
    texts.speak_english();
    check_same(texts.say(kWelcome, {{kName, "Link"}}), "Welcome, Link!", "English again");
}

void check_files() {
    std::vector<std::string> troubles;
    const PoFile file = PoFile::read("\xEF\xBB\xBF# a remark\r\nmsgid \"\"\r\nmsgstr \"\"\r\n\"Language: it\\n\"\r\n\"X-Language-Name: Italiano\\n\"\r\n\r\n"
                                     "#. a note\r\nmsgctxt \"a.b\"\r\nmsgid \"One\\nTwo\"\r\nmsgstr \"\"\r\n\"Uno\\n\"\r\n\"\\\"Due\\\" \\\\\"\r\n", troubles);
    check(troubles.empty() && file.entries.size() == 1, "a file of Windows with a mark of its order at the beginning");
    check_same(std::string(file.field("X-Language-Name")), "Italiano", "a field of its head");
    if (file.entries.size() == 1) check_same(file.entries[0].texts.at(0), "Uno\n\"Due\" \\", "a text of several lines");

    // Nothing that somebody can write there ends the game
    for (const char* const broken : {"msgctxt", "msgctxt \"a.b", "msgctxt \"a.b\"\nmsgstr \"x\"\nmsgid \"y\"\nmsgstr \"z\"", "\"x\"", "msgctxt \"a.b\"\nmsgid \"\"\nmsgstr[9999999] \"x\"", "nonsense\n\n\n", "msgctxt \"a\\"}) {
        troubles.clear();
        PoFile::read(broken, troubles);
        check(!troubles.empty(), std::string("a mistake in ") + broken);
    }
    Texts texts;
    texts.speak("xx", std::string("\0\1\2\xFF msgctxt", 12));
    check_same(texts.say(kWelcome, {{kName, "a"}}), "Welcome, a!", "bytes that are no text");
}

void check_plural() {
    PluralRule rule;
    check(rule.forms() == 2 && rule.form(1) == 0 && rule.form(0) == 1 && rule.form(1.5) == 0, "English");
    check(rule.read("nplurals=1; plural=0;") && rule.forms() == 1 && rule.form(7) == 0, "Japanese");
    const char* const polish = "nplurals=3; plural=(n==1 ? 0 : n%10>=2 && n%10<=4 && (n%100<10 || n%100>=20) ? 1 : 2);";
    check(rule.read(polish) && rule.forms() == 3, "Polish");
    check(rule.form(1) == 0 && rule.form(3) == 1 && rule.form(5) == 2 && rule.form(12) == 2 && rule.form(22) == 1 && rule.form(112) == 2, "its three forms");
    for (const char* const wrong : {"", "nplurals=2", "nplurals=2; plural=(n", "nplurals=0; plural=0;", "nplurals=2; plural=system(1);", "nplurals=99; plural=n;"}) {
        PluralRule other;
        check(!other.read(wrong) && other.form(2) == 1, std::string("no rule: ") + wrong);
    }
    check(rule.read("nplurals=2; plural=n;") && rule.form(5) == 1 && rule.form(-3) >= 0, "never a form that is not there");
    check(rule.read("nplurals=2; plural=1/n;") && rule.form(0) >= 0 && rule.form(0) < 2, "divided by nothing");
    for (const char* wrong : {"999999*999999*999999*999999", "0-999999*999999*999999*999999", "999999*999999+1", "(0-n)*524288*524288*524288*64/(0-1)"}) {
        check(!rule.read(std::string("nplurals=2; plural=") + wrong), std::string("too large: ") + wrong);
    }
    check(rule.read("nplurals=2; plural=n*999999*2>n;") && rule.form(1) == 1 && rule.form(1e9) == 0, "too large for a large number alone");
    check(rule.read("nplurals=2; plural=n>1;") && rule.form(std::numeric_limits<double>::quiet_NaN()) == 1, "no number at all");
}

void check_choice() {
    const std::vector<std::string> there = {"de", "en", "es", "fr", "pt-BR"};
    const auto choose = [&there](std::vector<std::string> wanted) { return choose_language(wanted, there); };
    check_same(choose_language({"he_IL.UTF-8"}, {"en", "he"}), "he", "Hebrew in Israel");
    for (const char* locale : {"ja", "ja-JP", "ja_JP.UTF-8"}) check_same(choose_language({locale}, {"en", "ja"}), "ja", locale);
    const std::vector<std::string> more = {"en", "zh-Hant", "zh-Hans", "ko", "ru", "it", "nl", "pl", "tr", "ja"};
    for (const char* locale : {"zh_CN", "zh_SG", "zh-Hans", "zh-Hans-HK", "zh"}) check_same(choose_language({locale}, more), "zh-Hans", locale);
    for (const char* locale : {"zh_TW", "zh_HK", "zh_MO", "zh-Hant", "zh-Hant-CN", "zh_TW.UTF-8"}) check_same(choose_language({locale}, more), "zh-Hant", locale);
    for (const char* code : {"ko", "ru", "it", "nl", "pl", "tr", "ja"}) check_same(choose_language({code}, more), code, code);
    check_same(choose_language({"nl_BE"}, more), "nl", "Dutch in Belgium");
    check_same(choose({"es-MX"}), "es", "Mexico");
    check_same(choose({"pt-PT"}), "pt-BR", "Portugal has nothing closer");
    check_same(choose({"pt_BR.UTF-8"}), "pt-BR", "a name of Linux");
    check_same(choose({"FR"}), "fr", "large letters");
    check_same(choose({"ja-JP", "de-AT", "en-US"}), "de", "the first one that is there");
    check_same(choose({"en-GB", "fr"}), "en", "English comes from the player, too");
    check_same(choose({"zh-Hans"}), "", "none");
    check_same(choose({}), "", "a device that does not say");
    check_same(choose_language({"pt-PT"}, {"pt-BR", "pt-PT"}), "pt-PT", "the one with the same name");
}

}  // namespace

int main() {
    check_english();
    check_translation();
    check_files();
    check_plural();
    check_choice();
    return result();
}
