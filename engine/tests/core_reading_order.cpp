#include "core/reading_order.h"

#include "tests/system_checks.h"

using namespace beyond;

int main() {
    check(!right_to_left("128 × 448") && right_to_left("עברית"), "a multiplication sign is not a Hebrew letter");
    check(visual_line("עברית") == "תירבע", "name in the language picker");
    check(visual_line("הגנה +1") == "+1 הנגה" && visual_line("עד ל-30%") == "30%-ל דע", "signs and Hebrew prefixes");
    check(visual_line("התקפה +2, הגנה +1") == "+1 הנגה ,+2 הפקתה", "bonuses with a comma");
    check(visual_line("א ב-Music/Castle עם HD-2D.") == ".HD-2D םע Music/Castle-ב א", "paths and a hyphenated name");
    check(visual_line("W, A, S, D או 128 × 448") == "128 × 448 וא W, A, S, D", "keys and measurements");
    check(visual_line("קובץ (Windows 11) מוכן!") == "!ןכומ (Windows 11) ץבוק", "a Latin phrase in brackets");
    check(visual_line("מצב 50% (3 מתוך 6)") == "(6 ךותמ 3) 50% בצמ", "progress with Hebrew in parentheses");
    check(visual_line("א: {חרב +12} עם {@sword}!", true) == "!{@sword} םע {+12 ברח} :א", "one gold phrase and a sword button");
    check(visual_line("עם {@action} או {@join}.", true) == ".{@join} וא {@action} םע", "two icons");
    check(visual_line("<- אני עם הטמבל") == "לבמטה םע ינא ->", "the arrow on the grave");
    check(visual_line("-זהירות-\n<- מאורת מולדורם") == "-תוריהז-\nםרודלומ תרואמ ->", "the arrow on the second line");
    check(visual_line("מפה\n10, 7, 9, 5, 3,\n3, 4, 1, 8, 12") == "הפמ\n10, 7, 9, 5, 3,\n3, 4, 1, 8, 12", "treasure map order");
    for (const auto line : {"Press {@action} to lift the {pot}.", "Épée +3", "日本語", "Русский", "10/12"}) {
        check(visual_line(line, true) == line, line);
    }
    return result();
}
