// The words of the game for scripts: Say("play.curse.buy", {count: 3}) gives a text in the player's language (language/texts.h).
//
// Such a text knows where it comes from, behind its last letter (Text::origin). So the player can choose another language in the middle of
// everything: say_again finds all that the scripts keep, in variables, arrays, structs and lists, and makes each one anew. What scripts have made
// of a text, by cutting it into lines for example, they have to make again themselves (game/scripts/NovaLanguage.gml).
#pragma once

#include <string>
#include <vector>

#include "language/texts.h"
#include "script/value.h"

namespace beyond {

struct Engine;

struct SaidValue {
    int name;  // the number of its name (language/texts.h)
    Value value;
};
// The text with this number. {count} among the values picks its form.
Value say(Engine& engine, int number, const std::vector<SaidValue>& given = {});
Value say(Engine& engine, const Sentence& sentence);

void say_again(Engine& engine);

// From the origin of a text in a copy of the game. Undefined if the origin is incomplete or unknown.
Value say_from_copy(Engine& engine, std::string_view from);

// The number of the text that this is, -1 for one that does not come from Say.
int text_number(const Value& value);

// The same in English, whatever the language is: for the log and for what is sent.
std::string english_of(const Value& value);

}  // namespace beyond
