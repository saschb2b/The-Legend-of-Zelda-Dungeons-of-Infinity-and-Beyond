// Numbers as text and texts as numbers, by GameMaker's rules. Always the nearest number or digit, and the same on every
// system: the point is a point whatever the language.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace beyond {

// What string(real) gives: whole numbers without decimals, others with two. From 1e18 on whole ones have two as well.
std::string number_text(double value);

// What JSON holds for a real: the 17 digits that tell it from every other number, and ".0" behind a whole one.
// Infinity and "not a number" become the texts that GameMaker writes for them, quotes included.
std::string exact_text(double value);

// What string_format gives: `decimals` digits behind the point, spaces in front until `places` characters stand before it.
std::string fixed_text(double value, int places, int decimals);

// The number that a text begins with, after spaces: "12abc" gives 12. Without one `found` is false and the answer 0.
// Comparing a text with a real uses the first, with an int64 the second, where "1e1" is 1.
double leading_number(std::string_view text, bool& found);
int64_t leading_whole_number(std::string_view text, bool& found);

// What real(text) gives: the whole text must be one number, with spaces around it at most. `found` false is an error there.
double whole_text_number(std::string_view text, bool& found);

}  // namespace beyond
