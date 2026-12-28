// Texts that were written for a web page, in the letters that the game can draw.
#pragma once

#include <string>
#include <string_view>

namespace beyond {

// Markdown, as people write the notes of a release, with only three of its signs: a heading begins with "## ", or with "### " from its
// third size on, and a point of a list with "- ". The line that a folded block shows is one of the smaller headings. Links are their text
// alone, pictures and everything else of HTML are gone. A line stays a line. The result only has the characters from space to ~ and
// Latin letters with their marks. Typographic quotes and dashes become plain ones.
std::string plain_text(std::string_view markdown);

}  // namespace beyond
